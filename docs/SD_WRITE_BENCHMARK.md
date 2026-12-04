# Qt SD-card write benchmark

This diagnostic utility is part of the test-only targets. It is not included in ordinary EgoApp builds or the shipped application.

## macOS quick start

Requirements:

- macOS with the SD card mounted at `/Volumes/SD_EGO` (or pass another mounted directory);
- CMake and an Xcode Command Line Tools compiler;
- the project's Qt 6.7.x development kit, including Qt Multimedia. The project currently targets Qt 6.7 on macOS to preserve its macOS 11 deployment baseline.

From the repository root:

```bash
bash scripts/run_sd_write_benchmark_macos.sh
```

If Qt is installed in a non-default location, set `QT_PREFIX`:

```bash
QT_PREFIX="$HOME/Qt/6.7.3/macos" bash scripts/run_sd_write_benchmark_macos.sh
```

The script builds only the `sd_write_benchmark` target in Release mode, runs its small local smoke test, and then starts the SD-card measurements. It does not build or launch the EgoApp UI.

To include a real audio import through the same Qt Multimedia decoder format used by `SdContentModel`, pass a source file stored on the Mac's internal drive:

```bash
bash scripts/run_sd_write_benchmark_macos.sh /Volumes/SD_EGO "/path/to/source-audio-file"
```

This runs the source through `QAudioDecoder` as stereo, signed 16-bit PCM at 44.1 kHz, and compares three output paths: reopening `QFile` for every decoded buffer, one long-lived `QFile`, and the production `MediaImportService` `QSaveFile` writer.

The optional legacy SoX converter can also be measured by passing a third argument:

```bash
bash scripts/run_sd_write_benchmark_macos.sh /Volumes/SD_EGO "/path/to/source-audio-file" "/path/to/source-audio-file"
```

The SoX run is a legacy-path reference, not the primary EgoApp import path. The benchmark stages the source under a unique temporary basename to avoid colliding with the converter's basename-derived temp WAV. The current legacy converter reads the temporary WAV data into a QByteArray before writing the destination, so use a moderate representative source file and expect memory use to scale with the converted output size. Source-staging copy time is recorded separately and excluded from conversion timing.

## Manual build and run

If you prefer not to use the helper script:

```bash
cmake -S . -B build-sd-write-benchmark \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.7.3/macos" \
  -DBUILD_TESTING=ON \
  -DEGOGIG_BUILD_CONVERTER=ON \
  -DEGOGIG_ENABLE_RELEASE_PACKAGING=OFF \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="$(uname -m)"

cmake --build build-sd-write-benchmark --target sd_write_benchmark --config Release --parallel

./build-sd-write-benchmark/MainApplication/tests/sd_write_benchmark \
  --target-dir /Volumes/SD_EGO \
  --size-mib 256 \
  --repeats 2
```

## What is measured

### Synthetic PCM output

Each scenario writes a deterministic WAV file with a 44-byte PCM header and a configurable payload (default 256 MiB). The benchmark compares:

- `QFile`: open, append one chunk, close for every chunk (legacy lifetime pattern);
- `QFile`: one open for the entire output;
- `MediaImportService::createWavOutputFile()`: the exact production writer factory, currently backed by `QSaveFile` with direct-write fallback disabled.

The one-open and production-writer scenarios use chunk sizes 16, 64, 256, and 1024 KiB. The per-chunk reopen comparison uses the first two chunk sizes. Every successful output is checked for file size, WAV header, and SHA-256 payload integrity.

The report separates payload-write time, WAV-header finalization, Qt `flush()`, and close/`QSaveFile::commit()`. The main throughput value includes open/finalization/flush/close-or-commit, but excludes the subsequent readback verification.

### Real Qt decoder output (optional)

When `--audio-input` is supplied, the benchmark decodes the same source independently for each writer strategy using the same requested output format as the current `SdContentModel`. It records:

- decoded PCM bytes and number/average size of `QAudioBuffer` objects;
- total decode-plus-output wall time;
- accumulated time spent inside decoded-buffer write callbacks;
- header finalization, flush, commit/close, and readback verification;
- WAV header and SHA-256 integrity results.

This is an end-to-end decode-and-write measurement. The callback time is the time spent writing buffers; the remaining wall time also includes decoder work, event-loop scheduling, and other overhead, so it must not be presented as a pure decoder benchmark.

Use an input file on the Mac's internal drive if the goal is to isolate writes to the SD card. Reading the source from the same SD card would mix input-read and output-write performance.

### Legacy SoX output (optional)

When the build includes `converter-lib`, `--sox-input` runs the existing `Resampler::convertFile()` path and measures its full conversion plus destination-write time. That legacy implementation creates a temporary WAV in the system temp directory, then reads it and writes the result to the destination. The benchmark checks that the result is readable and records its SHA-256.

## Safety and output

- The utility requires an existing target directory; it never accesses a raw disk device.
- It creates a new, uniquely named `EgoAppQtBenchmark_*` folder inside the selected directory.
- It never formats, partitions, overwrites, or deletes pre-existing user files.
- Successful synthetic and Qt-decoder test WAVs are removed after integrity verification.
- A failed output is retained for diagnosis.
- The JSON report is written incrementally, so completed results survive an interrupted run.
- Upload `EgoApp_Qt_Benchmark_Report.json` from the generated run folder.

Default run duration depends on the SD card. The default synthetic workload is 256 MiB per scenario and two repeats. Do not remove the card until the program exits.

Readback speed is recorded only as part of integrity verification and is not treated as SD read throughput: macOS may satisfy the read from its filesystem cache. The small JSON report is updated between scenarios; report writes are outside the timed intervals. Qt `flush()` and `QSaveFile::commit()` are measured as the production code uses them; the benchmark does not add an extra `fsync()` that the production import path does not currently call.
