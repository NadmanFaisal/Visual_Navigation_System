# Copyright (C) 2024 OpenDLV

FROM ubuntu:22.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get install -y --no-install-recommends \
        ca-certificates \
        cmake \
        build-essential \
        libx11-dev \
        libturbojpeg0-dev \
        libyuv-dev \
        libvpx-dev \
        libopenh264-dev

ADD CMakeLists.txt FindCluonMsc.cmake FindLibjpeg-turbo.cmake FindLibopenh264.cmake FindLibvpx.cmake FindLibyuv.cmake /opt/sources/
ADD src /opt/sources/src

RUN mkdir /opt/build /opt/out && \
    cd /opt/build && \
    cmake -D CMAKE_BUILD_TYPE=Release -D CMAKE_INSTALL_PREFIX=/opt/out \
      /opt/sources && \
    make && make install


FROM ubuntu:22.04

RUN apt-get update -y && \
    apt-get install -y --no-install-recommends \
        libx11-6 \
        libturbojpeg \
        libopenh264-6 \
        libyuv0 \
        libvpx7 && \
    apt-get clean

COPY --from=builder /opt/out/ /usr
ENTRYPOINT ["/usr/bin/rec2csv-png"]
