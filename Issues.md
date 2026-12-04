# Zion-HAL: Review Issues

> **Status (fix pass, 2026-12-04):** H1–H5 fixed (each verified; commits on master).
> M5 fixed (watchdog opens gated behind `HAL_ALLOW_WATCHDOG_ACCESS=1`).
> M1, M2, M3, M6 fixed. M4 only partially: the two examples named in the issue
> (watchdog absent-hardware PASS, reliability testPowerCycling) are fixed; the
> full module-by-module audit of the remaining ~159 direct PASS assignments is
> still outstanding. L1–L5 fixed. Remaining known gaps: H4's 64 MB message cap
> unchanged, M4 audit incomplete, M6 "only first matching RPU instance" unchanged.

Reviewed: `master` at `a2df607`, 2026-12-04.

## Scope and method

- Native x86_64 build (CMake + Ninja, default `HAL_PLATFORM=kv260`): succeeded.
- Run: `test_ps_pl_axi`, `test_platform_detect`, `test_can_bus`.
- Server probed on `127.0.0.1` using the `can_bus` module.
- **Not done:** Docker/ARM64 build, cppcheck, the full test suite, any real hardware.
- The roughly 40k lines of module code were only sampled and text-searched.

Each issue is marked **Reproduced** (observed by running it) or **Code reading** (not exercised).

## Summary

| ID | Severity | Issue | Evidence |
|----|----------|-------|----------|
| H1 | High | Test programs exit 0 regardless of results | Code reading; exit 0 seen on an all-skip run |
| H2 | High | gRPC monitoring returns placeholder values | Reproduced |
| H3 | High | Server aborts on SIGTERM with a stream open | Reproduced |
| H4 | High | Server is unauthenticated and network-exposed by default | Code reading; insecure warning seen |
| H5 | High | Bad module config is ignored and all tests run | Reproduced |
| H6 | High | Streaming modes ignore `test_names` and run every test | Code reading |
| M1 | Medium | Only one active run tracked per module | Code reading |
| M2 | Medium | Possible double join on Stop versus cancel | Code reading |
| M3 | Medium | Request fields are silently ignored | Code reading |
| M4 | Medium | Many checks report PASS without verifying anything | Code reading |
| M5 | Medium | Watchdog queries may leave the watchdog armed | Code reading |
| M6 | Medium | RPU start/stop can pass when the core did not start | Code reading |
| L1 | Low | Weak SSH handling in deploy targets | Code reading |
| L2 | Low | Unverified source download in Dockerfile | Code reading |
| L3 | Low | `make_completion.bash` does not parse | Reproduced |
| L4 | Low | README formatting and platform details | Code reading |
| L5 | Low | Sources compiled repeatedly | Code reading |

## High

### H1. Test programs exit 0 regardless of results

**Where:** `src/test_runner.h`, `runTestApp` (line 292; returns at 308, 331, 357, 384, 420, 429)

**Problem:** Every mode returns 0 after printing results, including the unknown-mode fallback. Return value 1 is used only for argument errors. 38 test programs use this function.

**Impact:** `make test` and the `test` stage in `.basecamp.yml` cannot fail on a `FAIL` or `ERROR` result. Only crashes, timeouts and similar abnormal exits are caught.

**Fix:** Accumulate the results and return non-zero on any `FAIL`, `ERROR`, `TIMEOUT` or `ABORTED`. Decide how an all-`SKIPPED` run should appear (CTest `SKIP_RETURN_CODE` is one option). Make the unknown-mode fallback an error.

**Verify:** A test with a forced failure makes `ctest` fail. Expect existing failures to surface once this lands.

### H2. gRPC monitoring returns placeholder values

**Where:** `protos/server/typed_module_handler.h:273`

```cpp
item.reader = [name]() -> std::string { return name + ":0"; };
```

**Observed:** requesting `cpu_temp_C` returned `cpu_temp_C = cpu_temp_C:0` on every cycle.

**Impact:** Clients receive data that looks like a reading but is not. The same placeholder is copied into each result's `monitoring` map.

**Fix:** Move the real readers (`trZionMonitorItems` in `src/test_runner.h`) into a shared unit and look items up by name. Reject unknown names with `INVALID_ARGUMENT`. Guard the board-specific paths, for example the GPU devfreq path.

### H3. Server aborts on SIGTERM with a stream open

**Where:** `protos/server/hal_server_main.cpp:33-37`, `105-106`

**Problem:** `OnSignal` writes to `std::cout` and calls `g_server->Shutdown()` from signal context. Neither is async-signal-safe.

**Observed:** with a `run_forever` long-term stream active, SIGTERM produced `RAW: Potential Mutex deadlock` followed by `dying due to potential deadlock` and a core dump. The detector message comes from the Abseil library on the test host; other builds may hang instead (not tested).

**Fix:** Block SIGINT/SIGTERM in all threads and handle them with `sigwait` on a dedicated thread. Call `Shutdown(deadline)` there so open streams are cancelled. Check that long-running RPCs then exit.

**Verify:** SIGTERM with an open stream exits cleanly with status 0.

### H4. Server is unauthenticated and network-exposed by default

**Where:** `protos/server/hal_server_main.cpp:54`, `80`, `84`

**Problem:**
- The default address is `0.0.0.0:50051`.
- Without TLS variables the server uses insecure credentials.
- Setting only one of `HAL_TLS_CERT` and `HAL_TLS_KEY` also falls back to insecure.
- TLS without `HAL_TLS_CA` does not authenticate clients.
- Maximum message size is 64 MB (lines 95-96).

**Impact:** Anyone who can reach the port can run hardware tests, including stress loads, and stop other clients' runs.

**Fix:** Default to `127.0.0.1`. Fail on a partial TLS configuration. Require an explicit flag for insecure listening on a non-loopback address.

### H5. Bad module config is ignored and all tests run

**Where:** `protos/server/typed_module_handler.h:440-442`

**Problem:** The return value of `UnpackTo` is discarded. On failure the config stays empty, and an empty `test_names` means "run all".

**Observed:** a `hal.modules.cpu.Config` sent to `can_bus` returned an OK status with a result payload.

**Impact:** A client mistake can start more tests than intended, including disruptive ones.

**Fix:** Return `INVALID_ARGUMENT` when a non-empty `Any` fails to unpack, in all four modes.

### H6. Streaming modes ignore `test_names` and run every test

**Where:** `protos/server/typed_module_handler.h`, `StartLongTerm`, `StartMonitoring`, `StartEventBased` (config unpacked at lines 223, 264, 329)

**Problem:** Each mode unpacks the config into `cfg` and never uses it. The `TestBase` background loops always call `runAllTests()`. Only `RunSingleShot` honours the selection.

**Impact:** Selecting one test in a streaming mode runs the whole module, including disruptive tests, repeatedly.

**Fix:** Pass the selected names into the background loops and call `runSelectedTests`.

## Medium

### M1. Only one active run tracked per module

**Where:** `typed_module_handler.h:452-460`; `StoreActive` at 229, 278, 351

A second stream on the same module overwrites `active_module_`. Whichever run ends first clears the pointer, so the other can no longer be stopped or paused through the API.

**Fix:** Either reject a second run with `ALREADY_EXISTS` or `RESOURCE_EXHAUSTED`, or keep a map keyed by session ID.

### M2. Possible double join on Stop versus cancel

**Where:** `typed_module_handler.h:389` and `447`; `TestBase::stop` in `src/lib_base.cpp`

`Stop()` calls `stop()` while holding `active_mu_`, but the cancel path in `WaitOrCancel` calls `m.stop()` without it. Both can reach `monitoring_thread_.join()` at once, which is undefined behaviour.

**Fix:** Serialise `TestBase::stop()` with its own mutex.

### M3. Request fields are silently ignored

- `session_id` in Stop, Pause and Resume is not used (`hal_service_impl.cpp`, from line 89).
- `EventCondition.expression` is only used as a description (`typed_module_handler.h:335-338`). With an empty `test_name` the event never fires (line 343).
- `common` is unused in `RunSingleShot`.

**Fix:** Implement each field or reject requests that set it.

### M4. Many checks report PASS without verifying anything

A text search found 161 direct `status = hal::Status::PASS` assignments. Not all are necessarily wrong. Examples that are:
- `watchdog_and_reset_lib.cpp`, from lines 72, 183 and 233: an absent watchdog can yield PASS.
- `reliability_lib.cpp`, `testPowerCycling`: status is PASS even when panic or filesystem-error warnings are recorded.

`SKIPPED` appears only in the CAN, FPGA fabric and RPU libraries.

**Fix:** Audit module by module. Use `SKIPPED` for missing hardware and `FAIL` for failed checks.

### M5. Watchdog queries may leave the watchdog armed

**Where:** `watchdog_and_reset_lib.cpp:86, 195, 245, 397`; `functional_safety_lib.cpp:296`

Opening `/dev/watchdog0` starts the timer. Writing `V` before closing does not disarm it when the driver has `nowayout` set or lacks magic close.

**Impact:** Running a "query only" test could reboot the board.

**Fix:** Read the information from `/sys/class/watchdog/watchdog0/` where possible. Otherwise gate device opening behind an explicit environment variable, as the RPU control test does.

### M6. RPU start/stop can pass when the core did not start

**Where:** `rpu_lib.cpp:354-372`

After writing `start`, a state of `offline` is accepted as success, and an empty state also passes the returned result. Write errors are not checked. Only the first matching instance is exercised.

**Fix:** Require `running` after start, check stream state after writing, and consider restoring the original state.

## Low

### L1. Weak SSH handling in deploy targets
`Makefile:38-42`: default user is `root`, host key checking is disabled, and `sshpass -p` exposes the password in the process list. Use SSH keys and keep host checking on. The remote path `/tmp/acu-test` is predictable and is removed and recreated on each deploy.

### L2. Unverified source download in Dockerfile
`docker/Dockerfile:37-50` fetches gRPC v1.30.2 plugin sources with `wget` and compiles them without checksums. Verify hashes, or use the distribution's `protobuf-compiler-grpc` package. The `builder` user is also added to the `sudo` group (line 69).

### L3. `make_completion.bash` does not parse
The file is collapsed onto a single line. `bash -n make_completion.bash` fails with `syntax error near unexpected token 'then'`. `make setup-completion` adds it to `~/.bashrc`, so new shells would report the error. It also looks for `build/bin`, while binaries are in `build/cross/bin`.

### L4. README formatting and platform details
The lower half of `README.md` (from line 57) has lost its line breaks. It mentions Ubuntu 22.04 and 24.04, and device details (`v3d`, `rpivid`) that appear to come from another board. Confirm against the Zion hardware.

### L5. Sources compiled repeatedly
`CMakeLists.txt:70-74` compiles all sources again for both the static and shared aggregate libraries, in addition to the per-module libraries. An object library would reduce build time, which matters under QEMU.

## Suggested order

1. H1, H3, H5, H6 (small and contained).
2. H2, H4.
3. M5, because it can affect a live board; do this before running the suite on hardware.
4. M1, M2, M3.
5. M4, M6.
6. Low items.
