# ---- Stage 1: Build your template-opencv ----
FROM ubuntu:18.04 as builder
MAINTAINER Christian Berger "christian.berger@gu.se"
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

RUN apt-get install -y --no-install-recommends \
        ca-certificates \
        cmake \
        build-essential \
        libopencv-dev \
        git

ADD . /opt/sources
WORKDIR /opt/sources
RUN mkdir build && cd build && cmake -D CMAKE_BUILD_TYPE=Release -D CMAKE_INSTALL_PREFIX=/tmp .. && make && make install

# ---- Stage 2: Build opendlv-video-h264-decoder ----
FROM ubuntu:18.04 as decoder-build
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && apt-get install -y --no-install-recommends \
        ca-certificates cmake build-essential git
RUN git clone --branch v0.0.5 https://github.com/chalmers-revere/opendlv-video-h264-decoder.git /decoder-src
WORKDIR /decoder-src
RUN mkdir build && cd build && cmake -D CMAKE_BUILD_TYPE=Release .. && make -j2

# ---- Stage 3: Build cluon-replay ----
FROM ubuntu:18.04 as cluon-build
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && apt-get install -y --no-install-recommends \
        ca-certificates cmake build-essential git
RUN git clone https://github.com/chrberger/libcluon.git /cluon-src
WORKDIR /cluon-src/libcluon
RUN mkdir build && cd build && cmake .. && make cluon-replay -j2

# ---- Stage 4: Final runtime image ----
FROM ubuntu:18.04
MAINTAINER Christian Berger "christian.berger@gu.se"
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

RUN apt-get install -y --no-install-recommends \
        libopencv-core3.2 \
        libopencv-highgui3.2 \
        libopencv-imgproc3.2 

WORKDIR /usr/bin
COPY --from=builder /tmp/bin/template-opencv .
COPY --from=decoder-build /decoder-src/build/opendlv-video-h264-decoder .
COPY --from=cluon-build /cluon-src/libcluon/build/cluon-replay .