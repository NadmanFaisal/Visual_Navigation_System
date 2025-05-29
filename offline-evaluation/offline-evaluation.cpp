#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
#include <cmath>
#include <algorithm>

// Clamp value
inline double clampSteering(double val, double min = -0.3, double max = 0.3) {
    return std::max(min, std::min(max, val));
}

// Load ground truth in reduced format
std::map<int64_t, float> loadGroundTruthCSV(const std::string& path) {
    std::map<int64_t, float> data;
    std::ifstream file(path);
    std::string line;
    std::getline(file, line); // Skip header
    while (std::getline(file, line)) {
        std::istringstream ss(line);
        std::string sec, usec, steer;
        std::getline(ss, sec, ';');
        std::getline(ss, usec, ';');
        std::getline(ss, steer, ';');
        int64_t timestamp = std::stoll(sec) * 1000000 + std::stoll(usec);
        data[timestamp] = std::stof(steer);
    }
    return data;
}

// Find largest contour within Y-range
cv::Rect findLargestContour(const std::vector<std::vector<cv::Point>>& contours, double minYRatio, double maxYRatio, int H, int& outArea) {
    cv::Rect best; outArea = 0;
    for (const auto& c : contours) {
        cv::Rect box = cv::boundingRect(c);
        if (box.area() > outArea && box.y > H * minYRatio && box.y < H * maxYRatio) {
            outArea = box.area(); best = box;
        }
    }
    return best;
}

// Process and compute steering
void processFrame(cv::Mat& img, int64_t timestamp, std::ofstream& out,
                  std::string& direction, int& countCW, int& countCCW) {
    const int DECISION_FRAMES = 3;
    int W = img.cols, H = img.rows;
    double carCX = W / 2.0;

    // Preprocess
    cv::Mat hsv, maskY, maskB;
    cv::cvtColor(img, hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(16,100,100), cv::Scalar(25,255,255), maskY);
    cv::inRange(hsv, cv::Scalar(111,91,48), cv::Scalar(150,255,255), maskB);
    auto kern = cv::getStructuringElement(cv::MORPH_ELLIPSE, {5,5});
    cv::morphologyEx(maskY, maskY, cv::MORPH_OPEN, kern);
    cv::morphologyEx(maskB, maskB, cv::MORPH_OPEN, kern);

    // Find contours
    std::vector<std::vector<cv::Point>> yC, bC;
    cv::findContours(maskY, yC, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    cv::findContours(maskB, bC, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    int areaY, areaB;
    auto boxY = findLargestContour(yC, 0.4, 0.85, H, areaY);
    auto boxB = findLargestContour(bC, 0.4, 0.85, H, areaB);

    cv::Point ctrY, ctrB;
    if (areaY > 0) ctrY = {boxY.x + boxY.width/2, boxY.y + boxY.height/2};
    if (areaB > 0) ctrB = {boxB.x + boxB.width/2, boxB.y + boxB.height/2};

    // Decide turn direction after enough frames
    if (direction == "undecided" && areaY > 0 && areaB > 0) {
        if (ctrY.x > ctrB.x) countCW++;
        else if (ctrY.x < ctrB.x) countCCW++;

        if (countCW >= DECISION_FRAMES) direction = "Clockwise";
        if (countCCW >= DECISION_FRAMES) direction = "Counter-Clockwise";
    }

    // Test Comment 
    
    // Compute steering
    double steer = 0;
    if (areaY > 0 && areaB > 0) {
        double laneCX = (ctrY.x + ctrB.x) / 2.0;
        steer = clampSteering((laneCX - carCX) / (W / 2.0));
    } else if (areaY > 0) {
        steer = clampSteering(direction == "Clockwise" ? 0.15 : -0.15);
    } else if (areaB > 0) {
        steer = clampSteering(direction == "Clockwise" ? -0.15 : 0.15);
    }

    // Output
    int64_t seconds = timestamp / 1000000;
    int64_t microseconds = timestamp % 1000000;
    out << seconds << ";" << microseconds << ";" << steer << "\n";
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0] << " <png_folder> <groundtruth_csv> <output_csv>\n";
        return 1;
    }

    std::string pngFolder = argv[1];
    std::string gtCSV = argv[2];
    std::string outputCSV = argv[3];

    auto groundTruth = loadGroundTruthCSV(gtCSV);
    std::ofstream out(outputCSV);
    out << "sampleTimeStamp.seconds;sampleTimeStamp.microseconds;estimatedSteering\n";

    // Persistent state
    std::string direction = "undecided";
    int countCW = 0, countCCW = 0;

    for (const auto& entry : std::filesystem::directory_iterator(pngFolder)) {
        if (entry.path().extension() == ".png") {
            std::string filename = entry.path().stem().string();
            int64_t timestamp = std::stoll(filename);

            cv::Mat img = cv::imread(entry.path().string(), cv::IMREAD_COLOR);
            if (img.empty()) continue;

            processFrame(img, timestamp, out, direction, countCW, countCCW);
        }
    }

    out.close();
    std::cout << "Output written to: " << outputCSV << "\n";
    return 0;
}