# Zion-HAL

## Overview

Zion-HAL is the C++ hardware abstraction and validation library of Zion for Zynq UltraScale+ MPSoC boards (KV260 and the Zion carrier). It also holds the protobuf definitions of the HAL interface and is cross-built for ARM64 in Docker.

## How it fits

![How Zion-HAL fits in](docs/diagrams/system.drawio.svg)

Zion-Client builds against it, and Zion-Server and Zion-PySDK generate code from `protos/`. It targets the connectors of Zion-Hardware-Reference-Design and the register map of Zion-FPGA-Reference-Design; meta-zion builds it into the image.

## Getting started

See [Getting started](docs/getting-started.md).

Background and reference: [docs/overview.md](docs/overview.md).

## License

Dual licensed: AGPL-3.0-only (see [LICENSE](LICENSE)), or a production license for closed-source products (contact info@soccentric.com). Third-party code keeps its own license.
