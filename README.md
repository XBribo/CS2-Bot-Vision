<div align="center">

# BotVision

<p>
  <a href="https://github.com/XBribo/CS2-Bot-Vision/releases/latest"><img src="https://img.shields.io/github/v/release/XBribo/CS2-Bot-Vision?style=flat-square" alt="Release"></a>
  <a href="https://github.com/XBribo/CS2-Bot-Vision/releases/latest"><img src="https://img.shields.io/badge/platforms-Windows%20%7C%20Linux-0078D4?style=flat-square" alt="Platforms"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-blue?style=flat-square" alt="License"></a>
</p>

[Docs](https://xbribo.github.io/docs/vision/) · [Quick Start](#quick-start) · [Configuration](#configuration) · [Commands](#commands)

</div>

Let CS2 bots see through gaps that bullets and HE grenades open in smoke.

<details>
<summary>Signature Status</summary>

[![Signature Status](https://raw.githubusercontent.com/XBribo/cs2-bot-signatures/main/.github/docs/summary.svg)](https://github.com/XBribo/cs2-bot-signatures)

</details>

## Quick Start

1. Install Metamod:Source on the server.
2. Download the [Windows or Linux release](https://github.com/XBribo/CS2-Bot-Vision/releases/latest) and copy `addons/` into `game/csgo/`.
3. Restart the server and run `bv_status` to check the plugin.

## Configuration

Edit [`addons/BotVision/config.json`](configs/addons/BotVision/config.json) under `game/csgo/` for persistent settings. Console changes last one session.

| Config key | Console command | Effect |
| --- | --- | --- |
| `smoke.mode` | `bv_smoke_mode [0\|1]` | `0`: plugin density check; `1`: native smoke check |
| `smoke.density_threshold` | `bv_density_threshold [value]` | Lower values make thinner smoke block sight in mode 0 |
| `bullet_holes.enabled` | `bv_bullet_holes [0\|1]` | Account for bullet trails in smoke |
| `commands.server_only` | File only | Restrict settings changes to the server console or RCON |

## Commands

- `bv_test_los [fromX fromY fromZ] x y z [he]`: measure smoke between two points. Living players can omit the start point to measure from their viewpoint. Append `he` to see how much smoke an HE removed. [Reading the output](https://xbribo.github.io/docs/vision/smoke.html#read-a-query)
- `bv_bot_density [slot [value]]`: list or set per-bot thresholds in mode 0. Use `-1` to restore the global threshold.
- `bv_reveal add <slot>`: let bots see this player through smoke. Use `bv_reveal remove <slot>` to undo it, `bv_reveal list` to see who's revealed, or `bv_reveal clear` to reset the list.

Both commands target the current occupant of a slot. Overrides expire on disconnect or map change. Run `bv_status` to check availability.

## Credits

Created by [XBribo](https://github.com/XBribo), with thanks to all contributors.

[![BotVision contributors](https://contrib.rocks/image?repo=XBribo/CS2-Bot-Vision)](https://github.com/XBribo/CS2-Bot-Vision/graphs/contributors)

## License

[GNU Affero General Public License v3.0](LICENSE).
