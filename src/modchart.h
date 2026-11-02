/*
  funkinmodchartpak playback for PSXFunkin Omniplasm Engine
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

/*
 * Modchart playback: baked modchart.lua strum motion.
 *
 * tools/funkinmodchartpak bakes a modchart.lua into a .mch file holding
 * per-lane strum offsets (x, y, angle, scale, alpha, scroll-speed) sampled
 * over the song in chart-pos units (1/12 steps, so no BPM math is needed
 * on the PSX). This module loads that file alongside the .cht, lerps
 * between keyframes every tick, and exposes the current offsets.
 *
 * Moving the strum offsets moves the scrolling arrows too, because arrows
 * are drawn relative to their strum (Stage_NoteVisualX/Y).
 *
 * When no .mch exists for the song every getter returns the identity
 * (0 offset, 1.0 scale/speed, 255 alpha) so behaviour is bit-identical
 * to a build without modcharts.
 *
 * MCH5 format adds support for FunkinModchart parity:
 * - Separate scaleX/scaleY (non-uniform scaling)
 * - skewX/skewY (perspective skew)
 * - angleX/angleY flags for 3D rotation (faked via skew on PSX)
 */

#ifndef PSXF_GUARD_MODCHART_H
#define PSXF_GUARD_MODCHART_H

#include "psx.h"
#include "fixed.h"

#define MODCHART_MAX_LANES 18
#define MODCHART_MAGIC_V1 0x3148434Du /* 'MCH1' */
#define MODCHART_MAGIC_V2 0x3248434Du /* 'MCH2' */
#define MODCHART_MAGIC_V3 0x3348434Du /* 'MCH3' (lossless packed) */
#define MODCHART_MAGIC_V4 0x3448434Du /* 'MCH4' (deflate-compressed MCH3 payload) */
#define MODCHART_MAGIC_V5 0x3548434Du /* 'MCH5' (extended FunkinModchart parity) */
#define MODCHART_MAGIC_V6 0x3648434Du /* 'MCH6' (unified: all features, deflate/lz4, single container) */
#define MODCHART_MAGIC_V7 0x3748434Du /* 'MCH7' (independently compressed frame chunks) */
#define MODCHART_MAGIC MODCHART_MAGIC_V1 /* default for backward compatibility */

//Historical frame-count limits for legacy containers; MCH7 uses a 32-bit
//frame count and is limited by its file size and available memory.
#define MODCHART_MAX_FRAMES 65536u
#define MODCHART_MAX_FRAMES_V4 65536u
#define MODCHART_MAX_FRAMES_V5 65536u /* Extended format uses more memory per frame */
#define MODCHART_MAX_FRAMES_V6 65536u /* MCH6 unified frame cap */
//MCH6 flags: bit 0 = 64-bit positions, bit 1 = compressed payload,
//bit 2 = LZ4 compression (requires bit 1), bit 3 = extended lanes (18-byte)
#define MCH6_64BIT    0x0001u
#define MCH6_COMPRESSED 0x0002u
#define MCH6_LZ4      0x0004u
#define MCH6_EXTENDED 0x0008u
#define MCH7_64BIT    0x0001u
#define MCH7_EXTENDED 0x0002u
#define MCH7_LZ4      0x0004u

//Load/unload a modchart for the given song. The canonical asset is
//\MODCHART\<week>.<week_song><diff>.MCH;1 (e.g. \MODCHART\1.1N.MCH).
//Safe to call when no file exists.
//
//Loading is dynamic per song: the file is pulled once at stage load into a
//persistent frame pool shared by all songs (the pool only ever grows, so
//retries never churn the heap). Unload just marks the pool inactive.
void Modchart_Load(const char *song_name, u8 week, u8 week_song, char diff);
void Modchart_Unload(void);
//Reset all outputs to identity (strums at base position, 1.0 scale/speed,
//opaque). Used at load and while the song has not started yet (step 0):
//during the countdown note_scroll is negative and must not drive playback.
void Modchart_Reset(void);
boolean Modchart_IsActive(void);

//Advance playback to the given song position (same units as Note.pos).
void Modchart_Tick(u64 song_pos);

//Per-lane getters, lane = 0..(keys*2-1) (player lanes first, then opponent).
//X/Y are int pixel offsets, angle is fixed_t degrees.
int Modchart_GetX(u8 lane);
int Modchart_GetY(u8 lane);
fixed_t Modchart_GetAngle(u8 lane);
fixed_t Modchart_GetScale(u8 lane);
fixed_t Modchart_GetScaleX(u8 lane); // MCH5: non-uniform X scale
fixed_t Modchart_GetScaleY(u8 lane); // MCH5: non-uniform Y scale
fixed_t Modchart_GetSkewX(u8 lane); // MCH5: X skew (decidegrees x10)
fixed_t Modchart_GetSkewY(u8 lane); // MCH5: Y skew (decidegrees x10)
u8 Modchart_GetAlpha(u8 lane);
//True when the lane uses a path/depth mod such as ParabolaX.
boolean Modchart_GetPerspective(u8 lane);
boolean Modchart_GetFade(u8 lane);
//True when the fade runs hidden-style (visible far, gone near) instead
//of sudden-style (gone far, visible near). Pad byte bit 2.
boolean Modchart_GetHidden(u8 lane);
//Per-side scroll-speed multiplier (side 0 = player, 1 = opponent).
fixed_t Modchart_GetSpeed(u8 side);

//Tell the player how many lanes the current song uses (stage calls this
//after the chart header is parsed; defaults to 8).
void Modchart_SetStageLanes(u16 lanes);

//Check if MCH5 extended format is loaded (has skew/non-uniform scale).
boolean Modchart_HasExtendedFormat(void);

/* The PC baker resolves modifier names into MCH lane transforms.  Expose
 * the same accepted vocabulary in the runtime as a capability query for
 * chart/tooling code; this does not imply a Lua interpreter on PS1. */
boolean Modchart_IsKnownModifier(const char *name);

#endif
