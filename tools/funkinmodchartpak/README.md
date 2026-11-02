# funkinmodchartpak

Bake supported Lua/Haxe/HScript modchart subsets or JSON operation timelines
into an `.mch` file of **moving
strums and arrows** for PSXFunkin (Omniplasm Engine).

The PlayStation has no Lua runtime, so the modchart is **pre-baked on PC**:
this tool executes the `set{}` / `ease{}` logic in your `modchart.lua`,
samples every mod over the song (beat domain), renders each mod into
per-lane strum offsets (X, Y, angle, scale, alpha, scroll-speed) and writes
a compact binary `.mch`. Baked offsets are clamped against the engine's
base strum layout (`src/note_def.c` + `stage.note.size`: 32px arrows for
4K/5K, 24px for 6K/7K, 16px for 9K, strum row at y = −88) so the final
strum rects — including scale and rotation — stay inside the 320x240
screen. (The engine's parked 5K offscreen lane is left alone.) On the PSX,
`src/modchart.c` loads that file next
to the chart and lerps between keyframes every tick. Because scrolling
arrows are drawn relative to their strum, moving the strums moves the
arrows too.

Zero dependencies: just Python 3 (3.8+).

## Quick start

```sh
# 4K song (default). Key count can also come from the chart json:
python tools/funkinmodchartpak/funkinmodchartpak.py modchart.lua --keys 4 -o ticking.mch

# 9K song: writes 18 lanes (9 player + 9 opponent):
python tools/funkinmodchartpak/funkinmodchartpak.py modchart.lua --keys 9 -o ticking-9k.mch

python tools/funkinmodchartpak/funkinmodchartpak.py modchart.lua --chart song.json -o ticking.mch

# Haxe/HScript compatibility importer (.hx, .hscript, .hxc, .hxs, .hsc)
python tools/funkinmodchartpak/funkinmodchartpak.py modchart.hx --chart song.json -o song.mch

# JSON operation timeline importer
python tools/funkinmodchartpak/funkinmodchartpak.py modchart.json --format json -o song.mch

# Inspect what got baked (human-readable CSV: beat,pos,lane,dx,dy,ang,scl,alpha,spd):
python tools/funkinmodchartpak/funkinmodchartpak.py modchart.lua --keys 4 -o ticking.mch --preview ticking.csv
```

Options:

| flag | default | meaning |
|---|---|---|
| `-o / --out` | (required) | output `.mch` path |
| `--format` | auto | input format: `auto`, `lua`, `haxe`, or `json` |
## Engine script compatibility

MCH7 is a playback/container format, not a Lua or Haxe runtime. The baker
imports a deterministic subset of source scripts and samples its result:

| Engine (adapter baseline) | Recognized input | Current import scope |
|---|---|---|
| Psych Engine 1.0.4 (archived; HScript also checked at 0.7.3) | Lua and HScript source | Lua callback imports for supported `noteTweenX/Y/Angle/Alpha` and deterministic motion forms; HScript imports common `setMod`/`easeMod`, note tweens, and static `setPropertyFromGroup` |
| Nightmare Vision V1 | Haxe/HScript source | Native `ModManager.queueSet`, `queueEase`, `queueSetP`, and `queueEaseP`; step times convert to beats, and percent variants scale values by 100 ([V1 ModManager](https://github.com/NMVTeam/NightmareVision/blob/V1/source/funkin/game/modchart/ModManager.hx)) |
| Codename Engine v1.0.1 (v1.1.0-rc4 not verified) | HScript source | Common static modifier/tween calls; arbitrary lifecycle code and the external FunkinModchart library are not executed |
| Kade Engine 1.8 (archived) | Lua source | Existing Kade callback importer for supported static receptor/tween patterns ([1.8 source](https://github.com/KadeArchive/Kade-Engine/tree/1.8/source)) |
| Base game / V-Slice v0.8.7 | JSON event timeline | Imports transform events expressed in the baker's documented JSON schema; scripted HScript `SongEvent` implementations are not executed ([v0.8.7 scripted event API](https://github.com/FunkinCrew/funkin/blob/v0.8.7/source/funkin/play/event/ScriptedSongEvent.hx)) |

Select an adapter with `--engine auto|psych|nmv|codename|kade|vslice|all`.
`auto` detects source format and recognizes Nightmare Vision's queue API;
choose an engine explicitly when a file uses overlapping syntax. `all` merges
recognized static operations from the applicable adapters for one input file
(Lua callback plus native DSL imports, or generic Haxe/HScript plus Nightmare
Vision queue calls); JSON uses the normalized event importer. It does not merge
separate files or execute arbitrary engine scripts. These baselines cover the
current stable release tags identified for each project, not every historical
commit or release. The latest tagged API family is shared where stable, but
each adapter still requires per-version fixtures before claiming a particular
tag. Codename's v1.1.0 release candidate is not included in the verified
baseline.

This is source translation, not execution of each engine's scripting runtime.
Arbitrary callbacks, imports, runtime state, custom classes, gameplay
conditions, and per-frame expressions cannot generally be represented by a
static transform timeline; unsupported calls are not executed. MCH7 has no
camera-zoom channel. See the upstream projects: [Psych Engine](https://github.com/ShadowMario/FNF-PsychEngine),
[Nightmare Vision](https://github.com/NMVTeam/NightmareVision),
[Codename Engine](https://github.com/CodenameCrew/CodenameEngine),
[Kade Engine](https://github.com/KadeArchive/Kade-Engine), and
[base-game V-Slice](https://github.com/FunkinCrew/funkin).

`iso/chart/frustration-modchart.lua` and `iso/chart/ticking-modchart.lua` are
flattened translations of their PC event timelines. They preserve source
event order and player/opponent mapping; Ticking's percent-valued modifiers
and parabola offsets are converted to the normalized units used by the Lua
DSL. Their baked results remain approximations of the PC runtime because MCH
stores sampled strum transforms, not note-distance-driven effects or per-frame
runtime behavior.

Psych/Kade callback Lua is also recognized when it contains `onUpdate`/`update` or `onCountdownTick` with `noteTweenX/Y/Angle/Alpha` or Kade `setActorX/Y` calls. Common `currentBeat` sine/cosine formulas are baked as lane-specific motion; Kade `curStep >= A and curStep < B` gates and strum loops are expanded. With `--keys 9`, Psych lane indices use `0..8` for the opponent and `9..17` for the player. Older attached 4K scripts such as Cuberoot, Disruption, Applecore, and Disability retain their 4K mapping and repeat the pattern across all 9 lanes per side. Kade camera zoom calls are reported and skipped because `.mch` stores strum motion, not camera state.
| `--keys` | 4 | key count (lanes baked = keys × 2). Overridden by `--chart` |
| `--chart song.json` | — | song chart to take the key count from: explicit `keys` field, else `mania` preset, else counted from its note lanes (both the old `[time, lane, ...]` and the new `{"t", "d", ...}` Psych note formats) |
| `--eps` | 1.0 | decimation tolerance in pixels (matches the file's 1px quantum; larger = smaller files, chunkier motion) |
| `--out-format` | mch7 | output container: `mch7` (independently LZ4-compressed, frame-aligned chunks of up to 16 KiB), `mch6` (single compressed payload), `mch4` (deflate-compressed legacy payload), `mch3` (plain packed legacy form), `mch1` (unpacked legacy), or `mch5` (extended records with independent X/Y scale and skew) |
| `--64bit` | off | use 64-bit positions (bigger files; only needed past MCH1's range) |
| `--no-dedupe` | off | disable keyframe reduction |
| `--reduce-percent` | 100 | target at most this percentage of sampled frames; 100 keeps all frames |
| `--preview out.csv` | — | write per-frame CSV for debugging |
| `--quiet` | off | less output |

MCH7 is the runtime's chunked format. It keeps the compressed chart resident
after the stage-load CD read and alternates two 16 KiB decoded buffers during
playback. The first chunk is decoded before playback, and the next chunk is
preloaded into the second buffer. Chunk refills use RAM, not the CD drive, so
they do not interrupt XA. MCH7 has no configured frame-count cap; its header
stores a 32-bit frame count, and actual limits are available memory and the
filesystem/file-size limits. Legacy output formats may retain their historical
runtime frame limits. MCH7 baking requires the optional `python-lz4` package.

## Putting it in the game

1. Bake, either one song at a time (see above) or every chart in batch:
   drop `<stem>-modchart.lua` next to the chart jsons and run
   `make -f Makefile.mch` from the repo root (wired into
   `make -f Makefile.assets` like the `.cht` step):
   ```sh
   iso/chart/ticking-modchart.lua + iso/chart/ticking.json       -> iso/chart/ticking.mch
   iso/chart/ticking-modchart.lua + iso/chart/ticking-hard.json  -> iso/chart/ticking-hard.mch
   ```
   One shared lua serves every difficulty in `MODCHART_DIFFS` (default
   `easy normal hard`); each output is baked with that difficulty's own
   key count. Key count per output: `<out>-modchart.keys` sidecar (e.g.
   `ticking-hard-modchart.keys`) wins, else `<out>-modchart.chart`
   sidecar pointing at that difficulty's chart, else the shared
   `<stem>-modchart.keys` / `<stem>-modchart.chart`, else the output's
   own `<out>.json`, else 4.
2. Pack it on the disc in its own `modchart` directory. Chart files are mapped in
   `funkin_disc1/2/3.xml` as `\CHART\<week>.<song><diff>.CHT`, e.g.
   `<file name="1.1n.cht" ... source="iso/chart/bopeebo.json.cht"/>`.
   Add a matching block for the same slot with an `.MCH` name:
   ```xml
   <dir name="modchart">
       <file name="1.1n.mch" type="data" source="iso/chart/ticking.mch"/>
   </dir>
   ```
   The engine looks for `\MODCHART\<week>.<song><diff>.MCH` (`E`/`N`/`H`
   difficulty letter) and silently plays the song as a normal chart when
   the file is absent, so modcharted and vanilla songs mix freely.
3. Rebuild the game (`src/modchart.c` is already in the `Makefile`
   disc builds).

## modchart.lua subset

The tool executes the file (it is **not** a regex scraper), supporting
what real modcharts use:

- `clear_log()`, `use_percent(bool)` (`true` divides every mod value by 100)
- `set {beat, value, 'mod', value, 'mod', ...}`
- `ease {beat, dur, easing, value, 'mod', ..., plr = N}`
  (`plr = 1` = player strums, `plr = 2` = opponent, omitted = both;
  mod names are case-insensitive, `'...'` or `"..."`)
- `local x = ...` / `x = ...`, `for i = a, b [, c] do ... end`,
  `for i, v in ipairs{...} / ipairs({...}) do ... end`,
  `if ... then ... [else ...] end` (including single-line form),
  `goto continue` + `::continue::`, `--` comments (`--[[...]]` blocks too),
  `math.pi`, `math.sin/cos/rad/deg/floor`, `%`, `and`/`or`/`not` (incl. the
  `cond and a or b` idiom), `SCALE()` maps
- `local function f(a, b, ...) ... end` + calls (params with lua-nil
  defaults, `return` values incl. inside expressions like `mi(i)`,
  nesting, closures over file locals, `local` scoping so function-locals
  never leak; `from` and friends work as param names)
- `{...}` list literals + 1-based `t[k]` indexing in expressions
  (e.g. `lazy[o + 1]` lane tables)
- file-level `plr = N` scopes following `set`/`ease` calls to that side
  until `plr = nil` (explicit `plr = N` kwarg still wins)
- the NotITG `classics` whirl (`update()` + `aux`/`node`) is integrated
  natively when `--chart` supplies the BPM: per-frame rate
  `classics/100*5*(1+sin(2.5*(t+offset)))` at 60fps, wrapped mod 360 like
  the PC `% 360`, with eases writing `angle` resetting the base exactly
  like the engine (absolute ease values apply before the per-frame
  addition). Without a chart BPM it warns and falls back to the old
  ±120° oscillation stand-in
- Easings: `linear instant inquad outquad inoutquad incubic outcubic
  inoutcubic inquart outquart insine outsine inoutsine inexpo outexpo
  inoutexpo inback outback incirc outcirc inelastic outelastic`
  (unknown names warn and fall back to `linear`)

Beat `b` = chart position `b × 48` (1 beat = 4 steps = 48 sub-steps), so
baked motion stays in sync through BPM changes without needing the BPM.

## Psych callback scripts (`onUpdate` + `noteTweenX/Y/...`)

Files using Psych-style `function onUpdate(elapsed)` with `noteTweenX`,
`noteTweenY`, `noteTweenAngle`, `noteTweenAlpha` are baked by emulating
the script (this is how e.g. `iso/chart/cuberoot-modchart.lua` works):

- `onCreate` / `onSongStart` run once at the start; `onUpdate` is
  evaluated every engine step (1/4 beat); a 16-step section is 4 beats.
  Other callbacks are ignored with a warning.
- Supported calls: `noteTweenX/Y/Angle/Alpha(tag, note, value[,
  duration[, ease]])`, `getSongPosition()`, `math.*`. Unknown calls warn
  once and are skipped. An omitted ease defaults to `linear`, matching
  Psych's own default.
- Beat gates written as `if curBeat >= A and curBeat < B then` start the
  effect at `A` and return strums to base at `B`. A zero-target reset
  tween (e.g. back to `defaultPlayerStrumY0` with 0.5s) becomes a smooth
  glide home over its duration instead of a snap. Outside any gate,
  offsets are exactly 0, so strums sit at their base `note_x`/`note_y`.
- `defaultPlayerStrumX/Y0..3` / `defaultOpponentStrumX/Y0..3` evaluate to
  0, so `default + wave` expressions bake as pure offsets added onto the
  engine's base layout. Note indices follow Psych convention (0–3
  opponent, 4–7 player).
- Pixel values are authored in Psych space (1280x720) and scaled to PSX
  pixels (X ×0.25, Y ×1/3) so waves keep their on-screen amplitude;
  angles (degrees) and alpha (0–1) pass through unchanged. Static tween
  durations are seconds and convert with the song BPM (`--chart`, else a
  warning and beats-as-seconds fallback).
- By default every sampled keyframe is kept. When reduction is enabled,
  keyframes first pass through an error-bounded (Ramer–Douglas–Peucker)
  decimator using `--eps` (default 1.0 pixel); requesting a lower
  `--reduce-percent` can merge additional frames and exceed that error bound.

## How mods map to strums (PSX approximations)

Amplitudes below assume mod value `1.0`. Anything unlisted warns and
bakes as a no-op.

| mods | baked as |
|---|---|
| `moveX` / `movey` | ±100 px X / Y per unit |
| `drunk` | X wobble, ±40 px sine across the beat |
| `tipsy` / `drunkz` | Y wobble, ±32 / ±24 px sine |
| `TipsySpeed` / `drunkspeed` | speeds up the drunk/tipsy sine |
| `zigzag` | X triangle wave, ±32 px |
| `wave` | Y sine, ±20 px |
| `bumpy` / `TanBumpy` (`bumpyoffset` = phase) | Y beat-pop, up to 40 px |
| `digital` (`digitaloffset`, `digitalperiod`) | X stairstep, ±30 px |
| `boost` / `brake` | scroll-speed tweak only (their lean is a distance law ≈ 0 at receptors) |
| `xmod` | per-side scroll-speed multiplier (1.0 = normal) |
| `tiny` (`tinyx`/`tinyy` merge — later pair wins; the engine has one uniform scale) | scale ×(1−v·0.5), so tiny SHRINKS (−50 punches grow 1.25×) |
| `moveZ` | scale + slight Y (fake depth) |
| `flip` / `invert` | positional mirror shift in lane spacings (invert: lane parity; flip: outer-lane spread), not rotation |
| `confusion` | spin rate in deg/beat (fmod-wrapped); `ConfusionOffset` adds static radians → degrees |
| `rotationX/Y/Z`, `dizzy`, `roll` | angle (Y also leans X ±0.5 px/deg) |
| `reverse` / `split` / `alternate` / `cross` | lane-spread / Y-mirror feel (PC `reverse` flips scroll direction: engine-level, approximated) |
| `sudden` / `hidden` / `stealth` | engine note-distance fade (receptors excluded); baked alpha carries only `stealth` with a dead zone below half, then linear to invisible |
| `dark` | no baked effect (dims receptors only on PC; the engine always draws them) |
| `suddenoffset` | no engine knob (fade line is fixed) |
| `ParabolaX/Y/Z`, `ArrowPath` | small baked X/Y/scale offsets (`Parabola*` are percent-scaled in NotITG files, raw in unit files) |

| `beat` | alternating decaying lateral sway each beat (±6 px at full) |
| `twirl` | angle += v×180° (full spin) |
| `mini` | scale ×(1−v·0.5) (100% ≈ half size) |
| `skewx` | X += v·40 px + angle += v·20° (no shear unit on PSX) |
| `centered` / `centeredpath` | pull toward screen center (saturates at 1.0) |
| `digitalz` | depth stairstep twin of `digital` (scale + Y kick) |
| `tornado` / `tornadoz` | XY swirl / depth swirl (2-beat period) |
| `classics` | natively integrated time-domain spin (needs `--chart` BPM) |

Known v1 limits (baking, not bugs): `set` snaps land on the fixed one-step
(1/4-beat) sample grid, so sub-step pulses can alias; `sudden`/`hidden` run as engine
note-distance fades with receptors excluded, like PC;
`suddenoffset` has no engine knob (fade line is fixed); sustain trails
follow X/Y but not angle/alpha; true 3D (`rotationY` perspective,
`ParabolaZ` depth) is faked with X/scale; full-strength PC values are
kept as authored and only the 320x240 screen clamp (`screen fit`
report) trims what cannot fit — violent sections pin at the edges
instead of leaving the screen; the classics sawtooth wraps mod 360 like
PC, so the engine lerps each revolution wrap as a fast rewind (one
frame on PC, one sample on PSX); rendered note size is clamped to
8–64 px (scale follows the key count's note size, so 4K clamps scale to
0.25–2.0) so modstacks can neither vanish nor explode.

## `.mch` format (v1, little-endian)

```
u32 magic   'MCH1' (0x3148434D)
u16 lanes   total strums (keys * 2)
u16 reserved
u32 frames
per frame:
  s32 pos            song pos in 1/12 steps (beat * 48, may be negative)
  s16 spd_p1, spd_p2 scroll-speed x256 per side (256 = 1.0)
  per lane:
    s16 dx, dy       pixel offsets
    s16 ang          decidegrees (degrees * 10, full s16 range, wraps mod 360)
    u16 scl          x256 (256 = 1.0)
    u8  alpha
    u8  pad    bit 0 = ParabolaX/Y/Z or ArrowPath depth; bit 1 = sudden/hidden distance fade;
               bit 2 = hidden direction (visible far, gone near) vs sudden (gone far, visible near)
```

Frames sorted by pos; the engine holds the ends and lerps between
neighbours with integer fixed-point math (see `src/modchart.c`).

## `.mch` format (v4, little-endian, default output)

```
u32 magic   'MCH4' (0x3448434D)
u16 lanes   total strums (keys * 2)
u16 flags   bit 0: 64-bit positions
u32 frames
u32 unpacked   decoded image size in bytes (v1/v2 layout, see above —
               8-byte head per frame, 14-byte head with 64-bit positions)
u32 inner_len  uncompressed inner payload size in bytes
u32 inner_hash FNV-1a over the uncompressed inner payload
u32 comp_len   deflate stream size in bytes
u8  payload[comp_len]  raw deflate (RFC1951) of the v3 inner payload
               (const mask + const table + first-frame raw values +
               zigzag-LEB128 modular deltas, byte-identical to v3)
```

The engine inflates at load (see `src/minf.h`, no intermediate buffer)
and decodes to the same in-memory layout, so playback is bit-identical
to v1/v2/v3. Heavy full-song motion is highly periodic, so even a
modchart-heavy 20-minute song fits under 100KB with no change to
sampling, keyframes, or epsilon (a 3008-beat stress bake keeps all 11051
frames at `--eps 1.0` in ~7.5KB; `frustration` goes 263KB → 30KB).
v1/v2/v3 files keep playing; v4 frame counts go up to 32768 (legacy
containers stay capped at 8192).

## Worked example

The `test_ticking_modchart.lua` next to this README is a real-world
ticking-style modchart (drunk/tipsy intro, confusion spins, zigzag +
flip wiggle 33–94, sudden split-scroll 96–112, digital + confusion 112+,
tiny/xmod outro). Baking it:

```sh
python tools/funkinmodchartpak/funkinmodchartpak.py \
  tools/funkinmodchartpak/test_ticking_modchart.lua --keys 4 \
  -o iso/chart/ticking.mch --preview ticking.csv
# ops: 149  beats: -5.00..127.25  keys: 4  frames: 522  size: 45948 bytes
```

gives a few KB for a 2-minute song with the default `mch4` container
(~46 KB as unpacked `mch1`) — small enough to keep in PSX RAM alongside
the chart.
