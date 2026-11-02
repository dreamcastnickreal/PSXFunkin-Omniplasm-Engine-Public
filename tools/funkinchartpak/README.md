# funkinchartpak

Packs Friday Night Funkin' chart JSON into the `.cht` binary the PSX port
plays. Chart families are auto-detected per input file:

| family | what it looks like | notes |
|---|---|---|
| Psych legacy / Kade / vanilla | `{"song": {sections with `sectionNotes: [[ms, lane, len, type?]]`}}` | lanes are `mustHitSection`-relative |
| Psych 1.0 | same, plus `"format": "psych_v1"` (absolute lanes, `sectionBeats`, int note types, inline `lane < 0` events) | |
| NightmareVision | `keys`/`lanes` fields, `{t, d, l[, k]}` dict notes (absolute when marked `nmv2` or accompanied by lane metadata), `sectionBeats`, `timeChanges: [{t, b\|bpm, n, d}]`, events `[{strumTime, events: [{type, values}]}]` | |
| V-Slice / base game | `"version"` + `"scrollSpeed"`, notes per difficulty `[{t, d[, l, k, p]}]` (absolute lanes), events `[{t, e, v}]` | needs `--meta` (or `--bpm`) |
| CodenameEngine | `"codenameChart": true`, `strumLines` (`position`/`keyCount`/`notes: [{time, id, sLen, type}]`), `noteTypes [...]`, events `[{time, name, params}]`, meta embedded or `--meta` | gf strumline notes are skipped (no PSX lane) |

## Usage

```sh
funkinchartpak song.json [--diff NAME] [--meta FILE] [--bpm BPM] [--sides absolute|relative|auto] [--alt alt-notes.json] [--alt-mode bg|hud] [--alt-side both|player|opponent|none]
```

- `--diff`: V-Slice difficulty to pack (`notes` object key). Defaults to
  `normal`, else the first available. (Other families pack one
  difficulty per file already.)
- `--meta`: metadata file (V-Slice `meta.json` with `timeChanges`,
  Codename `meta.json` with `bpm`). Also read from `timeChanges` inside
  the chart when present, and from embedded Codename `meta`.
- `--bpm`: fallback initial BPM when a chart carries no usable BPM info.
- `--alt alt-notes.json`: merge a second section-based chart using the primary chart's timing. If omitted, the packer automatically checks for `<song>-alt-notes.json` (for example `applecore.json` uses `applecore-alt-notes.json`). Alternate notes are display-only and do not affect scoring or input.
- `--alt-mode bg|hud` (default `bg`): render alternate notes behind the HUD or on the normal HUD layer. The alternate chart may set root `"alt_mode": "bg"` or `"hud"`, or root `"alt_bg": true|false`.
- `--alt-side both|player|opponent|none` (default `opponent`): when using `bg`, choose which side's alternate notes receive the background flag. The alternate chart may set root `"alt_bg_side": "opponent"` (command-line values are fallback defaults). Individual alternate object notes may override this with `"alt_bg": true|false` and `"alt_bg_side": "player"|"opponent"|"both"|"none"`.
- Alternate notes target `opponent2` by default, so they animate `ochar2`; set chart-level `"alt_character": "player2"` or per-note `"alt_character": "pchar2"`/`"ochar2"` to select another extra character.
- `--sides absolute|relative|auto` (default `auto`): lane-ownership rule
  for section charts. `absolute` (0–3 player, 4–7 opponent, the
  Psych-1.0/NightmareVision/V-Slice convention) is auto-selected for
  `psych_v1`/`nmv2` charts and dict charts with explicit `keys`/`lanes`; anything else stays
  legacy `mustHitSection`-relative. Override it if a chart disagrees —
  the packer always prints `side split: player X / opponent Y` so you
  can see which reading won.

Output is `<input>.cht`, same binary format as before (`UCV1`, 15-byte
header, 12-byte sections, 14-byte notes, 32-byte events + string blob).

## Disc layout

Stage definitions provide a filesystem-safe `song_name` for every song. The
runtime first looks for charts in the per-song layout:

```text
CHART/<song_name>/<week>.<week_song><difficulty>.CHT
MODCHART/<song_name>/<week>.<week_song><difficulty>.MCH
```

`difficulty` is `E`, `N`, or `H`; for example, Ticking uses
`CHART/ticking/4.9N.CHT` and `MODCHART/ticking/4.9N.MCH`. The runtime also
accepts the compact numeric filename inside the song directory and the legacy
flat `1.1N.CHT`/`1.1N.MCH` paths, so assets can be migrated one song at a time.

## Note kinds

Psych, NightmareVision, V-Slice, and Codename notes use one shared PSX note
mapping, so a supported note kind has the same behavior in every chart
family. String names are case-insensitive; Psych numeric note types and
Codename `noteTypes` indices resolve through that same mapping.

Mapped to the engine's note flags: `Alt Animation` / `Alt Anim Note` /
`mom`, `Hurt Note`, `HD Note`, `Static Note`, `Phantom Note`, `police`,
`magic`, `Half Slam Lane 1/2/3`, `Normal Slam`, `AS Bud Note`,
`Yoshi Note`, `GF Sing`, `GF Duet`, `No Animation` / `No Anim Note`,
plus Psych 0.1–0.3 numeric types (`0`-`5`) and Codename `noteTypes`
indices. Unknown kinds warn once and pack as normal notes. (Legacy
quirk preserved: an `altAnim` section still forces alt animation on
opponent array-notes.)

## Events

The Psych-compatible subset from before is unchanged (`Change Scroll
Speed`, `Add Camera Zoom`, `Set Zoom`, `Lyrics`, `Screen Shake`, ...),
plus:

- `Play Animation` now stores the animation **name** (was a broken `0`),
  character mapping: bf/player/`1` → player, dad/opponent/`0` → opponent,
  gf/`2` → girlfriend.
- `Change Character` stores the character **name** (numeric IDs still work
  for stages).
- `Add Subtitle` text is now actually stored (it was dropped before).
- Psych inline events, NightmareVision events, V-Slice events, and Codename
  events are normalized through the same PSX event mapping. Supported event
  names therefore have the same encoded behavior across chart families;
  engine-specific parameter objects are translated before encoding.
- New-engine events with engine equivalents: `FocusCamera` /
  `Camera Movement` / `Move Camera` drive section camera focus (sections
  keep their `mustHitSection` focus until the first such event reaches
  them), `Add Camera Zoom` maps camera and HUD zoom values, and
  `ZoomCamera` / `Zoom Camera` / `Camera Zoom` → set-zoom,
  `PlayAnimation` / `Play Animation` → play-anim. `Song Event` markers
  are ignored because they are not visible dialogue. Anything else warns
  once and is skipped.

Section-less charts (V-Slice, Codename) get measure-tiled sections
(`beatsPerMeasure × stepsPerBeat`, default 16 steps) with BPM flags from
the song's BPM timeline.
