/*
* Copyright (C) 2020  Christian Berger
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "cluon-complete.hpp"     // libcluon for messaging
#include "opendlv-standard-message-set.hpp"  // OpenDLV messages
#include <opencv2/highgui/highgui.hpp>        // OpenCV GUI
#include <opencv2/imgproc/imgproc.hpp>        // OpenCV image processing
#include <mutex>       // std::mutex for thread safety
#include <vector>      // std::vector for dynamic arrays
#include <algorithm>   // std::max, std::min
#include <iostream>    // std::cout, std::cerr

// Adjustable parameters:
static const double DEFAULT_MIN_STEER   = -0.3;  // Minimum allowed steering value
static const double DEFAULT_MAX_STEER   =  0.3;  // Maximum allowed steering value
//static const double PROXIMITY_THRESH    =  0; // Distance threshold for proximity adjustment
//static const double PROXIMITY_MAX_ADJ   =  0.00; // Max steering adjustment when very close
static const double STEERING_TOLERANCE  =  0.09; // Error tolerance for counting accurate frames
static const int    DECISION_FRAMES     =  3;    // Frames needed to decide turn direction
static int textRows[10] = {20,40,60,80,100,120,140,160,180,200}; // Y-offsets for on-screen text

// Clamp a steering value to the allowed range:
double clampSteering(double value,
                     double minSteer = DEFAULT_MIN_STEER,
                     double maxSteer = DEFAULT_MAX_STEER) {
    return std::max(minSteer, std::min(maxSteer, value));
}

/*

// Compute small steering offset if car is too close to cones:
double computeProximityAdjustment(const std::string &direction,
                                  bool yellowVis,
                                  bool blueVis,
                                  const cv::Point &yellowCtr,
                                  const cv::Point &blueCtr,
                                  double carCtrX,
                                  double frontDist) {
    
    // Skip adjustment if far enough
    if (frontDist >= PROXIMITY_THRESH) return 0.0;

    // Scale factor (0..1) based on closeness
    double factor = 1.0 - frontDist / PROXIMITY_THRESH;
    double adjust = 0.0;

    // Determine desired side for yellow cone based on direction
    bool yellowLeftDesired = (direction == "Counter-Clockwise");
    bool blueLeftDesired   = !yellowLeftDesired;

    // If yellow cone visible, add or subtract adjustment
    if (yellowVis) {
        bool yellowOnLeft = (yellowCtr.x < carCtrX);
        adjust += ((yellowLeftDesired == yellowOnLeft) ? 1 : -1) * PROXIMITY_MAX_ADJ * factor;
    }

    // If blue cone visible, add or subtract adjustment similarly
    if (blueVis) {
        bool blueOnLeft = (blueCtr.x < carCtrX);
        adjust += ((blueLeftDesired == blueOnLeft) ? 1 : -1) * PROXIMITY_MAX_ADJ * factor;
    }
    return adjust;
}

*/
// Find the largest bounding rectangle among contours in a vertical slice:
cv::Rect findLargestContour(const std::vector<std::vector<cv::Point>> &contours,
                            double minYRatio,
                            double maxYRatio,
                            int imageH,
                            int &outArea) {
    cv::Rect best;
    outArea = 0;
    for (auto &c : contours) {
        cv::Rect box = cv::boundingRect(c);

        // Only consider boxes within specified vertical range
        if (box.area() > outArea && box.y > imageH * minYRatio && box.y < imageH * maxYRatio) {
            outArea = box.area(); // Update largest area
            best = box; // Save its rectangle
        }
    }
    return best;
}

void displayStats(double calculatedSteering, int64_t sampleTimeStamp, float groundSteering, std::ofstream &csvFile) {
    std::cout << "group_07;" << sampleTimeStamp << ";" << calculatedSteering << std::endl;
    csvFile << "group_07," << sampleTimeStamp << "," << calculatedSteering << "," << groundSteering << "\n";
}

// Core per-frame processing:
void processFrame(cv::Mat &img,
                  double frontDist,
                  double &lastSteer,
                  std::string &direction,
                  int &countCW,
                  int &countCCW,
                  int &nrFrames,
                  int &nrAccFrames,
                  int &nrLeftTurn,
                  int &nrRightTurn,
                  int &nrMatchLeft,
                  int &nrMatchRight,
                  const opendlv::proxy::GroundSteeringRequest &gsr,
                  int64_t microTotal,
                  std::ofstream &csvFile,
                  const bool VERBOSE) {
    int W = img.cols, H = img.rows;  // Frame width & height

    // 1) Convert BGR to HSV and threshold for yellow & blue
    cv::Mat hsv, maskY, maskB;
    cv::cvtColor(img, hsv, cv::COLOR_BGR2HSV);
    // Use cv::Scalar for inRange arguments instead of brace-init
    cv::inRange(hsv, cv::Scalar(16,100,100),  cv::Scalar(25,255,255),  maskY);
    cv::inRange(hsv, cv::Scalar(111,91,48),  cv::Scalar(150,255,255),  maskB);

    // 2) Morphological open to remove noise
    auto kern = cv::getStructuringElement(cv::MORPH_ELLIPSE, {5,5});
    cv::morphologyEx(maskY, maskY, cv::MORPH_OPEN, kern);
    cv::morphologyEx(maskB, maskB, cv::MORPH_OPEN, kern);

    // 3) Mask sky (top half) and car hood (bottom center)
    cv::rectangle(img, {0,0}, {W, H/2}, {0,0,0}, cv::FILLED);
    int carW = W/2, carX = (W-carW)/2;
    cv::rectangle(img, {carX,int(H*0.72)}, {carX+carW,H}, {0,0,0}, cv::FILLED);

    // 4) Extract contours for each color
    std::vector<std::vector<cv::Point>> yC, bC;
    cv::findContours(maskY, yC, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    cv::findContours(maskB, bC, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    // 5) Find largest valid contour for each color
    int areaY, areaB;
    auto boxY = findLargestContour(yC, 0.4, 0.85, H, areaY);
    auto boxB = findLargestContour(bC, 0.4, 0.85, H, areaB);

    // 6) Compute centers for drawing and steering
    cv::Point ctrY, ctrB;
    if (areaY>0) {
        ctrY = { boxY.x + boxY.width/2, boxY.y + boxY.height/2 };
        cv::rectangle(img, boxY, {0,255,255}, 2);
        cv::circle(img, ctrY, 5, {0,255,255}, -1);
    }
    if (areaB>0) {
        ctrB = { boxB.x + boxB.width/2, boxB.y + boxB.height/2 };
        cv::rectangle(img, boxB, {255,0,0}, 2);
        cv::circle(img, ctrB, 5, {255,0,0}, -1);
    }

    // 7) Decide turn direction after DECISION_FRAMES consistent frames
    bool bothVis = (areaY>0 && areaB>0);
    if (countCW<=DECISION_FRAMES && countCCW<=DECISION_FRAMES && bothVis) {
        if (ctrY.x > ctrB.x) countCW++;
        else if (ctrY.x < ctrB.x) countCCW++;
        if (countCW>=DECISION_FRAMES) direction = "Clockwise";
        if (countCCW>=DECISION_FRAMES) direction = "Counter-Clockwise";
    }
    cv::putText(img, "Dir: " + direction, {10,textRows[3]}, cv::FONT_HERSHEY_SIMPLEX, 0.5, {255,0,0}, 1);

    // 8) Steering calculation: combine lane-centering + proximity
    double steer=0;
    if (direction=="Clockwise"||direction=="Counter-Clockwise") {
        double carCX = W/2.0;

        // a) proximity-based tiny adjustment
        //double adj   = computeProximityAdjustment(direction, areaY>0, areaB>0, ctrY, ctrB, carCX, frontDist);
        // b) lane centering when both cones visible
        if (areaY>0 && areaB>0) {
            double laneCX = (ctrY.x + ctrB.x)/2.0;
            steer = clampSteering((laneCX-carCX)/(W/2.0));
        // c) fallback offsets when one side missing
        } else if (areaY>0) {
            steer = clampSteering((direction=="Clockwise"?0.10:-0.10));
        } else if (areaB>0) {
            steer = clampSteering((direction=="Clockwise"?-0.10:0.10));
        // d) inertia: continue previous steering if no cones
        }
        lastSteer = steer; // save for next frame
    }

    // 9) Stats vs GSR
    double diff = std::abs(steer - gsr.groundSteering());
    if (gsr.groundSteering()!=0) {
        nrFrames++;
        if (diff <= STEERING_TOLERANCE) nrAccFrames++;
        if (gsr.groundSteering()>0) { nrLeftTurn++; if (steer>0) nrMatchLeft++; }
        else                    { nrRightTurn++; if (steer<0) nrMatchRight++; }
    }

    displayStats(steer, microTotal, gsr.groundSteering(), csvFile);
    
    double accPct = nrFrames>0 ? nrAccFrames*100.0/nrFrames : 0;

    // cv::putText(img, "Steer:" + std::to_string(steer), {10,textRows[0]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,0,0},1);
    // cv::putText(img, "GSR:"   + std::to_string(gsr.groundSteering()), {10,textRows[1]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,0,0},1);
    // cv::putText(img, "Diff:"  + std::to_string(diff),             {10,textRows[2]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,255,0},1);
    // cv::putText(img, "Acc:" + std::to_string(nrAccFrames)+"/"+std::to_string(nrFrames), {10,textRows[4]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,0,0},1);
    // cv::putText(img, std::to_string(accPct)+"%", {60,textRows[5]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,0,0},1);
    // cv::putText(img, "FDist:" + std::to_string(frontDist), {10,textRows[6]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,0,0},1);
    // cv::putText(img, "M-R:" + std::to_string(nrMatchRight)+"/"+std::to_string(nrRightTurn), {10,textRows[7]},cv::FONT_HERSHEY_SIMPLEX,0.5,{255,200,0},1);
    // cv::putText(img, "M-L:" + std::to_string(nrMatchLeft)+"/"+std::to_string(nrLeftTurn), {10,textRows[8]},cv::FONT_HERSHEY_SIMPLEX,0.5,{150,255,0},1);
    // cv::imshow("Result", img);
    // cv::waitKey(1);

    if (VERBOSE) {
        std::cout << "[DEBUG] Steer: " << steer << "\n";
        std::cout << "[DEBUG] GSR: " << gsr.groundSteering() << "\n";
        std::cout << "[DEBUG] Diff: " << diff << "\n";
        std::cout << "[DEBUG] Acc: " << nrAccFrames << "/" << nrFrames << " (" << accPct << "%)\n";
        std::cout << "[DEBUG] FDist: " << frontDist << "\n";
        std::cout << "[DEBUG] M-R: " << nrMatchRight << "/" << nrRightTurn << "\n";
        std::cout << "[DEBUG] M-L: " << nrMatchLeft << "/" << nrLeftTurn << "\n";
        std::cout << "-------------------------------\n";
    }
}

int32_t main(int32_t argc, char **argv) {
    int32_t retCode{1};
    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);
    if ((0 == commandlineArguments.count("cid")) ||
        (0 == commandlineArguments.count("name")) ||
        (0 == commandlineArguments.count("width")) ||
        (0 == commandlineArguments.count("height"))) {
        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> [--verbose]" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
    }
    else {
        const std::string NAME   {commandlineArguments["name"]};
        const uint32_t WIDTH     {static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT    {static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE       {commandlineArguments.count("verbose") != 0};

        std::unique_ptr<cluon::SharedMemory> sharedMemory{new cluon::SharedMemory{NAME}};

        // Creating CSV File
        const std::string outPath = (commandlineArguments.count("out") != 0)
            ? commandlineArguments["out"]
            : "/tmp/output.csv";
            std::ofstream csvFile(outPath);
        if (!csvFile.is_open()) {
            std::cerr << "ERROR: Could not open CSV file for writing.\n";
            return 1;
        }
        csvFile << "group_id,sample_timestamp,estimated_steering,groundSteering_heading\n";

        if (sharedMemory && sharedMemory->valid()) {
            std::clog << argv[0] << ": Attached to shared memory '" << sharedMemory->name()
                      << " (" << sharedMemory->size() << " bytes)." << std::endl;

            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};
            opendlv::proxy::GroundSteeringRequest gsr;
            std::mutex gsrMutex;
            double frontDistance = 1.0;
            od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(),
                [&gsr,&gsrMutex](cluon::data::Envelope &&env){
                    std::lock_guard<std::mutex> lck(gsrMutex);
                    gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
                }
            );
            od4.dataTrigger(opendlv::proxy::DistanceReading::ID(),
                [&frontDistance](cluon::data::Envelope &&env){
                    auto msg = cluon::extractMessage<opendlv::proxy::DistanceReading>(std::move(env));
                    if (env.senderStamp() == 0) frontDistance = msg.distance();
                }
            );

            // 5) Initialize state & statistics
            std::string direction   = "undecided";
            double lastSteer        = 0.0;
            int countCW             = 0;
            int countCCW            = 0;
            int nrFrames            = 0;
            int nrAccFrames         = 0;
            int nrLeftTurn          = 0;
            int nrRightTurn         = 0;
            int nrMatchLeft         = 0;
            int nrMatchRight        = 0;

            while (od4.isRunning()) {
                sharedMemory->wait();
                sharedMemory->lock();
                
                
                cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                cv::Mat img = wrapped.clone();

                auto sampleTimeStamp = sharedMemory->getTimeStamp();
                int64_t microTotal = cluon::time::toMicroseconds(sampleTimeStamp.second);

                sharedMemory->unlock();

                std::lock_guard<std::mutex> lck(gsrMutex);
                processFrame(img, frontDistance, lastSteer, direction,
                             countCW, countCCW, nrFrames, nrAccFrames,
                             nrLeftTurn, nrRightTurn, nrMatchLeft, nrMatchRight,
                             gsr, microTotal, csvFile, VERBOSE);

                // if (VERBOSE) {
                //     cv::imshow(sharedMemory->name().c_str(), img);
                //     cv::waitKey(1);
                // }
            }
            csvFile.close();
            retCode = 0;
        }
    }
    return retCode;
}
