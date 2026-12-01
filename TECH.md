# BotVision Developer Guide

## Smoke visibility

- [BotVision.h](src/features/vision/BotVision.h) controls density thresholds and revealed players. A negative per-bot threshold restores the global setting.
- [SmokeDensity.h](src/features/smoke/SmokeDensity.h) provides `Density(from, to, corrected)`. Call it on the server thread with two world-space positions. Pass `true` to include HE and bullet effects. A non-finite result means density is unavailable; use the engine's visibility decision.

## Diagnostics

Use `bv_status` to check hooks and `bv_test_los <x1> <y1> <z1> <x2> <y2> <z2>` to compare raw and corrected density. To measure the geometry cache, compare tick time in the same scene with `bv_geometry_cache 0` and `1`.

### How much density did an HE remove?

Run `bv_test_he <x1> <y1> <z1> <x2> <y2> <z2>` from the server console or RCON. Pick a fixed segment through a smoke and sample it before detonation, while the hole is open, and after recovery. Each invocation reports three values for that segment at the current server time.

| Field | Meaning |
| --- | --- |
| `raw` | Native voxel density accumulated over all active smoke volumes on the segment. |
| `he_only` | Density for the same endpoints with only the admitted HE effects applied per volume. Bullet holes can remain enabled on the server. |
| `removed` | `raw - he_only`, in native density units. An unaffected overlapping smoke still contributes to both values. |

The command schedules no work. It does zero native line queries with an empty smoke list, one when no HE can reach the ray or the raw density is zero, and at most two otherwise. It bypasses the shared geometry cache so that a manual sample and a gameplay query in the same tick cannot reuse each other's effect sets. An unavailable provider prints a diagnostic instead of a clear reading.

### Native smoke density

The following observations are from Windows CS2 1.41.8.1 (SourceRevision 10981323). The plugin calls the engine's `GetSmokeDensityInLine`, so the engine owns the voxel walk and the age weights on the installed build.

- Each smoke has a 32 × 32 × 32 grid with 20-unit cells. Ordinary cells contribute `clamp(cellValue / 50, 0, 1)`. At a blocked boundary the engine also inspects the six face neighbors. The grid bounds describe the simulation domain; individual cells can be empty.
- For each volume, the engine sums the visited contributions and weights the sum by `smoothstep(0.1, 1.5, age) * (1 - smoothstep(17, 22, age))`, with age in seconds. It then adds the volume totals. Values above one are expected. Cell contributions have no segment-length weighting.
- The optional closest point is the nearest reported first positive sample among the volumes. Screen opacity also depends on the client's rendering inputs, including noise and scene depth.

### How an HE enters the calculation

On detonation, the plugin uses the published explosion position and tick. It tests each smoke's saved initial source centers. A source must be strictly closer than 256 units and pass the existing obstruction trace for this smoke to be admitted. The cached bounds enclose the actual centers, so a blast at least 256 units from that box can skip the source loop entirely. A box overlap still requires the individual distance and trace checks.

Sampling uses the admitted volume's identity and birth time. The shader-derived rules retain up to five events with ages in `[0, 5)`. A smoke must already have been more than 0.4 seconds old at detonation. Each event acts on samples strictly inside 250 units, and can shift the sample position used by the next event. Event order matters when holes overlap.

For example, at age 2.75 seconds and radius 220, the radial term is 0.5. Adding the recovery term and applying the residual scale gives a density **factor** of about 0.79143 for this sample. The plugin maps that factor onto the native voxel contribution before accumulation. Client scene-depth terms and the HE's separate explosion particles are outside this density measurement.

## Build from source

Initialize dependencies with `git submodule update --init --recursive`. Run `./build.ps1 -Windows` or `./build.ps1 -Linux` (WSL). Packages are written to `dist/`.

For the smoke/HE regression cases, configure with `-DBOT_VISION_BUILD_TESTS=ON`, build the `smoke_he_tests` target, and run `ctest --test-dir build -C Release --output-on-failure`.
