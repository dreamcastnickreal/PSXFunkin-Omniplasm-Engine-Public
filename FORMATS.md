# PSXFunkin Formats

## TIM files

In [iso/](/iso/), you can find .png files with .txt files alongside them. This txt file describes 5 things.

`TextureX TextureY PaletteX PaletteY BPP`

The texture and palette positions are in VRAM, the texture positions are expected to be TPage aligned, where TPages are 64x256, and there are 16 TPages horizontally, and 2 TPages vertically, meaning there's a 1024x512 VRAM.

The top left 320x480 area of VRAM is dedicated to the framebuffers. The bottom left 256x32 area of VRAM is dedicated to palettes.

BPP can be 4 or 8, where 4bpp can have 16 colours (including transparency if any), and 8bpp can have 256 colours (including transparency if any).

Textures should only be up to 256x256, which for 4bpp is 1x1 TPages, and for 8bpp is 2x1 TPages.

You should keep TPage and VRAM space in mind when positioning them. Look at the default included txt files for reference.

TIMs should be packed into .arc files, and you can control the dependencies and rules of .tim conversion and packing in [Makefile.tim](/Makefile.tim).

## XA files

In [iso/music/](/iso/music/), you can find .ogg files with .txt files for various groups of .xa files. The txt files are pretty obvious, so I won't go into much more detail here.

You can control the dependencies and rules of .xa conversion and interleaving in [Makefile.xa](/Makefile.xa).

You must change the lengths in [/src/audio_def.h](audio_def.h) if you modify the oggs.

## CHT files

In [iso/chart/](/iso/chart/), you can find .json files. These .json files will be converted to .cht files that are significantly smaller and can be played by the game. `tools/funkinchartpak` auto-detects the chart family (Psych legacy/1.0, Kade, NightmareVision `{t,d,l}` notes + `timeChanges`, V-Slice `version`/`scrollSpeed` notes with `--diff`/`--meta`, CodenameEngine `strumLines` with `--meta`) — see `tools/funkinchartpak/README.md`.

## MCH files (baked modcharts)

`tools/funkinmodchartpak` bakes a NotITG/Psych-style `modchart.lua` (`set{}`/`ease{}` ops) into a `.mch` file of moving strums and arrows (per-lane X/Y/angle/scale/alpha/scroll-speed keyframes, see `tools/funkinmodchartpak/README.md`). The default `mch4` container deflate-compresses the keyframes losslessly, so even a modchart-heavy 20-minute song fits under 100KB with identical sampling, frames, and epsilon. Pack one in a `modchart` dir in `funkin_discN.xml` using the same song-slot name the chart uses (`\MODCHART\<week>.<song><diff>.MCH`, e.g. `1.1n.mch`). Songs without an `.mch` play exactly as before.

## Compressed TIM and ARC assets

`funkintimconv` writes `ZIM5` TIMs: a 16-byte header (`magic`,
uncompressed size, compressed size, CRC-32, all little-endian) followed by
an LZ4 raw block (encoded with LZ4HC on PC). LZ4 is byte-oriented, so it
decodes ~10x faster than deflate on the R3000 and per-frame texture
uploads never stall the animation clock. Legacy `ZIM4` TIMs (same header
around a raw RFC1951 deflate stream) still decode via Minf.

`funkinarcpak` writes uncompressed ARC containers: the classic 16-byte
directory entries pointing at the (still compressed) TIM blobs inside.
The runtime keeps the ARC compressed in RAM and `Gfx_LoadTex` streams one
TIM at a time through a per-ARC cache (up to 64 inflated TIMs per ARC, all
entries sharing one bounded pool so the heap can't overflow), so a 958KB
character stays a few hundred KB resident. Legacy whole-ARC `ZAR4` blobs
(deflate around the entire archive) still inflate in `IO_Read`. Async ARC
loads must be completed with `IO_FinishAsyncReadFile`.

## VAG files

`psxavenc` emits the standard raw `.VAG` format by default. When a compressed VAG would be smaller, it writes a `VAGl` wrapper: the legacy 48-byte VAG header is kept, the payload is split into fixed-size LZ4 blocks, and each block is length-prefixed so the runtime can decode a bounded chunk into SPU RAM without allocating the whole sample in heap. The runtime accepts only the compressed form when the wrapper is valid and the decompressed size is a match; otherwise it rejects the file without silently falling back.

## What files go into the final binary

You can control which files go into the final binary in [funkin.xml](/funkin.xml). The format is pretty obvious, so I won't go into much more detail here.
