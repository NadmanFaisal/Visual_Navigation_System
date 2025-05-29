# OpenDLV microservice to convert a .rec file from OpenDLV into .csv and .png for h264 video frames

This microservice provides source code to convert a .rec file from OpenDLV into .csv
for the contained messages and .png for the contained h264 video frames.

 It is part of the
OpenDLV architecture for data-driven cyberphysical systems.

[![License: GPLv3](https://img.shields.io/badge/license-GPL--3-blue.svg
)](https://www.gnu.org/licenses/gpl-3.0.txt)

## Interface

The microserivce uses OpenDLV messages with the `libcluon` middle-ware. The
standardized OpenDLV messages can be found [here](https://git.opendlv.org/core/opendlv-message).

### Input
??
This microservice triggers on the following inputs, with recommended frequency:
* [opendlv::proxy::PedalPositionRequest (any frequency)]

[This microservice does not have any inputs.]

### Output
??
[This microservice generates the following outputs, with frequency:]

[This microservice does not have any outputs.]

## Dependencies

This microservice uses Docker to manage a dependency-free runtime environment.
See the `Dockerfile` for more information.

## Build

The following Docker command will build the microservice:
```bash
docker build -t registry.opendlv.org/community/rec2csv-png:local .
```

The microservice is automatically built for the following architectures (as part
of the GitLab CI/CD pipeline):
* `linux/amd64`
* `linux/arm64`
* `linux/arm/v7`

## Usage

The following Docker command will run the microservice:
```bash
docker run -ti --init --rm -v $PWD:/opt/data -w /opt/data registry.opendlv.org/community/rec2csv-png:local --rec=YourRecording.rec --odvd=YourMessageSpec.odvd
```
Note that the `local` tag only exists if first building locally. In most cases
use the latest pre-built image from the GitLab registry. Find all available tags
[here](https://git.opendlv.org/community/rec2csv-png/container_registry).

### Arguments

This microservice expects the following arguments:
* `--rec=<string>`: Recording file (located in `$PWD`=current directory)
* `--odvd=<string>`: ODVD message Specification

## License

* This project is released under the terms of the GNU GPLv3 License
