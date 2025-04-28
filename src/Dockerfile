##################################################
# Section 1: Build the application
FROM ubuntu:24.04 as builder
LABEL Christian Berger christian.berger@gu.se

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

RUN apt-get install -y --no-install-recommends \
    cmake \
    build-essential \
    git

ADD src /opt/sources/
WORKDIR /opt/sources

RUN mkdir build
WORKDIR /opt/sources/build
RUN cmake -D CMAKE_BUILD_TYPE=Release .. && \
    make && make test && cp helloworld /tmp

##################################################
# Section 2: Bundle the application.
FROM ubuntu:24.04
LABEL Christian Berger christian.berger@gu.se

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

WORKDIR /opt
COPY --from=builder /tmp/helloworld .
ENTRYPOINT ["/opt/helloworld"]