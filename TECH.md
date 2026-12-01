# BotVision Developer Guide

## Reading a smoke query

In [`bv_test_los`](README.md#commands), `raw` is the total smoke density along the line. The engine adds up contributions from each cell and each overlapping smoke, so a reading above 1 is normal.

| Mode | How to read the result |
| --- | --- |
| Default | `blocked` is true when the density after HE and bullet effects is positive and reaches the global threshold. |
| `he` | `he_only` uses native samples with HE effects but no bullet holes. `removed = raw - he_only`. Keep the endpoints fixed when comparing before and after detonation. |

The HE probe bypasses the shared geometry cache. To measure the cache's effect on gameplay queries, compare tick times in the same scene with `bv_geometry_cache 0` and `1`.

## Sampling and HE occlusion

Mode 0 applies bullet and HE effects along the engine's path through 20-unit smoke cells. The engine weights each smoke by age. Mode 1 uses the game's own visibility check.

- **Smoke selection (< 256 units):** The blast must have a clear trace to at least one [initial smoke source](src/features/smoke/SmokeSources.h), and the smoke must be more than 0.4 seconds old when the HE detonates.
- **Sample radius (< 250 units):** Inside an affected smoke, each HE changes only samples within this radius of its blast. The [effect calculation](src/features/smoke/SmokeEffects.cpp) applies up to five HEs in order because one can shift the sample position for the next. Each expires after five seconds.

## Build and test

Initialize dependencies with `git submodule update --init --recursive`. Run `./build.ps1 -Windows` or `./build.ps1 -Linux` (WSL); packages are written to `dist/`.

To run the smoke/HE regression tests:

```sh
cmake -S . -B build -DBOT_VISION_BUILD_TESTS=ON
cmake --build build --config Release --target smoke_he_tests
ctest --test-dir build -C Release --output-on-failure
```
