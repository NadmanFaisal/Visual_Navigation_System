/*
 * Copyright (C) 2024 OpenDLV
 */

#include "cluon-complete.hpp"
#include "opendlv-message-standard.hpp"

#include "lodepng.h"

#include <libyuv.h>
#include <turbojpeg.h>
#include <vpx/vp8dx.h>
#include <vpx/vpx_decoder.h>
#include <wels/codec_api.h>

#include <sys/stat.h>
#include <sys/types.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

int32_t main(int32_t argc, char **argv)
{
  int32_t retCode{0};
  auto cmd = cluon::getCommandlineArguments(argc, argv);
  if ((0 == cmd.count("rec")) || (0 == cmd.count("odvd"))) {
    std::cerr
        << argv[0]
        << " extracts the content from a given .rec file using a provided "
           ".odvd message specification into separate .csv files."
        << std::endl;
    std::cerr << "Usage:   " << argv[0]
              << " --rec=<Recording from an OD4Session> --odvd=<ODVD Message "
                 "Specification>"
              << std::endl;
    std::cerr << "Example: " << argv[0]
              << " --rec=myRecording.rec --odvd=myMessages.odvd" << std::endl;
    retCode = 1;
  } else {
    // Maps of container-ID & sender-stamp.
    std::map<std::string, std::string> mapOfFilenames;
    std::map<std::string, std::string> mapOfEntries;
    std::map<std::string, size_t> mapOfEntriesSizes;
    std::map<std::string, bool> mapOfFilenamesThatHaveBeenReset;

    cluon::MessageParser mp;
    std::pair<std::vector<cluon::MetaMessage>,
        cluon::MessageParser::MessageParserErrorCodes>
        messageParserResult;
    {
      std::ifstream fin(cmd["odvd"], std::ios::in | std::ios::binary);
      if (fin.good()) {
        std::string input(static_cast<std::stringstream const &>(
            std::stringstream() << fin.rdbuf())
                              .str()); // NOLINT
        fin.close();
        messageParserResult = mp.parse(input);
        std::clog << "Found " << messageParserResult.first.size()
                  << " messages." << std::endl;
      } else {
        std::cerr << "[rec2csv-png]: Message specification '" << cmd["odvd"]
                  << "' not found." << std::endl;
        return retCode = 1;
      }
    }

    std::fstream fin(cmd["rec"], std::ios::in | std::ios::binary);
    if (fin.good()) {
      fin.close();

      std::string baseFilename = cmd["rec"].substr(cmd["rec"].find_last_of("/") + 1);
      baseFilename = baseFilename.substr(0, baseFilename.find_last_of("."));
      std::string csvOutputDir = "offline-evaluation/input/csv/";
      std::string pngOutputDir = "offline-evaluation/input/png/" + baseFilename;

      auto fileWriter = [argv, &mapOfFilenames, &mapOfEntries, &mapOfEntriesSizes,
                  &mapOfFilenamesThatHaveBeenReset, &csvOutputDir]() {
          for (auto entries : mapOfFilenames) {
              std::cerr << argv[0] << " writing '" << entries.second << ".csv'...";
              std::ios_base::openmode openMode = std::ios::out | std::ios::binary |
                  (mapOfFilenamesThatHaveBeenReset.count(entries.second) == 0
                      ? std::ios::trunc
                      : std::ios::app);
              std::fstream fout(csvOutputDir + entries.second + ".csv", openMode);
              if (fout.good() && mapOfEntries.count(entries.first)) {
                  const std::string tmp{mapOfEntries[entries.first]};
                  fout.write(tmp.c_str(), static_cast<std::streamsize>(tmp.size()));
                  mapOfEntries[entries.first] = "";
                  mapOfEntriesSizes[entries.first] = 0;
              }
              fout.close();
              mapOfFilenamesThatHaveBeenReset[entries.second] = true;
              std::cerr << " done." << std::endl;
          }
      };

      ISVCDecoder *decoder{nullptr};
      {
        WelsCreateDecoder(&decoder);
        if (0 != WelsCreateDecoder(&decoder) && (nullptr != decoder)) {
          std::cerr << "[rec2csv-png]: Failed to create openh264 decoder."
                    << std::endl;
          return retCode;
        }
        int logLevel{WELS_LOG_QUIET};
        decoder->SetOption(DECODER_OPTION_TRACE_LEVEL, &logLevel);

        SDecodingParam decodingParam;
        {
          memset(&decodingParam, 0, sizeof(SDecodingParam));
          decodingParam.eEcActiveIdc = ERROR_CON_DISABLE;
          decodingParam.sVideoProperty.eVideoBsType = VIDEO_BITSTREAM_DEFAULT;
        }
        if (cmResultSuccess != decoder->Initialize(&decodingParam)) {
          std::cerr << "[rec2csv-png]: Failed to initialize openh264 decoder."
                    << std::endl;
          return retCode;
        }
      }

      vpx_codec_ctx_t codecVP8{};
      {
        memset(&codecVP8, 0, sizeof(codecVP8));
        vpx_codec_err_t result =
            vpx_codec_dec_init(&codecVP8, &vpx_codec_vp8_dx_algo, nullptr, 0);
        if (!result) {
          std::clog << "[rec2csv-png]: Using "
                    << vpx_codec_iface_name(&vpx_codec_vp8_dx_algo)
                    << std::endl;
        } else {
          std::cerr << "[rec2csv-png]: Failed to initialize decoder: "
                    << vpx_codec_err_to_string(result) << std::endl;
        }
      }
      vpx_codec_ctx_t codecVP9{};
      {
        vpx_codec_err_t result =
            vpx_codec_dec_init(&codecVP9, &vpx_codec_vp9_dx_algo, nullptr, 0);
        if (!result) {
          std::clog << "[rec2csv-png]: Using "
                    << vpx_codec_iface_name(&vpx_codec_vp9_dx_algo)
                    << std::endl;
        } else {
          std::cerr << "[rec2csv-png]: Failed to initialize decoder: "
                    << vpx_codec_err_to_string(result) << std::endl;
        }
      }

      unsigned char *rawImageBGR24FromJPEG{nullptr};
      std::vector<uint8_t> i420ForImageBGR24FromJPEG;
      tjhandle jpegDecompressor = tjInitDecompress();

      std::map<int32_t, cluon::MetaMessage> scope;
      for (auto const &e : messageParserResult.first) {
        scope[e.messageIdentifier()] = e;
      }

      bool constexpr AUTOREWIND{false};
      bool constexpr THREADING{false};
      cluon::Player player(cmd["rec"], AUTOREWIND, THREADING);

      size_t constexpr const TEN_MB{10 * 1024 * 1024};
      uint32_t envelopeCounter{0};
      int32_t oldPercentage = -1;
      while (player.hasMoreData()) {
        auto next = player.getNextEnvelopeToBeReplayed();
        if (next.first) {
          {
            envelopeCounter++;
            int32_t const percentage = static_cast<int32_t>(
                (static_cast<float>(envelopeCounter) * 100.0f) /
                static_cast<float>(player.totalNumberOfEnvelopesInRecFile()));
            if ((percentage % 5 == 0) && (percentage != oldPercentage)) {
              std::cerr << "[rec2csv-png]: Processed " << percentage << "%."
                        << std::endl;
              oldPercentage = percentage;
            }
          }
          cluon::data::Envelope env{std::move(next.second)};
          if (scope.count(env.dataType()) > 0) {
            cluon::FromProtoVisitor protoDecoder;
            std::stringstream sstr(env.serializedData());
            protoDecoder.decodeFrom(sstr);

            cluon::MetaMessage m = scope[env.dataType()];
            cluon::GenericMessage gm;
            gm.createFrom(m, messageParserResult.first);
            gm.accept(protoDecoder);

            std::stringstream sstrKey;
            sstrKey << env.dataType() << "/" << env.senderStamp();
            std::string const KEY = sstrKey.str();

            std::stringstream sstrFilename;
            sstrFilename << m.messageName() << "-" << env.senderStamp();
            std::string const __FILENAME = sstrFilename.str();
            mapOfFilenames[KEY] = __FILENAME;

            if (mapOfEntries.count(KEY) > 0) {
              // Extract timestamps.
              std::string timeStamps;
              {
                cluon::ToCSVVisitor csv(';', false,
                    {{1, false}, {2, false}, {3, true}, {4, true}, {5, true},
                        {6, false}});
                env.accept(csv);
                timeStamps = csv.csv();
              }

              cluon::ToCSVVisitor csv(';', false);
              gm.accept(csv);

              std::string entry{
                  stringtoolbox::split(timeStamps, '\n')[0] + csv.csv()};
              mapOfEntries[KEY] += entry;
              mapOfEntriesSizes[KEY] += entry.size();
            } else {
              // Extract timestamps.
              std::vector<std::string> timeStampsWithHeader;
              {
                // Skip senderStamp (as it is in file name) and serialzedData.
                cluon::ToCSVVisitor csv(';', true,
                    {{1, false}, {2, false}, {3, true}, {4, true}, {5, true},
                        {6, false}});
                env.accept(csv);
                timeStampsWithHeader = stringtoolbox::split(csv.csv(), '\n');
              }

              cluon::ToCSVVisitor csv(';', true);
              gm.accept(csv);

              std::vector<std::string> valuesWithHeader =
                  stringtoolbox::split(csv.csv(), '\n');
              std::string entry{timeStampsWithHeader.at(0) +
                  valuesWithHeader.at(0) + '\n' + timeStampsWithHeader.at(1) +
                  valuesWithHeader.at(1) + '\n'};
              mapOfEntries[KEY] += entry;
              mapOfEntriesSizes[KEY] += entry.size();
            }

            mkdir("offline-evaluation", 0755);
            mkdir("offline-evaluation/input", 0755);
            mkdir(csvOutputDir.c_str(), 0755);
            mkdir("offline-evaluation/input/png", 0755);
            mkdir(pngOutputDir.c_str(), 0755);

            // Keep track of buffer sizes.
            if (mapOfEntriesSizes[KEY] > TEN_MB) {
              std::cerr << argv[0] << ": Buffer for '" << KEY
                        << "' has consumed " << mapOfEntriesSizes[KEY] << "/"
                        << TEN_MB << " bytes; dumping data to disk."
                        << std::endl;
              fileWriter();
            }

            if (opendlv::proxy::ImageReading::ID() == env.dataType()) {
              if (mkdir(__FILENAME.c_str(), 0755) != 0 && errno != EEXIST) {
                std::cerr << "[rec2csv-png]: Failed to create directory '"
                          << __FILENAME << "'" << std::endl;
              } else {
                cluon::data::TimeStamp sampleTimeStamp{env.sampleTimeStamp()};
                opendlv::proxy::ImageReading img =
                    cluon::extractMessage<opendlv::proxy::ImageReading>(
                        std::move(env));

                std::string data{img.data()};
                uint32_t const LEN{static_cast<uint32_t>(data.size())};

                std::vector<unsigned char> image;
                image.resize(img.width() * img.height() * 4);

                vpx_codec_iter_t it{nullptr};
                vpx_image_t *yuvFrame{nullptr};

                bool gotFrame{true};
                if ("h264" == img.format()) {
                  uint8_t *yuvData[3];
                  SBufferInfo bufferInfo;
                  memset(&bufferInfo, 0, sizeof(SBufferInfo));
                  if (0 !=
                      decoder->DecodeFrame2(
                          reinterpret_cast<unsigned char const *>(data.c_str()),
                          LEN, yuvData, &bufferInfo)) {
                    std::cerr << "[rec2csv-png]: H264 decoding for current "
                                 "frame failed."
                              << std::endl;
                    gotFrame = false;
                  } else {
                    if ((gotFrame = (1 == bufferInfo.iBufferStatus))) {
                      if (-1 ==
                          libyuv::I420ToABGR(yuvData[0],
                              bufferInfo.UsrData.sSystemBuffer.iStride[0],
                              yuvData[1],
                              bufferInfo.UsrData.sSystemBuffer.iStride[1],
                              yuvData[2],
                              bufferInfo.UsrData.sSystemBuffer.iStride[1],
                              image.data(), img.width() * 4, img.width(),
                              img.height())) {
                        std::cerr
                            << "[rec2csv-png]: Error transforming color space."
                            << std::endl;
                        gotFrame = false;
                      }
                    }
                  }
                } else if ("VP80" == img.format()) {
                  if (vpx_codec_decode(&codecVP8,
                          reinterpret_cast<unsigned char const *>(data.c_str()),
                          LEN, nullptr, 0)) {
                    std::cerr
                        << "[rec2csv-png]: Decoding for current frame failed."
                        << std::endl;
                  } else {
                    while (nullptr !=
                        (yuvFrame = vpx_codec_get_frame(&codecVP8, &it))) {
                      if (-1 ==
                          libyuv::I420ToABGR(yuvFrame->planes[VPX_PLANE_Y],
                              yuvFrame->stride[VPX_PLANE_Y],
                              yuvFrame->planes[VPX_PLANE_U],
                              yuvFrame->stride[VPX_PLANE_U],
                              yuvFrame->planes[VPX_PLANE_V],
                              yuvFrame->stride[VPX_PLANE_V], image.data(),
                              img.width() * 4, img.width(), img.height())) {
                        std::cerr
                            << "[rec2csv-png]: Error transforming color space."
                            << std::endl;
                        gotFrame = false;
                      }
                    }
                  }
                } else if ("VP90" == img.format()) {
                  if (vpx_codec_decode(&codecVP9,
                          reinterpret_cast<unsigned char const *>(data.c_str()),
                          LEN, nullptr, 0)) {
                    std::cerr
                        << "[rec2csv-png]: Decoding for current frame failed."
                        << std::endl;
                  } else {
                    while (nullptr !=
                        (yuvFrame = vpx_codec_get_frame(&codecVP9, &it))) {
                      if (-1 ==
                          libyuv::I420ToABGR(yuvFrame->planes[VPX_PLANE_Y],
                              yuvFrame->stride[VPX_PLANE_Y],
                              yuvFrame->planes[VPX_PLANE_U],
                              yuvFrame->stride[VPX_PLANE_U],
                              yuvFrame->planes[VPX_PLANE_V],
                              yuvFrame->stride[VPX_PLANE_V], image.data(),
                              img.width() * 4, img.width(), img.height())) {
                        std::cerr
                            << "[rec2csv-png]: Error transforming color space."
                            << std::endl;
                        gotFrame = false;
                      }
                    }
                  }
                } else if ("jfif" == img.format()) {
                  unsigned char *ptr{reinterpret_cast<unsigned char *>(
                      const_cast<char *>(data.data()))};
                  int width{0};
                  int height{0};
                  int subsampling{0};
                  int len{static_cast<int>(LEN)};
                  tjDecompressHeader2(jpegDecompressor, ptr, len, &width,
                      &height, &subsampling);
                  if (((0 < width) &&
                          (static_cast<uint32_t>(width) == img.width())) &&
                      ((0 < height) &&
                          (static_cast<uint32_t>(height) == img.height()))) {
                    if (nullptr == rawImageBGR24FromJPEG) {
                      rawImageBGR24FromJPEG =
                          new unsigned char[img.width() * img.height() * 3];
                      i420ForImageBGR24FromJPEG.reserve(
                          img.width() * img.height() * 3 / 2);
                    }
                    tjDecompress2(jpegDecompressor, ptr, len,
                        rawImageBGR24FromJPEG, width, 0 /*pitch*/, height,
                        TJPF_RGB, TJFLAG_FASTDCT);
                    libyuv::RAWToI420(
                        reinterpret_cast<uint8_t *>(rawImageBGR24FromJPEG),
                        width * 3 /* 3*width for RGB24*/,
                        i420ForImageBGR24FromJPEG.data(), width,
                        i420ForImageBGR24FromJPEG.data() + (width * height),
                        width / 2,
                        i420ForImageBGR24FromJPEG.data() +
                            (width * height + ((width * height) >> 2)),
                        width / 2, width, height);
                    if (-1 ==
                        libyuv::I420ToABGR(i420ForImageBGR24FromJPEG.data(),
                            width,
                            i420ForImageBGR24FromJPEG.data() + (width * height),
                            width / 2,
                            i420ForImageBGR24FromJPEG.data() +
                                (width * height + ((width * height) >> 2)),
                            width / 2, image.data(), img.width() * 4,
                            img.width(), img.height())) {
                      std::cerr
                          << "[rec2csv-png]: Error transforming color space."
                          << std::endl;
                      gotFrame = false;
                    }
                  }
                }

                if (gotFrame) {
                  std::stringstream tmp;
                  tmp << pngOutputDir << "/"
                      << cluon::time::toMicroseconds(sampleTimeStamp) << ".png";
                  std::string const str = tmp.str();
                  auto r = lodepng::encode(
                      str.c_str(), image, img.width(), img.height());
                  if (r) {
                    std::cerr << "[rec2csv-png]: lodePNG error " << r << ": "
                              << lodepng_error_text(r) << std::endl;
                  }
                }
              }
            }
          }
        }
      }
      // Clear buffer at the end.
      fileWriter();

      if (decoder) {
        decoder->Uninitialize();
        WelsDestroyDecoder(decoder);
      }

      vpx_codec_destroy(&codecVP8);
      vpx_codec_destroy(&codecVP9);

      if (nullptr != rawImageBGR24FromJPEG) {
        delete[] rawImageBGR24FromJPEG;
      }
      tjDestroy(jpegDecompressor);
    } else {
      std::cerr << "[rec2csv-png]: Recording '" << cmd["rec"] << "' not found."
                << std::endl;
      retCode = 1;
    }
  }
  return retCode;
}
