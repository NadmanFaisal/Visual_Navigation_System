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
FROM ubuntu:22.04 AS builder
LABEL maintainer="Christian Berger <christian.berger@gu.se>"

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

RUN apt-get install -y --no-install-recommends \
        ca-certificates \
        cmake \
        build-essential \
        libopencv-dev


ADD . /opt/sources
WORKDIR /opt/sources
RUN mkdir build && cd build && \
    cmake -D CMAKE_BUILD_TYPE=Release \
          -D CMAKE_INSTALL_PREFIX=/tmp \
          -DCLUON_SHM_IMPLEMENTATION=POSIX .. && \
    make && make install

# Stage 2: Final image
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive

ENV LD_LIBRARY_PATH=/usr/local/lib:/usr/lib/aarch64-linux-gnu

RUN apt-get update && apt-get install -y --no-install-recommends \
    libopencv-dev && apt-get clean

WORKDIR /usr/bin

COPY --from=builder /tmp/bin/template-opencv /usr/bin/template-opencv

RUN ldconfig

CMD ["/usr/bin/template-opencv"]
