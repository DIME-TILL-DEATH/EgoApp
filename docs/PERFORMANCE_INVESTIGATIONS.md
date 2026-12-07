# Performance investigations

**Status:** initial synthetic CI baselines recorded; device-specific validation remains open. No production optimization has been approved or implemented.

This report records the current behavior, measurement method, and limits for Roadmap items 6.1 and 6.2. The benchmark executable is diagnostic and intentionally does not define pass/fail performance thresholds.

## 6.1 — Filesystem work in playlist `data()`

### Current behavior

`PlaylistModel::data()` performs media-presence checks on demand:

- `MidiExistRole` resolves the track-1 path, checks the WAV file, then checks the corresponding `.mid` file.
- `FileMissingRole` checks both linked tracks.
- `T1MissingRole` and `T2MissingRole` each check their respective track again.

The QML playlist delegate binds all four roles. Qt Quick `ListView` creates delegates as needed, so a full scan of every playlist row is not equivalent to the normal visible viewport; the benchmark below deliberately measures a full sweep as a repeatable upper-workload sample.

### CI baseline

The Release benchmark creates a temporary workspace with 1,000 playlist entries and three empty media files per entry. It performs 15 full sweeps, each querying all four roles for every row (4,000 role requests per sweep).

| Run | Median per sweep | p95 per sweep |
|---|---:|---:|
| Initial exploratory run | 50.712 ms | 55.435 ms |
| Repeated run | 26.053 ms | 26.657 ms |

The difference between runs is substantial despite the same playlist workload. This demonstrates runner/load variability and is a reason not to introduce a CI threshold from these numbers. Both runs use the runner's local temporary filesystem, not removable media.

**Finding:** repeated filesystem metadata checks are present in the hot model-data path. The current CI evidence does not establish a user-visible delay on a real SD card, and does not justify a cache yet. A cache would need explicit invalidation and stale-state semantics for workspace changes and filesystem events.

## 6.2 — Audio callback allocations and locking

### Current behavior

A successful `AudioMixer::readData()` call constructs two scratch `QByteArray` buffers. The method holds `m_mutex` while it checks stream availability, reads both sources, mixes samples, and updates the playback cursor. Settings and stream-state updates use the same mutex.

The benchmark times the complete `QIODevice::read()` path and runs a concurrent settings-update thread. The setter-call latency is a proxy for lock wait plus scheduling/measurement overhead; it is not direct instrumentation of mutex wait or hold time.

### CI baseline

Configuration: GitHub-hosted Ubuntu 22.04.5 LTS, Qt 6.12.1, CMake 3.25.2, Release build, four reported ideal threads. The source is in-memory `QBuffer` PCM at 44.1 kHz, stereo, signed 16-bit. Each request is 4,096 bytes (1,024 stereo frames), corresponding to a nominal 23,219 µs block duration at that format. Six rounds process 5,292,000 output bytes and 1,296 successful callbacks per mode.

| Metric | No competing setter | Concurrent settings updates |
|---|---:|---:|
| Callback p50 | 4.500 µs | 4.675 µs |
| Callback p95 | 4.537 µs | 8.103 µs |
| Callback p99 | 4.824 µs | 10.608 µs |
| Callback maximum | 248.405 µs | 978.155 µs |

The concurrent run collected 4,335 setter samples. Setter-call latency was 40 ns at p50, 41 ns at p95, and 1.395 ms maximum. The maximum is sensitive to scheduler delays; this proxy cannot isolate mutex wait from thread scheduling.

There are two scratch `QByteArray` buffers constructed per successful callback (2,592 buffer constructions over the 1,296 callbacks in each mode).

**Finding:** the synthetic in-memory run does not show callback work approaching the nominal block duration, even with a competing settings thread. It does not exercise `QAudioSink`, decoder starvation, physical output hardware, or actual underruns. It therefore does not justify a real-time synchronization redesign or establish underrun-free playback.

## Reproducing the benchmark

The target is built when `BUILD_TESTING=ON`, but it is not registered with CTest and is not part of ordinary application builds. CI builds it in Release mode and uploads its text output as an artifact.

For a removable-media filesystem measurement, build the target with the project's supported Qt toolchain and set `EGOGIG_PERF_WORKSPACE_ROOT` to a directory on the mounted card:

```sh
cmake -S . -B build-performance \
  -DBUILD_TESTING=ON \
  -DCMAKE_BUILD_TYPE=Release \
  -DEGOGIG_BUILD_CONVERTER=OFF \
  -DEGOGIG_ENABLE_RELEASE_PACKAGING=OFF \
  -DCMAKE_PREFIX_PATH="$QT_ROOT_DIR"

cmake --build build-performance --config Release \
  --target performance_benchmarks --parallel 2

EGOGIG_PERF_WORKSPACE_ROOT="/path/to/mounted/SD/root" \
  ./build-performance/MainApplication/tests/performance_benchmarks
```

The benchmark creates a uniquely named temporary subdirectory under that root and removes it when the run finishes; it does not use or alter existing playlist/media files. If the variable is unset, it uses the system temporary directory. On multi-configuration Windows builds, run the generated Release executable under `MainApplication/tests/Release/`.

The audio portion remains an in-memory mixer benchmark. Completing the audio investigation requires profiling representative playback through the actual output path on physical hardware and recording callback timing and underrun behavior.

## Decision

- Do not add a playlist cache until measurements on representative removable media demonstrate a user-visible problem and an invalidation design is tested.
- Do not redesign AudioMixer allocation or synchronization based only on the synthetic QBuffer results.
- Keep Roadmap section 6 open until the removable-media and physical-audio measurements, configuration, and observed user impact are recorded.
