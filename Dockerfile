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

# --- Stage 1: Build ---
FROM ubuntu:18.04 as builder

LABEL maintainer="Christian Berger <christian.berger@gu.se>"
LABEL description="Build stage for OpenDLV steering pipeline"

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get install -y --no-install-recommends \
        ca-certificates \
        cmake \
        build-essential \
        libopencv-dev \
        wget git && \
    apt-get clean && rm -rf /var/lib/apt/lists/*

WORKDIR /opt/sources
COPY . /opt/sources
RUN mkdir build && \
    cd build && \
    cmake -D CMAKE_BUILD_TYPE=Release -D CMAKE_INSTALL_PREFIX=/tmp .. && \
    make && make install

# --- Stage 2: Runtime ---
FROM ubuntu:18.04

LABEL maintainer="Christian Berger <christian.berger@gu.se>"
LABEL description="Runtime for OpenDLV steering pipeline"

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get install -y --no-install-recommends \
        libopencv-core3.2 \
        libopencv-highgui3.2 \
        libopencv-imgproc3.2 \
        wget git build-essential cmake && \
    apt-get clean && rm -rf /var/lib/apt/lists/*

WORKDIR /usr/bin

COPY --from=builder /tmp/bin/template-opencv /usr/bin/template-opencv
COPY run_pipeline.sh /usr/bin/run_pipeline.sh
COPY bin/cluon-replay /usr/local/bin/cluon-replay
COPY bin/opendlv-video-h264-decoder /usr/local/bin/opendlv-video-h264-decoder

# Make sure binaries and script are executable
RUN chmod +x /usr/bin/run_pipeline.sh /usr/bin/template-opencv /usr/local/bin/cluon-replay /usr/local/bin/opendlv-video-h264-decoder

VOLUME ["/results"]

ENTRYPOINT ["/usr/bin/run_pipeline.sh"]