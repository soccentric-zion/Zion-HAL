# Getting started with Zion-HAL

## Prerequisites

- Docker usable without sudo, and Make (`make setup` checks this and adds the buildx and compose plugins).
- For native builds: GCC 11+ or Clang 14+, CMake and Ninja.

## Build

```bash
make build   # Docker cross-build (ARM64)
```

## Run

```bash
make deploy-kv260 IP_KV260=<kv260-ip>
make run-kv260 IP_KV260=<kv260-ip>
```

## Test

```bash
make test               # CTest in Docker (ARM64 via QEMU)
make docker-test-host   # suites that need no target hardware
make cppcheck
```

## Troubleshooting

Open items recorded in [Issues.md](../Issues.md) (2026-12-04):

- gRPC messages are capped at 64 MB.
- The audit of direct PASS results across modules is incomplete.
- Only the first matching RPU instance is used.
