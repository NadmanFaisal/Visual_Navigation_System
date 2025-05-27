# Copyright (C) 2020  Christian Berger
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

# Stage 1: Build your template-opencv application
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
        libopencv-dev

# Include this source tree and compile the sources
ADD . /opt/sources
WORKDIR /opt/sources
RUN mkdir build && cd build && \
    cmake -D CMAKE_BUILD_TYPE=Release -D CMAKE_INSTALL_PREFIX=/tmp .. && \
    make && make install


# Second stage for packaging the software into a software bundle:
FROM ubuntu:18.04 as cluon-builder
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get install -y --no-install-recommends \
    ca-certificates \
    git cmake g++ make && \
    update-ca-certificates

RUN git clone https://github.com/chrberger/libcluon.git /cluon

RUN sed -i 's/-Werror[a-zA-Z=-]*//g' /cluon/libcluon/CMakeLists.txt && \
    sed -i '/#include <string>/a #include <cstdint>' /cluon/libcluon/include/cluon/cluon.hpp

WORKDIR /cluon/libcluon
RUN mkdir build && cd build && \
    cmake .. && \
    make cluon-replay -j$(nproc)


# Stage 3: Build opendlv-video-h264-decoder
FROM ubuntu:18.04 as decoder-builder
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update -y && apt-get install -y --no-install-recommends \
    ca-certificates git cmake g++ make libx264-dev libavcodec-dev libavformat-dev \
    libavutil-dev libswscale-dev

RUN git clone --branch v0.0.5 https://github.com/chalmers-revere/opendlv-video-h264-decoder.git /decoder
WORKDIR /decoder
RUN mkdir build && cd build && cmake .. && make -j$(nproc)

# Stage 4: Final image
FROM ubuntu:18.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    libopencv-core3.2 libopencv-highgui3.2 libopencv-imgproc3.2 && apt-get clean

WORKDIR /usr/bin
COPY --from=builder /tmp/bin/template-opencv /usr/bin/template-opencv
COPY --from=cluon-builder /cluon/libcluon/build/cluon-replay /usr/bin/cluon-replay
COPY --from=decoder-builder /decoder/build/opendlv-video-h264-decoder /usr/local/bin/opendlv-video-h264-decoder

CMD ["/usr/bin/template-opencv"]
