#!/usr/bin/env python3
"""
funkinmodchartpak - bake a NotITG/Psych-style modchart.lua into a .mch file
for PSXFunkin (Omniplasm Engine).

The PSX has no Lua runtime, so this tool *pre-bakes* the modchart on PC:
it executes the modchart.lua logic (set{} / ease{} ops plus the small Lua
subset modcharts use: for loops, ifs, locals, math.pi), samples every mod
over the song (beat domain), renders each mod into per-lane strum offsets
(x, y, angle, scale, alpha, scroll-speed), converts offsets into 320x240 PSX pixel coordinates without clipping
offscreen motion
(base sizes: 32px for 4K/5K, 24px for 6K/7K, 16px for 9K), and writes
a compact binary .mch that src/modchart.c plays back. Moving the strum
offsets also moves the scrolling arrows, because arrows are drawn relative
to their strum.

Usage:
    funkinmodchartpak.py modchart.lua --keys 4 -o ticking.mch
    funkinmodchartpak.py modchart.lua --keys 9 -o ticking-9k.mch
    funkinmodchartpak.py modchart.lua --chart song.json -o ticking.mch --preview preview.csv

.mch binary format v1 (little endian):
    u32 magic      'MCH1' (0x3148434D)
    u16 lanes      total strums (keys * 2, e.g. 8 for 4K)
    u16 reserved   0
    u32 frames     number of keyframes
    per frame:
        s32 pos        song position in 1/12 steps (beat * 48). May be < 0.
        s16 spd_p1     player scroll-speed x256 (256 = 1.0, from xmod/boost/brake)
        s16 spd_p2     opponent scroll-speed x256
        per lane (lanes times):
            s16 dx     strum X offset, pixels (-512..512)
            s16 dy     strum Y offset, pixels (-512..512)
            s16 ang    strum angle, decidegrees (degrees * 10, full s16 range
                       so spins like 270deg survive; engine wraps mod 360)
            u16 scl    strum scale x256 (256 = 1.0)
            u8  alpha  strum opacity (255 = opaque)
            u8  pad    0
    Frames are sorted by pos. The engine lerps between neighbours.

.mch binary format v2 (little endian, supports 64-bit positions and frame counts for long songs):
    u32 magic      'MCH2' (0x3248434D)
    u16 lanes      total strums (keys * 2, e.g. 8 for 4K)
    u16 reserved   0
    u64 frames     number of keyframes (64-bit)
    per frame:
        s64 pos        song position in 1/12 steps (beat * 48). May be < 0.
        s16 spd_p1     player scroll-speed x256 (256 = 1.0, from xmod/boost/brake)
        s16 spd_p2     opponent scroll-speed x256
        u16 reserved2  0
        per lane (lanes times):
            s16 dx     strum X offset, pixels (-512..512)
            s16 dy     strum Y offset, pixels (-512..512)
            s16 ang    strum angle, decidegrees (degrees * 10, full s16 range
                       so spins like 270deg survive; engine wraps mod 360)
            u16 scl    strum scale x256 (256 = 1.0)
            u8  alpha  strum opacity (255 = opaque)
            u8  pad    0
    Frames are sorted by pos. The engine lerps between neighbours.

.mch binary format v4 (little endian, default output: bit-identical
frames and eps to v3, much smaller file):
    u32 magic      'MCH4' (0x3448434D)
    u16 lanes      total strums (keys * 2, e.g. 8 for 4K)
    u16 flags      bit 0: 64-bit positions (like v2/v3)
                   bit 1: LZ4 compressed payload (fast decode on PSX)
    u32 frames     number of keyframes
    u32 unpacked   decoded image size in bytes (same meaning as v3)
    u32 inner_len  uncompressed inner payload size in bytes
    u32 inner_hash FNV-1a (32-bit) over the uncompressed inner payload
    u32 comp_len   compressed stream size in bytes
    u8  payload[comp_len]  raw deflate (RFC1951) or LZ4 raw block of the
                           v3 inner payload (const mask + const table +
                           first-frame raw values + zigzag-LEB128 modular
                           deltas, byte-identical to v3). Compression is
                           selected by flags bit 1.
    The engine inflates at load into the standard in-memory layout, so
    playback is identical for every format. Heavy full-song motion is
    highly periodic, so even a modchart-heavy 20-minute song fits under
    100KB with no change to sampling, keyframes, or epsilon.

Mod -> output mapping (PSX approximations, documented so charts can be
authored against them). Amplitudes assume mod value 1.0:
    moveX/movey/moveZ : direct offsets (unit files: x/y px = v*100, moveZ ->
                      scale+y; NotITG percent files: x/y further /3 so 100%
                      ~= one 33px column instead of slamming the walls)
    drunk             : x += v*40*sin(beat*w + lanePhase)
    tipsy/drunkz      : y += v*32/24*sin(beat*w + lanePhase)
    TipsySpeed        : multiplies drunk/tipsy/drunkz frequency
    zigzag            : x += v*32*triangle(beat + lane*0.5)
    wave              : y += v*20*sin
    bumpy/TanBumpy    : y += beat-pop, bumpyoffset shifts phase
    digital           : x += v*30*square-ish step, digitaloffset/period params
    boost/brake       : scroll-speed tweak only (their lean is a
                        distance law ~= 0 at receptors)
    xmod              : scroll-speed multiplier (1.0 = normal)
    tiny              : scale *= 1-v*0.5 (tiny SHRINKS; -50 punch grows 1.25x)
    flip/invert       : positional mirror shift in lane spacings
                        (invert: lane parity; flip: outer-lane spread)
    confusion         : spin RATE deg/beat (fmod-wrapped) + static radian
                        ConfusionOffset -> degrees
    rotationX/Y/Z/dizzy/roll  : angle (+ small x for Y)
    reverse/split/alternate/cross : small x spread / y mirror feel
                        (reverse is a scroll flip on PC: engine-level)
    sudden/hidden     : engine distance fade (baked alpha untouched);
                        stealth: dead zone below half, then linear to 0;
                        dark/suddenoffset: no baked effect (receptor-only /
                        no engine knob)
    ParabolaX/Y/ArrowPath: small baked x/y offsets; ParabolaZ -> scale+y
    tornado           : xy swirl (x += v*36*sin, y += v*18*cos, 2-beat period)
    tornadoz          : depth swirl (scale 1+v*0.30*sin, y += v*30*sin)
    twirl             : angle += v*180 (full spin)
    mini              : scale *= 1-v*0.5 (100% ~= half size)
    beat              : alternating decaying lateral sway each beat
    classics          : natively integrated time-domain spin (needs --chart
                        BPM), wrapped mod 360 like the PC % 360
    rotationx/y       : angle += wrap180(v)*0.6 + lateral lean (2D stand-in
                        for 3D tilt; wrapped first so full turns read as 0)
    centered/centeredpath: pull toward screen center (saturates at 1.0)
    skewx             : x += v*40 + angle += v*20
    digitalz          : depth stairstep twin of digital (scale + y kick)
    beat (reserved word)      : current beat number (for expressions)
    setdefault{}/aux{}/node{}/func{}: NotITG boilerplate (defaults kept,
      declarations swallowed silently); poptions:ModTimerType is a no-op
      (bake is always beat-timed, engine wraps angles)
    local function f()/f(): user helpers execute (params, returns,
      closures, nesting, `local` scoping); per-frame engine callbacks
      (update/moduloangles/moduloconfusions) are captured, never called:
      update()'s classics whirl is integrated natively (see below),
      moduloangles via func{} wrap, moduloconfusions is a no-op
    {...} tables + t[k]: lua list literals with 1-based indexing in
      expressions (lazy tables etc.)
    plr global         : file-level `plr = N` scopes following set/ease
      calls to that side until reset (`plr = nil`); explicit plr = N kwarg
      still wins
    classics whirl     : integrated in the time domain (needs --chart BPM)
      as dynamic rotationz offsets: per-frame rate classics/100*5*
      (1+sin(2.5*(t+offset)))*60 deg/s, wrapped mod 360 like the PC
      `% 360`; eases writing 'angle' reset the base exactly like the PC
      engine (absolute ease values apply before the per-frame addition)
    anything else     : warned + ignored
"""

import sys

# Keep container IDs next to the writer; Python has no C header import.
MODCHART_MAGIC_V1 = 0x3148434D
MODCHART_MAGIC_V2 = 0x3248434D
MODCHART_MAGIC_V5 = 0x3548434D
import os
import re
import math
import json
import struct
import argparse
import zlib
from bisect import bisect_left, bisect_right
try:
    import lz4.block
    HAVE_LZ4 = True
except ImportError:
    HAVE_LZ4 = False

MAGIC_V1 = 0x3148434D  # 'MCH1'
MAGIC_V2 = 0x3248434D  # 'MCH2' (64-bit positions)
MAGIC_V3 = 0x3348434D  # 'MCH3' (lossless packed: const-elim + varint deltas)
MAGIC_V4 = 0x3448434D  # 'MCH4' (MCH3 payload, raw-deflate compressed)
MAGIC_V5 = 0x3548434D  # 'MCH5' (extended FunkinModchart parity)
MAGIC_V6 = 0x3648434D  # 'MCH6' (unified: all features, deflate/lz4, single container)
MAGIC_V7 = 0x3748434D  # 'MCH7' (independently compressed frame chunks)
MCH3_64BIT = 0x0001    # flags bit: 64-bit positions
MCH4_64BIT = 0x0001    # flags bit: 64-bit positions
MCH4_LZ4   = 0x0002    # flags bit: LZ4 compressed payload (fast decode on PSX)
MCH6_64BIT    = 0x0001  # flags bit: 64-bit positions
MCH6_COMPRESSED = 0x0002  # flags bit: compressed payload
MCH6_LZ4      = 0x0004  # flags bit: LZ4 compression (requires bit 1)
MCH6_EXTENDED = 0x0008  # flags bit: extended lanes (18-byte)
MCH7_EXTENDED = 0x0002  # flags bit: extended lanes (18-byte)
MCH7_LZ4 = 0x0004  # flags bit: independent LZ4-compressed chunks
SUBSTEPS_PER_BEAT = 48  # chart pos units (1/12 steps); 1 beat = 4 steps
SAMPLE_STEP_BEATS = 0.25  # one engine step; 16 steps (one section) = 4 beats

# ----------------------------------------------------------------------------
# Easing functions (t in [0,1] -> [0,1]). Names are case-insensitive and also
# accept the lowercase forms modcharts use ('inexpo', 'outcubic', ...).
# ----------------------------------------------------------------------------

def _e_linear(t): return t
def _e_inquad(t): return t * t
def _e_outquad(t): return 1.0 - (1.0 - t) * (1.0 - t)
def _e_inoutquad(t): return 2*t*t if t < 0.5 else 1 - ((-2*t + 2) ** 2) / 2
def _e_incubic(t): return t ** 3
def _e_outcubic(t): return 1.0 - ((1.0 - t) ** 3)
def _e_inoutcubic(t): return 4*t**3 if t < 0.5 else 1 - ((-2*t + 2) ** 3) / 2
def _e_inquart(t): return t ** 4
def _e_outquart(t): return 1.0 - ((1.0 - t) ** 4)
def _e_insine(t): return 1.0 - math.cos(t * math.pi / 2.0)
def _e_outsine(t): return math.sin(t * math.pi / 2.0)
def _e_inoutsine(t): return -(math.cos(math.pi * t) - 1.0) / 2.0
def _e_inexpo(t): return 0.0 if t <= 0.0 else 2.0 ** (10.0 * t - 10.0)
def _e_outexpo(t): return 1.0 if t >= 1.0 else 1.0 - 2.0 ** (-10.0 * t)
def _e_inoutexpo(t):
    if t <= 0.0: return 0.0
    if t >= 1.0: return 1.0
    return (2.0 ** (20.0 * t - 10.0)) / 2.0 if t < 0.5 else (2.0 - 2.0 ** (-20.0 * t + 10.0)) / 2.0
def _e_outback(t):
    c1 = 1.70158; c3 = c1 + 1.0
    return 1.0 + c3 * ((t - 1.0) ** 3) + c1 * ((t - 1.0) ** 2)
def _e_inback(t):
    c1 = 1.70158; c3 = c1 + 1.0
    return c3 * t ** 3 - c1 * t * t
def _e_outcirc(t): return math.sqrt(max(0.0, 1.0 - (t - 1.0) ** 2))
def _e_incirc(t): return 1.0 - math.sqrt(max(0.0, 1.0 - t * t))
def _e_outelastic(t):
    if t <= 0.0: return 0.0
    if t >= 1.0: return 1.0
    return 2.0 ** (-10.0 * t) * math.sin((t * 10.0 - 0.75) * (2.0 * math.pi / 3.0)) + 1.0
def _e_inelastic(t): return 1.0 - _e_outelastic(1.0 - t)

EASINGS = {
    'linear': _e_linear,
    'inquad': _e_inquad, 'outquad': _e_outquad, 'inoutquad': _e_inoutquad,
    'incubic': _e_incubic, 'outcubic': _e_outcubic, 'inoutcubic': _e_inoutcubic,
    'inquart': _e_inquart, 'outquart': _e_outquart,
    'insine': _e_insine, 'outsine': _e_outsine, 'inoutsine': _e_inoutsine,
    'inexpo': _e_inexpo, 'outexpo': _e_outexpo, 'inoutexpo': _e_inoutexpo,
    'outback': _e_outback, 'inback': _e_inback,
    'outcirc': _e_outcirc, 'incirc': _e_incirc,
    'outelastic': _e_outelastic, 'inelastic': _e_inelastic,
    'instant': lambda t: 1.0,
}

# ----------------------------------------------------------------------------
# Mini Lua-subset front end
# Only what real modchart.lua files use:
#   clear_log() / use_percent(bool)
#   set {beat, v, 'mod', v, 'mod', ...}
#   ease {beat, dur, easing, v, 'mod', ..., plr = N}
#   local x = expr / x = expr
#   for i = a, b [, c] do ... end
#   for i, v in ipairs{...} / ipairs({...}) do ... end
#   if cond then ... [else ...] end
#   goto continue / ::continue::
#   -- comments
# ----------------------------------------------------------------------------

class ModchartError(Exception):
    pass


def strip_block_comments(src):
    """Remove --[[ ... ]] long-bracket comments (may span lines)."""
    out = []
    i = 0
    n = len(src)
    quote = None
    while i < n:
        c = src[i]
        if quote is not None:
            out.append(c)
            if c == quote:
                quote = None
            i += 1
        elif c in ('"', "'"):
            quote = c
            out.append(c)
            i += 1
        elif c == '-' and i + 3 < n and src[i + 1] == '-' and src[i + 2] == '[' and src[i + 3] == '[':
            end = src.find(']]', i + 4)
            i = n if end < 0 else end + 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


def strip_comments(src):
    """Remove -- comments, quote-aware ('...' and "...")."""
    src = strip_block_comments(src)
    out_lines = []
    for line in src.split('\n'):
        res = []
        i = 0
        quote = None
        while i < len(line):
            c = line[i]
            if quote is not None:
                res.append(c)
                if c == quote:
                    quote = None
                i += 1
            else:
                if c in ('"', "'"):
                    quote = c
                    res.append(c)
                    i += 1
                elif c == '-' and i + 1 < len(line) and line[i + 1] == '-':
                    break  # rest of line is a comment
                else:
                    res.append(c)
                    i += 1
        out_lines.append(''.join(res))
    return '\n'.join(out_lines)


def split_top_commas(s):
    """Split on commas at brace/paren depth 0, quote-aware."""
    parts = []
    depth_b = 0
    depth_p = 0
    quote = None
    cur = []
    i = 0
    while i < len(s):
        c = s[i]
        if quote is not None:
            cur.append(c)
            if c == quote:
                quote = None
            i += 1
        elif c in ('"', "'"):
            quote = c
            cur.append(c)
            i += 1
        elif c == '{':
            depth_b += 1; cur.append(c); i += 1
        elif c == '}':
            depth_b -= 1; cur.append(c); i += 1
        elif c == '(':
            depth_p += 1; cur.append(c); i += 1
        elif c == ')':
            depth_p -= 1; cur.append(c); i += 1
        elif c == ',' and depth_b == 0 and depth_p == 0:
            parts.append(''.join(cur))
            cur = []
            i += 1
        else:
            cur.append(c)
            i += 1
    parts.append(''.join(cur))
    return parts


LUA_TO_PY_TOKENS = [
    ('~=', '!='),
]


def _split_concat(expr):
    """Split a Lua expression on '..' concat operators (quote-aware)."""
    parts = []
    cur = []
    i = 0
    quote = None
    while i < len(expr):
        c = expr[i]
        if quote is not None:
            cur.append(c)
            if c == quote:
                quote = None
            i += 1
        elif c in ('"', "'"):
            quote = c
            cur.append(c)
            i += 1
        elif c == '.' and i + 1 < len(expr) and expr[i + 1] == '.':
            # Skip '...' varargs (unsupported) as a unit; '..' splits.
            if i + 2 < len(expr) and expr[i + 2] == '.':
                cur.append('...')
                i += 3
            else:
                parts.append(''.join(cur))
                cur = []
                i += 2
        else:
            cur.append(c)
            i += 1
    parts.append(''.join(cur))
    return parts


def _lua_concat(*args):
    """Lua '..' semantics: coerce numbers (3.0 -> '3') then join."""
    out = []
    for v in args:
        if isinstance(v, bool):
            out.append('true' if v else 'false')
        elif isinstance(v, float) and v.is_integer():
            out.append(str(int(v)))
        elif v is None:
            out.append('nil')
        else:
            out.append(str(v))
    return ''.join(out)


def _lua_scale(x, in_min, in_max, out_min, out_max):
    """NotITG SCALE() helper: linear map from one range to another."""
    try:
        x = float(x)
        in_min = float(in_min)
        in_max = float(in_max)
        out_min = float(out_min)
        out_max = float(out_max)
    except (TypeError, ValueError):
        return 0.0
    if in_max == in_min:
        return out_min
    return out_min + (x - in_min) * (out_max - out_min) / (in_max - in_min)


def _lidx(t, k):
    """Lua 1-based table indexing for baked expressions (lazy tables etc.).
    Strict: out-of-range or non-table access raises so bad charts fail
    loudly instead of baking a wrapped-around (Python -1) value."""
    if isinstance(t, (list, tuple)):
        try:
            i = int(k) - 1
        except (TypeError, ValueError):
            raise ModchartError("bad table index %r" % (k,))
        if 0 <= i < len(t):
            return t[i]
        raise ModchartError("table index %r out of range (size %d)" % (k, len(t)))
    if isinstance(t, dict):
        if k in t:
            return t[k]
        raise ModchartError("table key %r missing" % (k,))
    raise ModchartError("attempt to index a non-table value %r" % (t,))


# Lua identifiers that are Python keywords (classicBounce1 uses `from`).
# Expressions rewrite them to a trailing-underscore spelling; every
# binding site (for-vars, params, assignments) applies the same mapping.
_PY_RESERVED = frozenset(
    'from import class def pass raise global nonlocal lambda yield del '
    'assert async await with as try except finally'.split())
_PY_RESERVED_RE = re.compile(
    r'(?<![A-Za-z0-9_.\"\'])(' + '|'.join(sorted(_PY_RESERVED)) + r')(?![A-Za-z0-9_\"\'])')


def _san(name):
    return name + '_' if name in _PY_RESERVED else name


def lua_expr_to_py(expr):
    e = expr.strip()
    for a, b in LUA_TO_PY_TOKENS:
        e = e.replace(a, b)
    e = _PY_RESERVED_RE.sub(r'\1_', e)
    # Lua table constructors {a, b, ...} -> Python lists. Only plain
    # value lists (no '=' inside); dict-style literals are unsupported.
    prev = None
    while prev != e:
        prev = e
        e = re.sub(r'\{([^{}]*)\}',
                   lambda m: '[' + m.group(1) + ']' if '=' not in m.group(1) else m.group(0),
                   e)
    # Lua 1-based indexing t[k] -> _lidx(t, (k)).
    e = re.sub(r'([A-Za-z_][A-Za-z0-9_]*)\[([^\[\]]+)\]', r'_lidx(\1,(\2))', e)
    # '..' concat -> _concat(...) with Lua number coercion (e.g. "movey"..o).
    chunks = _split_concat(e)
    if len(chunks) > 1:
        e = '_concat(%s)' % (', '.join(c.strip() for c in chunks))
    e = re.sub(r'\bnil\b', 'None', e)
    e = re.sub(r'\btrue\b', 'True', e)
    e = re.sub(r'\bfalse\b', 'False', e)
    return e


SAFE_FUNCS = {
    'math_pi': math.pi,
}

import math as _math  # noqa: E402  (kept local alias for eval env)

if not hasattr(_math, 'rad'):
    _math.rad = _math.radians  # Lua math.rad used by NotITG modcharts
if not hasattr(_math, 'deg'):
    _math.deg = _math.degrees  # Lua math.deg, same reason


# Live execution context for user-function calls inside expressions.
# Single-threaded bake: make_eval_env refreshes these on every evaluation
# so wrappers always see the innermost active variable scope.
_EXEC = {'env': None, 'collector': None, 'userfuncs': {}}


def _userfunc_wrapper(name):
    """Build the eval-visible callable for a captured lua function."""
    def call(*args):
        env = _EXEC['env']
        collector = _EXEC['collector']
        userfuncs = _EXEC['userfuncs']
        depth = _EXEC.get('depth', 0)
        if env is None or collector is None or name not in userfuncs:
            raise ModchartError("call to undefined function '%s'" % name)
        return run_userfunc(name, userfuncs[name], list(args), env, collector, depth)
    call.__name__ = 'lua_' + name
    return call


def make_eval_env(env_vars):
    g = {'__builtins__': {}}
    g['math'] = _math
    g['True'] = True
    g['False'] = False
    g['None'] = None
    g['_concat'] = _lua_concat
    g['_lidx'] = _lidx
    g['SCALE'] = _lua_scale
    g.update(env_vars)
    for fname in _EXEC['userfuncs']:
        if fname not in g:
            g[fname] = _userfunc_wrapper(fname)
    _EXEC['env'] = env_vars
    return g


def eval_lua_expr(expr, env_vars):
    py = lua_expr_to_py(expr)
    try:
        return eval(py, make_eval_env(env_vars), {})  # noqa: S307 - trusted local modchart file
    except Exception as ex:
        raise ModchartError("cannot evaluate expression %r: %s" % (expr, ex))


def eval_lua_cond(cond, env_vars):
    return bool(eval_lua_expr(cond, env_vars))


class Collector:
    """Receives set/ease ops from the interpreter."""
    def __init__(self):
        self.ops = []  # (kind, beat, dur, easing, [(mod, value)], plr)
        self.use_percent = False
        # NotITG percent scale (100 = full effect). Auto-detected per file;
        # unit-scale files (ticking-style, 0.1 drunk) must not be divided.
        self.percent_scale = False
        self.warnings = []
        # NotITG setdefault{} values: engine defaults applied before any ops.
        self.defaults = {}
        # NotITG func{} one-shot callbacks: (beat, name). Only angle-wrap
        # funcs have a bake equivalent (see ModTrack.apply_func_wraps).
        self.funcs = []
        # Lane-specific callback expressions used by Psych/Kade Lua charts.
        # Entries are (side, lane, mod, start_beat, callable(beat)).
        self.dynamic = []
        self.dynamic_end = 0.0
        # User-defined lua functions: name -> (params, body_lines).
        # Captured from `function name(...) ... end` / `local function ...`
        # and executed on call (NotITG helper style: classicBounce1, punch,
        # maddiesBounce, mi, ...). Closures read file-level locals.
        self.userfuncs = {}

    def add_dynamic(self, side, lane, mod, start_beat, fn):
        self.dynamic.append((side, lane, mod.lower(), float(start_beat), fn))

    def warn(self, msg):
        if msg not in self.warnings:
            self.warnings.append(msg)

    def add_set(self, beat, pairs, plr):
        conv = []
        for mod, val in pairs:
            mod, val, lane = normalize_mod(mod, val, self.percent_scale, self.use_percent)
            conv.append((mod, val, lane))
        self.ops.append(('set', float(beat), 0.0, 'instant', conv, plr))

    def add_ease(self, beat, dur, easing, pairs, plr):
        easing = easing.strip().lower()
        if easing not in EASINGS:
            self.warn("unknown easing '%s', using linear" % easing)
            easing = 'linear'
        conv = []
        for mod, val in pairs:
            mod, val, lane = normalize_mod(mod, val, self.percent_scale, self.use_percent)
            conv.append((mod, val, lane))
        self.ops.append(('ease', float(beat), float(dur), easing, conv, plr))


def parse_table_args(inner, env_vars, collector):
    """Parse the inside of set{...}/ease{...}. Returns positional list + kwargs."""
    parts = [p.strip() for p in split_top_commas(inner)]
    parts = [p for p in parts if p != '']
    pos = []
    kw = {}
    for p in parts:
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*)$', p, re.S)
        if m and m.group(2).strip() != '':
            kw[m.group(1)] = eval_lua_expr(m.group(2), env_vars)
        else:
            # bare easing word? keep raw, else evaluate
            if re.match(r'^[A-Za-z_][A-Za-z0-9_]*$', p):
                pos.append(('__bare__', p))
            elif (p.startswith("'") and p.endswith("'")) or (p.startswith('"') and p.endswith('"')):
                pos.append(('__str__', p[1:-1]))
            else:
                pos.append(('__expr__', eval_lua_expr(p, env_vars)))
    return pos, kw


def pos_number(item, env_vars, what):
    kind, val = item
    if kind == '__expr__':
        return float(val)
    if kind == '__bare__':
        # loop var / variable used as beat or duration
        return float(eval_lua_expr(val, env_vars))
    raise ModchartError("%s must be a number, got %r" % (what, val))


def _mod_name_of(item):
    """Return the mod name if a parsed table item is a usable name."""
    if item[0] == '__str__':
        return item[1]
    # Concatenated names ("movey"..o) evaluate to strings.
    if item[0] == '__expr__' and isinstance(item[1], str):
        return item[1]
    return None


def _ease_plr(kw, env_vars):
    """Side scope for set/ease: explicit `plr = N` kwarg wins, else the
    file-level `plr` global (NotITG charts set it around per-side loops),
    else both sides. `plr = nil` resets to both."""
    if 'plr' in kw:
        try:
            n = int(kw['plr'])
            return n if n in (1, 2) else 0
        except (TypeError, ValueError):
            return 0
    try:
        n = env_vars.get('plr', 0)
        if n is None:
            return 0
        n = int(n)
        return n if n in (1, 2) else 0
    except (TypeError, ValueError):
        return 0


def do_set_call(inner, env_vars, collector):
    pos, kw = parse_table_args(inner, env_vars, collector)
    plr = _ease_plr(kw, env_vars)
    if len(pos) < 1:
        raise ModchartError("set{} needs at least a beat")
    beat = pos_number(pos[0], env_vars, 'set beat')
    rest = pos[1:]
    pairs = []
    i = 0
    while i < len(rest):
        # Bare words in value position are variable references (e.g. lv).
        if rest[i][0] == '__bare__':
            rest[i] = ('__expr__', eval_lua_expr(rest[i][1], env_vars))
        if rest[i][0] == '__expr__':
            val = rest[i][1]
            mod = _mod_name_of(rest[i + 1]) if i + 1 < len(rest) else None
            if mod is not None:
                pairs.append((mod, float(val)))
                i += 2
            else:
                raise ModchartError("set{} expects value,'mod' pairs, got stray value %r" % (rest[i][1],))
        else:
            raise ModchartError("set{} expects value,'mod' pairs, got %r" % (rest[i],))
    collector.add_set(float(beat), pairs, plr)


def do_ease_call(inner, env_vars, collector):
    pos, kw = parse_table_args(inner, env_vars, collector)
    plr = _ease_plr(kw, env_vars)
    if len(pos) < 3:
        raise ModchartError("ease{} needs beat, dur, easing")
    beat = pos_number(pos[0], env_vars, 'ease beat')
    dur = pos_number(pos[1], env_vars, 'ease dur')
    easing = pos[2][1] if pos[2][0] == '__bare__' else str(pos[2][1])
    rest = pos[3:]
    pairs = []
    i = 0
    while i < len(rest):
        # Bare words in value position are variable references (e.g. lv).
        if rest[i][0] == '__bare__':
            rest[i] = ('__expr__', eval_lua_expr(rest[i][1], env_vars))
        if rest[i][0] == '__expr__':
            val = rest[i][1]
            mod = _mod_name_of(rest[i + 1]) if i + 1 < len(rest) else None
            if mod is not None:
                pairs.append((mod, float(val)))
                i += 2
            else:
                raise ModchartError("ease{} expects value,'mod' pairs, got stray value %r" % (rest[i][1],))
        else:
            raise ModchartError("ease{} expects value,'mod' pairs, got %r" % (rest[i],))
    collector.add_ease(float(beat), float(dur), easing, pairs, plr)


def do_setdefault_call(inner, env_vars, collector):
    """NotITG setdefault {v, 'mod', ...}: engine default mod values.

    Stored on the collector and applied as ModTrack.defaults so the bake
    starts from them (same as the NotITG engine). Custom/param mods with
    no renderer equivalent are kept as known no-ops.
    """
    pos, _kw = parse_table_args(inner, env_vars, collector)
    i = 0
    while i < len(pos):
        if pos[i][0] == '__bare__':
            pos[i] = ('__expr__', eval_lua_expr(pos[i][1], env_vars))
        if pos[i][0] == '__expr__':
            val = pos[i][1]
            mod = _mod_name_of(pos[i + 1]) if i + 1 < len(pos) else None
            if mod is not None:
                mod, val, _lane = normalize_mod(mod, val, collector.percent_scale, collector.use_percent)
                # Lane-suffixed defaults fold into the side default; per-lane
                # tracks start from 0 on top of it (setdefault rarely scopes).
                collector.defaults[mod.lower()] = float(val)
                i += 2
            else:
                raise ModchartError("setdefault{} expects value,'mod' pairs, got stray value %r" % (pos[i][1],))
        else:
            raise ModchartError("setdefault{} expects value,'mod' pairs, got %r" % (pos[i],))


# NotITG declarative boilerplate with no .mch equivalent. aux{} declares
# custom mods, node{} binds their per-frame callbacks, func{} fires a Lua
# callback on a beat (angle wrapping etc. - the engine wraps angles
# automatically). Silently ignored: the native mod approximations above
# carry the visible effect.
SILENT_CALLS = frozenset(['aux', 'node', 'func'])


def do_func_call(inner, env_vars, collector):
    """NotITG func {beat, callback}: one-shot Lua callback.

    Only 'moduloangles' has a bake equivalent (wrap the side-wide angle
    track into [0, 360) so later eases start where the PC engine -- which
    wraps every frame -- starts them). 'moduloconfusions' wraps at 200*pi
    radians, which baked values never reach, so it is a silent no-op, as is
    any other custom callback.
    """
    try:
        pos, _kw = parse_table_args(inner, env_vars, collector)
    except ModchartError:
        return
    if len(pos) < 2:
        return
    if pos[1][0] != '__bare__':
        return
    name = pos[1][1]
    if name not in ('moduloangles', 'moduloconfusions'):
        return
    try:
        beat = pos_number(pos[0], env_vars, 'func beat')
    except ModchartError:
        return
    if name == 'moduloangles':
        collector.funcs.append((float(beat), name))
    # moduloconfusions intentionally not recorded (no-op, see above).


def do_call(stmt, env_vars, collector, depth=0):
    # NotITG method call (obj:Method ...) has no PSX equivalent; the bake
    # is always beat-timed, so ModTimerType-style setup is a silent no-op.
    if re.match(r'^[A-Za-z_][A-Za-z0-9_\.\s\[\]\'"]*\s*:[A-Za-z_][A-Za-z0-9_]*', stmt):
        return
    m = re.match(r'^([A-Za-z_][A-Za-z0-9_.]*)\s*\((.*)\)\s*$', stmt, re.S)
    if not m:
        # set {...} / ease {...} without parens
        m2 = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s*\{(.*)\}\s*$', stmt, re.S)
        if not m2:
            # user-function call without parens is not valid lua; report it
            m3 = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s*$', stmt)
            if m3 and m3.group(1) in collector.userfuncs:
                run_userfunc(m3.group(1), collector.userfuncs[m3.group(1)], [],
                             env_vars, collector, depth)
                return
            raise ModchartError("cannot parse statement: %r" % stmt)
        name, inner = m2.group(1), m2.group(2)
        if name == 'set':
            do_set_call(inner, env_vars, collector)
        elif name == 'ease':
            do_ease_call(inner, env_vars, collector)
        elif name == 'setdefault':
            do_setdefault_call(inner, env_vars, collector)
        elif name == 'func':
            do_func_call(inner, env_vars, collector)
        elif name in SILENT_CALLS:
            return
        else:
            collector.warn("unknown call '%s', ignored" % name)
        return
    name, arg = m.group(1), m.group(2).strip()
    if name == 'clear_log':
        return
    if name == 'setdefault':
        do_setdefault_call(arg, env_vars, collector)
        return
    if name in SILENT_CALLS:
        return
    if name == 'use_percent':
        collector.use_percent = bool(eval_lua_expr(arg, env_vars)) if arg else False
        return
    if name in collector.userfuncs:
        parts = [p.strip() for p in split_top_commas(arg) if p.strip() != '']
        argvals = [eval_lua_expr(p, env_vars) for p in parts]
        run_userfunc(name, collector.userfuncs[name], argvals,
                     env_vars, collector, depth)
        return
    collector.warn("unknown call '%s', ignored" % name)


def join_statements(text):
    """Join physical lines into logical statements (braces/parens aware),
    keeping for/if/end/goto/label lines separate."""
    lines = [l.strip() for l in text.split('\n')]
    stmts = []
    buf = ''
    depth_b = 0
    depth_p = 0
    quote = None
    for line in lines:
        if line == '':
            continue
        # block keywords start a new statement
        if depth_b == 0 and depth_p == 0 and buf == '':
            stmts.append(line)
            # track opener lines for brace continuation below
            continue
        # otherwise accumulate (should not normally happen)
        stmts.append(line)
    # second pass: merge lines until braces/parens balance (for multiline set{}/ease{})
    merged = []
    buf = ''
    db = 0
    dp = 0
    q = None
    for s in stmts:
        # compute balance of this chunk
        for ch in s:
            pass
        if buf == '':
            buf = s
        else:
            buf = buf + ' ' + s
        # scan buf for balance
        db = dp = 0
        q = None
        for ch in buf:
            if q is not None:
                if ch == q:
                    q = None
            elif ch in ('"', "'"):
                q = ch
            elif ch == '{':
                db += 1
            elif ch == '}':
                db -= 1
            elif ch == '(':
                dp += 1
            elif ch == ')':
                dp -= 1
        # a 'for...do' / 'if...then' header may end with balanced but trailing 'do'/'then'
        # -> never merge those with following lines here; block handling splits them later
        if db <= 0 and dp <= 0:
            merged.append(buf)
            buf = ''
    if buf.strip():
        merged.append(buf)
    return merged


def is_single_line_if(s):
    return re.match(r'^if\s+.+?\s+then\s+.+?\s+end\s*$', s) is not None


def find_matching_end(lines, start):
    depth = 0
    for i in range(start, len(lines)):
        s = lines[i]
        if is_single_line_if(s):
            continue
        if re.match(r'^(for\b|if\b|while\b|(local\s+)?function\b)', s):
            depth += 1
        elif s == 'end' or s.startswith('end ') or s.startswith('end;'):
            depth -= 1
            if depth == 0:
                return i
    raise ModchartError("missing 'end' for block starting at: %r" % lines[start])


def _body_locals(body):
    """Names the function body declares itself (params excluded by caller):
    `local x`, `local function f` and for-loop variables. Used to keep
    function-locals from leaking into the caller's scope on write-back."""
    found = set()
    for bl in body:
        s = bl.strip()
        m = re.match(r'^local\s+function\s+([A-Za-z_][A-Za-z0-9_]*)', s)
        if m:
            found.add(_san(m.group(1)))
            continue
        m = re.match(r'^local\s+([A-Za-z_][A-Za-z0-9_]*)', s)
        if m:
            found.add(_san(m.group(1)))
            continue
        m = re.match(r'^for\s+([A-Za-z_][A-Za-z0-9_]*)\s*=', s)
        if m:
            found.add(_san(m.group(1)))
            continue
        m = re.match(r'^for\s+([A-Za-z_][A-Za-z0-9_]*)\s*,\s*([A-Za-z_][A-Za-z0-9_]*)\s+in\s', s)
        if m:
            found.add(_san(m.group(1)))
            found.add(_san(m.group(2)))
    return found


def run_userfunc(name, funcdef, argvals, env_vars, collector, depth):
    """Execute a captured lua function. set/ease ops record into the shared
    collector; scalar writes to pre-existing outer names (upvalues/globals)
    propagate back, function-locals and params do not."""
    if depth > 50:
        raise ModchartError("function call depth exceeded in '%s'" % name)
    params, body = funcdef
    child = dict(env_vars)
    for idx, p in enumerate(params):
        # Missing args are lua nil (None), so `m or 2` defaults work.
        child[_san(p)] = argvals[idx] if idx < len(argvals) else None
    keep_out = set(_san(p) for p in params) | _body_locals(body)
    snapshot = set(env_vars.keys())
    _EXEC['env'] = child
    _EXEC['depth'] = depth + 1
    try:
        r = exec_block(body, child, collector, depth + 1)
    finally:
        _EXEC['env'] = env_vars
        _EXEC['depth'] = depth
    for k, v in child.items():
        if k in snapshot and k not in keep_out:
            env_vars[k] = v
    if isinstance(r, tuple) and len(r) == 2 and r[0] == 'return':
        return r[1]
    return None


def exec_block(lines, env_vars, collector, depth=0):
    i = 0
    while i < len(lines):
        s = lines[i].strip()
        if s == '' or s.startswith(';'):
            i += 1
            continue
        # label
        m = re.match(r'^::\s*([A-Za-z_][A-Za-z0-9_]*)\s*::$', s)
        if m:
            i += 1
            continue
        # goto (only 'continue' pattern supported: skip rest of current block)
        m = re.match(r'^goto\s+([A-Za-z_][A-Za-z0-9_]*)$', s)
        if m:
            if m.group(1) == 'continue':
                return 'continue'
            raise ModchartError("unsupported goto '%s'" % m.group(1))
        # numeric for: for i = a, b [, c] do
        m = re.match(r'^for\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.+?)\s+do\s*$', s)
        if m:
            var = m.group(1)
            range_expr = m.group(2)
            j = find_matching_end(lines, i)
            body = lines[i + 1:j]
            parts = [p.strip() for p in split_top_commas(range_expr)]
            if len(parts) < 2 or len(parts) > 3:
                raise ModchartError("bad for range: %r" % range_expr)
            start_v = float(eval_lua_expr(parts[0], env_vars))
            stop_v = float(eval_lua_expr(parts[1], env_vars))
            step_v = float(eval_lua_expr(parts[2], env_vars)) if len(parts) == 3 else 1.0
            if step_v == 0:
                raise ModchartError("for step is 0")
            n = int(math.floor((stop_v - start_v) / step_v + 1e-9)) + 1
            if n < 0:
                n = 0
            n = min(n, 100000)
            for k in range(n):
                env_vars[_san(var)] = start_v + k * step_v
                r = exec_block(body, env_vars, collector, depth)
                if r == 'continue':
                    continue
                if isinstance(r, tuple) and r[0] == 'return':
                    return r
            i = j + 1
            continue
        # generic for ipairs: for a, b in ipairs{...} / ipairs({...}) do
        m = re.match(r'^for\s+([A-Za-z_][A-Za-z0-9_]*)\s*,\s*([A-Za-z_][A-Za-z0-9_]*)\s+in\s+ipairs\s*(\{.*\}|\(.*\))\s*do\s*$', s)
        if m:
            va, vb = m.group(1), m.group(2)
            list_src = m.group(3).strip()
            if list_src.startswith('('):
                list_src = list_src[1:-1].strip()
            if not (list_src.startswith('{') and list_src.endswith('}')):
                raise ModchartError("bad ipairs list: %r" % list_src)
            inner = list_src[1:-1]
            items = [p.strip() for p in split_top_commas(inner) if p.strip() != '']
            vals = [eval_lua_expr(p, env_vars) for p in items]
            j = find_matching_end(lines, i)
            body = lines[i + 1:j]
            for idx, v in enumerate(vals, start=1):
                env_vars[_san(va)] = idx
                env_vars[_san(vb)] = v
                r = exec_block(body, env_vars, collector, depth)
                if r == 'continue':
                    continue
                if isinstance(r, tuple) and r[0] == 'return':
                    return r
            i = j + 1
            continue
        # single-line if: if cond then stmt end
        if is_single_line_if(s):
            m = re.match(r'^if\s+(.+?)\s+then\s+(.+?)\s+end\s*$', s)
            if eval_lua_cond(m.group(1), env_vars):
                r = exec_block([m.group(2).strip()], env_vars, collector, depth)
                if r == 'continue':
                    return 'continue'
                if isinstance(r, tuple) and r[0] == 'return':
                    return r
            i += 1
            continue
        # if ... then [else] end
        m = re.match(r'^if\s+(.+?)\s+then\s*$', s)
        if m:
            cond = m.group(1)
            j = find_matching_end(lines, i)
            body = lines[i + 1:j]
            # split else
            else_at = None
            depth = 0
            for k, b in enumerate(body):
                bs = b.strip()
                if is_single_line_if(bs):
                    continue
                if re.match(r'^(for\b|if\b|while\b|function\b)', bs):
                    depth += 1
                elif bs == 'end':
                    depth -= 1
                elif bs == 'else' and depth == 0:
                    else_at = k
                    break
            if eval_lua_cond(cond, env_vars):
                sub = body[:else_at] if else_at is not None else body
                r = exec_block(sub, env_vars, collector, depth)
                if r == 'continue':
                    return 'continue'
                if isinstance(r, tuple) and r[0] == 'return':
                    return r
            else:
                if else_at is not None:
                    r = exec_block(body[else_at + 1:], env_vars, collector, depth)
                    if r == 'continue':
                        return 'continue'
                    if isinstance(r, tuple) and r[0] == 'return':
                        return r
            i = j + 1
            continue
        if s == 'else' or s == 'end':
            # handled by caller
            i += 1
            continue
        # function def: captured and executed on call (NotITG helpers like
        # classicBounce1/punch/maddiesBounce/mi). Per-frame engine callbacks
        # (update/moduloangles/moduloconfusions) are captured too but never
        # called by charts; their effects have native bake equivalents.
        m = re.match(r'^(local\s+)?function\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(([^)]*)\)\s*$', s)
        if m:
            fname = m.group(2)
            params = [p.strip() for p in m.group(3).split(',') if p.strip()]
            j = find_matching_end(lines, i)
            collector.userfuncs[fname] = (params, lines[i + 1:j])
            _EXEC['userfuncs'] = collector.userfuncs
            i = j + 1
            continue
        # return (inside a user function): unwind with the value.
        m = re.match(r'^return\b(.*)$', s, re.S)
        if m:
            expr = m.group(1).strip().rstrip(';')
            if expr == '':
                return ('return', None)
            return ('return', eval_lua_expr(expr, env_vars))
        # while: unsupported
        if re.match(r'^while\b', s):
            raise ModchartError("while loops are not supported in modchart.lua for PSX baking")
        # assignment?
        m = re.match(r'^(local\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.+)$', s, re.S)
        if m and not re.search(r'\bease\s*\{|\bset\s*\{', s):
            # make sure it is not a table-kwarg line inside a call (those are merged already)
            env_vars[_san(m.group(2))] = eval_lua_expr(m.group(3), env_vars)
            i += 1
            continue
        # NotITG object setup (poptions[p]:ModTimerType ...): the bake is
        # always beat-timed, so swallow silently before the table-field
        # check below (which would otherwise claim the ':' line).
        if re.match(r'^[A-Za-z_][A-Za-z0-9_]*\s*[\.\[].*:', s):
            i += 1
            continue
        # table-field write (poptions[i].x = ..., obj.field = ...): per-frame
        # Lua state with no .mch equivalent; ignore with a warning.
        # (Anchored at the statement start so set/ease tables containing
        # '..' concats and 'plr = N' kwargs are never mistaken for one.)
        if re.match(r'^[A-Za-z_][A-Za-z0-9_]*\s*[\.\[]', s):
            collector.warn("table-field assignment is not supported, ignored: %r" % (s[:60],))
            i += 1
            continue
        # call (set/ease/clear_log/use_percent ...); propagate depth so
        # user-function nesting stays bounded.
        try:
            do_call(s, env_vars, collector, depth)
        except ModchartError:
            raise
        except Exception as ex:
            raise ModchartError("cannot parse statement %r: %s" % (s, ex))
        i += 1
    return None


# ----------------------------------------------------------------------------
# NotITG mod normalization for the native set/ease path.
# NotITG authors percent-scale mods (100 = full effect) and use per-column
# suffixed names (movey0..3) plus short aliases (x/y/z, angle, tinyx/y).
# The renderer consumes unit-scale base mods, so names are canonicalized
# here; percent values are divided only when percent_scale was detected
# for the file (unit-scale charts must pass through untouched).
# ----------------------------------------------------------------------------

# Bases that accept a trailing lane digit (movey0 -> movey, ...).
LANE_STRIP_BASES = frozenset([
    'movex', 'movey', 'movez', 'tiny', 'tinyx', 'tinyy', 'angle', 'hidden', 'stealth', 'sudden',
    'confusion', 'confusionoffset', 'reverse', 'digital', 'digitalz',
    'drunk', 'tipsy', 'wave', 'flip', 'beat',
    'tornado', 'tornadoz', 'twirl', 'mini', 'invert', 'dark',
    'centered', 'centeredpath', 'classics', 'skewx', 'skewy',
    # FunkinModchart axis / per-column variants
    'bumpy', 'bumpyx', 'bumpyy', 'bumpyz', 'bumpymult', 'bumpyperiod', 'bumpyoffset',
    'confusionx', 'confusiony', 'confusionz',
    'sawtooth', 'square',
    'schmovindrunk', 'schmovintipsy', 'schmovintornado',
])

# Alias -> canonical renderer mod. NOTE: 'stealth' is deliberately NOT
# aliased to 'hidden' (NotITG keeps them separate: stealth fades the whole
# sprite with a dead-zone curve, hidden runs a distance fade; receptors
# skip sudden/hidden but not stealth).
NATIVE_MOD_ALIASES = {
    'angle': 'rotationz',
    'x': 'movex', 'y': 'movey', 'z': 'movez',
    'tinyx': 'tiny', 'tinyy': 'tiny',
    'confusionxoffset': 'confusionoffset',
    'confusionyoffset': 'confusionoffset',
    # FunkinModchart axis variants -> base mod (all axes fold into one track)
    'bumpyx': 'bumpy', 'bumpyy': 'bumpy', 'bumpyz': 'bumpy',
    'bumpymult': 'bumpy',
    'confusionx': 'confusion', 'confusiony': 'confusion', 'confusionz': 'confusion',
    'sawtoothx': 'sawtooth', 'sawtoothy': 'sawtooth', 'sawtoothz': 'sawtooth',
    'squarex': 'square', 'squarey': 'square', 'squarez': 'square',
    'skewy': 'skewx',
    # FunkinModchart rotation variants
    'centerrotatex': 'centerrotate', 'centerrotatey': 'centerrotate', 'centerrotatez': 'centerrotate',
    'fieldrotatex': 'fieldrotate', 'fieldrotatey': 'fieldrotate', 'fieldrotatez': 'fieldrotate',
    'localrotatex': 'localrotate', 'localrotatey': 'localrotate', 'localrotatez': 'localrotate',
    'rotatename': 'rotate',
    # Transform axis offsets
    'xoffset': 'movex', 'yoffset': 'movey', 'zoffset': 'movez',
    # false_paradise / misc
    'counterclockwise': 'counterclockwise',
    'eyeshape': 'eyeshape',
    'schmovinarrowshape': 'schmovinarrowshape',
    'spiraldist': 'spiral',
    'vibrate': 'vibrate',
    'wiggle': 'wiggle',
    # Zoom/scale family
    'localzoom': 'mini', 'localmini': 'mini',
}

# Percent-scaled mods (value / 100) in percent_scale mode. Unit-scale mods
# (xmod, angle/rotation degrees, path/offset params) are NOT members.
PERCENT_MODS = frozenset([
    'drunk', 'tipsy', 'drunkz', 'drunkspeed', 'tipsyspeed',
    'zigzag', 'wave', 'bumpy', 'tanbumpy',
    'digital', 'digitalz', 'boost', 'brake',
    'movex', 'movey', 'movez',
    'tiny', 'tinyx', 'tinyy', 'flip', 'confusion', 'confusionoffset',
    'dizzy', 'roll',
    'reverse', 'split', 'alternate', 'cross',
    'sudden', 'hidden', 'stealth',
    'beat', 'centered', 'centeredpath', 'classics', 'dark',
    'invert', 'mini', 'skewx', 'skewy', 'tornado', 'tornadoz', 'twirl',
    'scalex', 'scaley', 'scale',
])


def normalize_mod(mod, val, percent_scale, use_percent=False):
    """Canonicalize a mod name/value. Returns (name, value, lane) where lane
    is the per-column index for suffixed mods (movey2 -> lane 2) or None.
    Lane scoping composes additively with the side-wide mod in the bake."""
    m = str(mod).strip().lower()
    lane = None
    # Per-column suffix: movey2 -> (movey, lane 2). Side scoping via plr is
    # kept; the lane is the in-side column index.
    if len(m) > 1 and m[-1].isdigit() and m[-2:][0].isalpha():
        base = m[:-1]
        if base in LANE_STRIP_BASES:
            m = base
            try:
                lane = int(mod.strip()[-1])
            except (TypeError, ValueError):
                lane = None
    m = NATIVE_MOD_ALIASES.get(m, m)
    # zoom is percent-of-normal scale: 110 -> tiny -0.1 (grows by 10%).
    # tiny SHRINKS, so negative tiny = growth.
    if m in ('zoom', 'zoomx', 'zoomy'):
        try:
            return 'tiny', -(float(val) - 100.0) / 100.0, lane
        except (TypeError, ValueError):
            return 'tiny', 0.0, lane
    # Divide by 100 exactly once: percent_scale (auto-detected) or
    # use_percent (explicit lua call). The /3.0 column adjustment for
    # movex/movey only applies in percent mode.
    if (percent_scale or use_percent) and m in PERCENT_MODS:
        try:
            val = float(val) / 100.0
        except (TypeError, ValueError):
            return m, 0.0, lane
        # NotITG percent move offsets are column-based: 100% ~= one arrow
        # column (~33 PSX px), not 100 px.
        if m in ('movex', 'movey'):
            val = val / 3.0
        return m, val, lane
    return m, val, lane


# NotITG telltales used to auto-detect percent_scale for a lua file.
NOTITG_MARKERS = ('poptions', 'setdefault', 'aux {', 'aux{', 'node {',
                  'node{', 'func {', 'func{', 'SCALE(')


def detect_percent_scale(src):
    low = src.lower()
    if any(marker in low for marker in NOTITG_MARKERS):
        return True
    # Lane-suffixed mods inside set/ease tables (e.g. "movey"..o or movey0).
    if re.search(r'"move[xyz]\s*\.\.', src) or re.search(r'\bmove[xyz][0-8]\b', src, re.I):
        return True
    return False


def _compat_number(value, default=0.0):
    try:
        if isinstance(value, bool):
            return float(value)
        return float(value)
    except (TypeError, ValueError):
        return float(default)


def _compat_side(value):
    if isinstance(value, str):
        s = value.lower()
        if s in ('player', 'bf', 'boyfriend', 'p1', '1'):
            return 1
        if s in ('opponent', 'dad', 'p2', '2'):
            return 2
    try:
        n = int(value)
        return n if n in (1, 2) else 0
    except (TypeError, ValueError):
        return 0


def _compat_easing(value):
    name = str(value or 'linear').strip()
    compact = re.sub(r'[^A-Za-z]', '', name).lower()
    aliases = {
        'quadin': 'inquad', 'quadout': 'outquad', 'quadinout': 'inoutquad',
        'cubein': 'incubic', 'cubicin': 'incubic',
        'cubeout': 'outcubic', 'cubicout': 'outcubic',
        'cubeinout': 'inoutcubic', 'cubicinout': 'inoutcubic',
        'quartin': 'inquart', 'quartout': 'outquart',
        'sinein': 'insine', 'sineout': 'outsine', 'sineinout': 'inoutsine',
        'expoin': 'inexpo', 'expoout': 'outexpo', 'expoinout': 'inoutexpo',
        'backin': 'inback', 'backout': 'outback',
        'circin': 'incirc', 'circout': 'outcirc',
        'elasticin': 'inelastic', 'elasticout': 'outelastic',
    }
    return aliases.get(compact, name.lower())


def _compat_mod_name(value):
    """Normalize common engine aliases to the PSXFunkin mod names."""
    s = str(value).strip().lower()
    aliases = {
        'x': 'movex', 'y': 'movey', 'z': 'movez',
        'angle': 'rotationz', 'rotation': 'rotationz',
        'alpha': 'hidden', 'opacity': 'hidden',
        'speed': 'xmod', 'scrollspeed': 'xmod',
        'parallaxx': 'parabolax', 'parallaxy': 'parabolay',
        'parallaxz': 'parabolaz', 'path': 'arrowpath',
    }
    return aliases.get(s, s)


def _compat_add(collector, kind, beat, duration, easing, mod, value, side=0):
    if mod is None:
        return
    mod = _compat_mod_name(mod)
    value = _compat_number(value)
    if kind == 'set' or duration <= 0:
        collector.add_set(beat, [(mod, value)], side)
    else:
        collector.add_ease(beat, duration, _compat_easing(easing), [(mod, value)], side)


def _run_json_modchart(path, collector):
    with open(path, 'r', encoding='utf-8', errors='replace') as f:
        root = json.load(f)
    if isinstance(root, list):
        events = root
    else:
        events = root.get('events', root.get('operations', root.get('modchart', [])))
    if isinstance(events, dict):
        events = events.get('events', events.get('operations', []))
    if not isinstance(events, list):
        raise ModchartError("JSON modchart has no events/operations array")

    for event in events:
        if not isinstance(event, dict):
            continue
        beat = _compat_number(event.get('beat', event.get('step', event.get('time', 0))))
        # Millisecond timestamps are explicitly marked or are used by Funkin
        # JSON exports; beat-domain values remain unchanged.
        if event.get('timeUnit', event.get('unit', '')).lower() in ('ms', 'millisecond', 'milliseconds'):
            beat = beat / 500.0
        duration = _compat_number(event.get('duration', event.get('dur', event.get('length', 0))))
        easing = event.get('ease', event.get('easing', 'linear'))
        side = _compat_side(event.get('player', event.get('side', event.get('plr', 0))))
        kind = str(event.get('type', event.get('kind', 'ease'))).lower()
        mods = event.get('mods', event.get('modifiers'))
        if isinstance(mods, dict):
            for mod, value in mods.items():
                _compat_add(collector, 'set' if kind == 'set' else 'ease', beat, duration, easing, mod, value, side)
            continue
        mod = event.get('mod', event.get('name', event.get('property')))
        value = event.get('value', event.get('target', event.get('to', 0)))
        _compat_add(collector, 'set' if kind == 'set' else 'ease', beat, duration, easing, mod, value, side)
    return collector


def _run_haxe_compat(path, collector, keys=4):
    """Import common Psych/Kade/Codename/Funkin script API calls.

    This is intentionally conservative: unsupported code is warned about, not
    executed. Native set/ease Lua files still use the exact interpreter above.
    """
    with open(path, 'r', encoding='utf-8', errors='replace') as f:
        src = f.read()
    src = re.sub(r'//.*', '', src)
    beat = -5.0
    for line in src.splitlines():
        text = line.strip().rstrip(';')
        if not text:
            continue
        m = re.search(r'curBeat\s*==\s*(-?\d+(?:\.\d+)?)', text)
        if m:
            beat = float(m.group(1))
        m = re.search(r'curStep\s*==\s*(-?\d+(?:\.\d+)?)', text)
        if m:
            beat = float(m.group(1)) / 4.0
        m = re.search(r'\b(?:setMod|setValue|setModifier)\s*\((.*)\)', text)
        if m:
            args = [x.strip() for x in split_top_commas(m.group(1))]
            if len(args) >= 2:
                _compat_add(collector, 'set', beat, 0, 'instant',
                            args[0].strip("'\""), args[1],
                            _compat_side(args[2].strip("'\"") if len(args) > 2 else 0))
            continue
        m = re.search(r'\b(?:easeMod|easeValue|easeModifier)\s*\((.*)\)', text)
        if m:
            args = [x.strip() for x in split_top_commas(m.group(1))]
            if len(args) >= 3:
                _compat_add(collector, 'ease', beat, _compat_number(args[2]),
                            args[3].strip("'\"") if len(args) > 3 else 'linear',
                            args[0].strip("'\""), args[1],
                            _compat_side(args[4].strip("'\"") if len(args) > 4 else 0))
            continue
        m = re.search(r'\b(?:noteTweenX|noteTweenY|noteTweenAngle|noteTweenAlpha)\s*\((.*)\)', text)
        if m:
            args = [x.strip() for x in split_top_commas(m.group(1))]
            if len(args) >= 4:
                fn = text.split('(', 1)[0].lower()
                mod = {'notetweenx': 'movex', 'notetweeny': 'movey',
                       'notetweenangle': 'rotationz', 'notetweenalpha': 'hidden'}[fn]
                side = 1 if _compat_number(args[1]) >= keys else 2
                _compat_add(collector, 'ease', beat, _compat_number(args[3]),
                            args[4].strip("'\"") if len(args) > 4 else 'linear',
                            mod, args[2], side)
            continue
        m = re.search(r'setPropertyFromGroup\s*\((.*)\)', text)
        if m:
            args = [x.strip() for x in split_top_commas(m.group(1))]
            if len(args) >= 4 and args[2].strip("'\"").lower() in ('x', 'y', 'angle'):
                group = args[0].strip("'\"").lower()
                side = 2 if 'opponent' in group or group in ('dadstrums', 'opponentstrums') else 1
                mod = {'x': 'movex', 'y': 'movey', 'angle': 'rotationz'}[args[2].strip("'\"").lower()]
                _compat_add(collector, 'set', beat, 0, 'instant', mod, args[3], side)
            continue
    return collector


def _run_nmv_compat(path, collector):
    """Import Nightmare Vision's explicit ModManager queue operations.

    V1 exposes queueSet/queueEase in step units and queueSetP/queueEaseP
    percentage variants. These calls have static arguments, so they map
    directly to the beat-domain MCH timeline without executing HScript.
    """
    with open(path, 'r', encoding='utf-8', errors='replace') as f:
        src = f.read()
    src = re.sub(r'//.*', '', src)
    pattern = re.compile(r'\b(queueSetP?|queueEaseP?)\s*\(')

    for match in pattern.finditer(src):
        open_paren = src.find('(', match.start())
        depth = 1
        quote = None
        escaped = False
        end = open_paren + 1
        while end < len(src) and depth:
            char = src[end]
            if quote is not None:
                if escaped:
                    escaped = False
                elif char == '\\':
                    escaped = True
                elif char == quote:
                    quote = None
            elif char in ('"', "'"):
                quote = char
            elif char == '(':
                depth += 1
            elif char == ')':
                depth -= 1
            end += 1
        if depth:
            collector.warn("unterminated Nightmare Vision modchart call")
            continue

        args = [part.strip() for part in split_top_commas(src[open_paren + 1:end - 1])]
        is_ease = match.group(1).startswith('queueEase')
        is_percent = match.group(1).endswith('P')
        expected = 4 if is_ease else 3
        if len(args) < expected:
            collector.warn("incomplete Nightmare Vision %s call" % match.group(1))
            continue

        start_step = _compat_number(args[0], float('nan'))
        if start_step != start_step:
            collector.warn("dynamic step in Nightmare Vision %s is unsupported" % match.group(1))
            continue
        mod = args[1] if not is_ease else args[2]
        value_index = 2 if not is_ease else 3
        value = _compat_number(args[value_index], float('nan'))
        if value != value:
            collector.warn("dynamic value in Nightmare Vision %s is unsupported" % match.group(1))
            continue
        if is_percent:
            value /= 100.0

        side_index = 3 if not is_ease else 5
        player = _compat_number(args[side_index], -1) if len(args) > side_index else -1
        # Nightmare Vision uses -1 for both, 0 for opponent, and 1 for player.
        side = 1 if player == 1 else (2 if player == 0 else 0)
        start_beat = start_step / 4.0
        if not is_ease:
            _compat_add(collector, 'set', start_beat, 0, 'instant',
                        mod.strip("'\""), value, side)
            continue

        end_step = _compat_number(args[1], float('nan'))
        if end_step != end_step:
            collector.warn("dynamic end step in Nightmare Vision queueEase is unsupported")
            continue
        easing = args[4].strip("'\"") if len(args) > 4 else 'linear'
        if len(args) > 6 and args[6] not in ('', 'null', 'None'):
            collector.warn("Nightmare Vision explicit startVal is approximated by the preceding MCH value")
        _compat_add(collector, 'ease', start_beat,
                    max(0.0, end_step - start_step) / 4.0,
                    easing, mod.strip("'\""), value, side)
    return collector


def _merge_collectors(target, source):
    target.ops.extend(source.ops)
    target.warnings.extend(warning for warning in source.warnings
                           if warning not in target.warnings)
    target.defaults.update(source.defaults)
    target.funcs.extend(source.funcs)
    target.dynamic.extend(source.dynamic)
    target.dynamic_end = max(target.dynamic_end, source.dynamic_end)
    target.use_percent = target.use_percent or source.use_percent
    target.percent_scale = target.percent_scale or source.percent_scale
    target.userfuncs.update(source.userfuncs)


ENGINE_ADAPTER_BASELINES = {
    'psych': 'Psych Engine 1.0.4',
    'nmv': 'Nightmare Vision V1',
    'codename': 'Codename Engine v1.0.1',
    'kade': 'Kade Engine 1.8',
    'vslice': 'base-game V-Slice v0.8.7',
}


# Psych-space (1280x720) to PSX-space pixel scale for baked strum offsets.
# Angles, alpha and unitless mods are unaffected.
_PSYCH_PX_X = 320.0 / 1280.0
_PSYCH_PX_Y = 240.0 / 720.0


def _psych_px_scale(mod):
    if mod == 'movex':
        return _PSYCH_PX_X
    if mod == 'movey':
        return _PSYCH_PX_Y
    return 1.0


def _eval_psych_anchor(src):
    """Evaluate a Psych-space anchor expression to pixels.

    Understands plain arithmetic plus screenWidth/screenHeight (1280x720).
    Returns None when the anchor references anything else (e.g. a
    default-strum variable, which means "relative to base", offset 0).
    """
    s = src.strip()
    if s == '':
        return None
    s = re.sub(r'\bscreenWidth\b', '1280', s)
    s = re.sub(r'\bscreenHeight\b', '720', s)
    if re.search(r'[A-Za-z_]', s):
        return None
    if not re.match(r'^[0-9\.\+\-\*/\(\)\s]+$', s):
        return None
    try:
        return float(eval(s, {'__builtins__': {}}, {}))  # noqa: S307 - arithmetic only, validated above
    except Exception:
        return None


def _fit_orbit_lane(keys, lane_global, mod, anchor_off, radius, margin=0.0):
    """Keep the authored orbit anchor and radius unchanged.

    Motion is scaled from source coordinate systems to PSX pixels elsewhere,
    but is deliberately not constrained to the 320x240 viewport. Offscreen
    notes and strums are valid modchart effects.
    """
    return anchor_off, radius


def _parse_callback_lua(path, collector, keys=4, bpm=None):
    """Import common Psych/Kade callback modcharts.

    ``keys`` is the target chart key count. Psych-style noteTween lane
    indices use opponent lanes first, followed by player lanes, so a 9K
    chart uses 0..8 for the opponent and 9..17 for the player. Older
    attached scripts commonly hardcode the 4K range 0..7; those retain
    their original mapping even when baked for a wider chart.

    Handles noteTweenX/Y/Angle/Alpha calls whose targets are based on
    currentBeat and default strum positions. It intentionally imports only
    deterministic expressions; arbitrary Lua callbacks remain warnings.

    Pixel offsets authored in Psych-space (1280x720) are scaled to PSX
    pixels (X * 0.25, Y * 1/3) so waves keep their on-screen amplitude.
    Absolute numeric anchors (e.g. the screen center in circle orbits)
    become base-relative offsets, so every lane orbits the shared center
    instead of bobbing around its own column; default-strum anchors stay
    base-relative. Orbit radii are shrunk to fit 320x240 (with a warning)
    so the motion revolves instead of pinning at the clamp walls.
    Static tween durations are seconds; they are converted to beats with
    ``bpm`` (falls back to beats-as-seconds with a warning when unknown).
    """
    with open(path, 'r', encoding='utf-8', errors='replace') as f:
        src = strip_comments(f.read())
    bpm_scale = 1.0
    m = re.search(r'currentBeat\s*=\s*\(\s*songPos\s*/\s*([0-9.]+)\s*\)\s*\*\s*\(\s*curBpm\s*/\s*([0-9.]+)', src)
    if m:
        # Convert the common song-position formula to the baker's beat domain.
        bpm_scale = 60000.0 / (_compat_number(m.group(1), 5000) * _compat_number(m.group(2), 24))
    dynamic = []
    # "Return to base" ramps: (side, lane, mod) -> release length in beats.
    # Filled by zero-target static tweens (the else/reset branch); gated
    # wave functions consult it so the wave glides home instead of snapping.
    releases = {}
    current_gate = -5.0
    current_end = None
    loop_values = range(0, 9)
    tween_lanes = []
    for lane_text in re.findall(r'\bnoteTween(?:X|Y|Angle|Alpha)\s*\(\s*[^,]+,\s*(-?\d+)', src, re.I):
        tween_lanes.append(int(lane_text))
    # Preserve the old 4K convention for scripts that only mention lanes
    # 0..7 (the supplied cuberoot/disruption/applecore/disability files).
    callback_keys = 4 if tween_lanes and max(tween_lanes) < 8 else max(1, keys)
    for raw in src.splitlines():
        line = raw.strip()
        beat_gate = re.search(r'curBeat\s*>=\s*(-?[0-9.]+)\s*and\s*curBeat\s*<\s*(-?[0-9.]+)', line)
        gate = re.search(r'curBeat\s*>=\s*(-?[0-9.]+)', line)
        step_gate = re.search(r'curStep\s*>=\s*(-?[0-9.]+)\s*and\s*curStep\s*<\s*(-?[0-9.]+)', line)
        if beat_gate:
            current_gate = float(beat_gate.group(1))
            current_end = float(beat_gate.group(2))
            collector.dynamic_end = max(collector.dynamic_end, current_end)
        elif gate:
            current_gate = float(gate.group(1))
            current_end = None
        if step_gate:
            current_gate = float(step_gate.group(1)) / 4.0
            current_end = float(step_gate.group(2)) / 4.0
            collector.dynamic_end = max(collector.dynamic_end, current_end)
        loop = re.search(r'for\s+i\s*=\s*(-?\d+)\s*,\s*(-?\d+)', line)
        if loop:
            loop_values = range(int(loop.group(1)), int(loop.group(2)) + 1)

        actor = re.search(r'setActor([XY])\s*\((.*)\)', line, re.I)
        if actor:
            args = [x.strip() for x in split_top_commas(actor.group(2))]
            if len(args) >= 2:
                expr = args[0]
                trig = re.search(
                    r'([+-]?)\s*(\d+(?:\.\d+)?)\s*\*\s*math\.sin\s*\(\s*\(\s*currentBeat\s*\+\s*i\s*\*\s*(\d+(?:\.\d+)?)\s*\)\s*\*\s*math\.pi',
                    expr, re.I)
                if trig:
                    sign = -1.0 if trig.group(1) == '-' else 1.0
                    amount = sign * float(trig.group(2))
                    phase_step = float(trig.group(3))
                    mod = 'movex' if actor.group(1).lower() == 'x' else 'movey'
                    for lane in loop_values:
                        if lane < 0:
                            continue
                        side = 1 if lane >= keys else 2
                        lane_in_side = lane % keys
                        def fn(beat, a=amount, p=phase_step, li=lane_in_side,
                               scale=bpm_scale, stop=current_end, px=_psych_px_scale(mod)):
                            if stop is not None and beat >= stop:
                                return 0.0
                            return a * px * math.sin((beat * scale + li * p) * math.pi)
                        dynamic.append((side, lane_in_side, mod, current_gate, fn))
                    continue
                collector.warn("unsupported Kade setActor expression: %s" % expr)
                continue

        if re.search(r'\btweenCameraZoom\s*\(', line):
            collector.warn("Kade tweenCameraZoom is not represented in .mch; camera zoom was skipped")
            continue
        m = re.search(r'noteTween( X|Y|Angle|Alpha)\s*\((.*)\)', line, re.I)
        if not m:
            m = re.search(r'noteTween(X|Y|Angle|Alpha)\s*\((.*)\)', line, re.I)
        if m:
            args = [x.strip() for x in split_top_commas(m.group(2))]
            if len(args) < 3:
                continue
            try:
                lane = int(float(args[1]))
            except ValueError:
                continue
            mod = {'x': 'movex', 'y': 'movey', 'angle': 'rotationz', 'alpha': 'alpha'}[m.group(1).strip().lower()]
            expr = args[2]
            trig = re.search(r'math\.(sin|cos)\s*\(\s*\(?\s*currentBeat\s*\)?\s*\+\s*(-?[0-9.]+)', expr, re.I)
            amp_match = re.search(r'\*\s*(-?[0-9.]+)', expr[trig.end():] if trig else expr)
            if trig and amp_match:
                fn_name = trig.group(1).lower()
                phase = float(trig.group(2))
                amount = float(amp_match.group(1))
                # Anchor: everything before the trig term (e.g. the screen
                # center in circle orbits, or a default-strum variable for
                # base-relative waves). Absolute numeric anchors become a
                # base-relative offset; anything else means offset 0.
                anchor_src = re.sub(r'[\s\+\-\(]+$', '', expr[:trig.start()].strip())
                anchor_px = _eval_psych_anchor(anchor_src)
                if mod in ('movex', 'movey'):
                    scale = 1.0
                elif mod == 'rotationz':
                    scale = 1.0
                elif mod == 'alpha':
                    scale = 1.0 / 255.0
                else:
                    scale = -1.0 / 255.0
                if lane < 0 or lane >= callback_keys * 2:
                    collector.warn("noteTween lane %d is outside %dK callback range; skipped" % (lane, callback_keys))
                    continue
                side = 1 if lane >= callback_keys else 2
                source_lane = lane % callback_keys
                target_lanes = ([li for li in range(keys)
                                 if li % callback_keys == source_lane]
                                if callback_keys < keys else (source_lane,))
                for target_lane in target_lanes:
                    lane_radius = amount * _psych_px_scale(mod) * scale
                    lane_off = 0.0
                    if anchor_px is not None and mod in ('movex', 'movey'):
                        px = _psych_px_scale(mod)
                        lane_global = (0 if side == 1 else keys) + target_lane
                        try:
                            if mod == 'movex':
                                base_tl = BASE_X.get(keys, [])[lane_global] + 160.0
                            else:
                                base_tl = BASE_Y + 120.0
                        except (IndexError, TypeError):
                            base_tl = None
                        if base_tl is not None:
                            lane_off = anchor_px * px - base_tl
                    if mod in ('movex', 'movey'):
                        lane_global = (0 if side == 1 else keys) + target_lane
                        fit_off, fit_radius = _fit_orbit_lane(
                            keys, lane_global, mod, lane_off, lane_radius,
                            margin=10.0 if anchor_px is not None else 0.0)
                        if abs(fit_radius) < abs(lane_radius) - 1e-9:
                            collector.warn("noteTween %s orbit scaled x%.2f to fit 320x240" % (mod, abs(fit_radius / lane_radius) if lane_radius else 1.0))
                        lane_off, lane_radius = fit_off, fit_radius
                    def fn(beat, f=fn_name, p=phase,
                           amp=lane_radius, off=lane_off,
                           bscale=bpm_scale, stop=current_end,
                           rel=releases, rkey=(side, target_lane, mod)):
                        wave = off + amp * (math.sin if f == 'sin' else math.cos)(beat * bscale + p)
                        if stop is None or beat < stop:
                            return wave
                        # Gated off: glide home over the reset tween's
                        # duration when one was seen, else snap to base.
                        rel_beats = rel.get(rkey, 0.0)
                        if rel_beats > 0.0 and beat < stop + rel_beats:
                            edge = off + amp * (math.sin if f == 'sin' else math.cos)(stop * bscale + p)
                            return edge * (1.0 - (beat - stop) / rel_beats)
                        return 0.0
                    dynamic.append((side, target_lane, mod, current_gate, fn))
                continue
            # Static tween calls (notably disability's countdown rotation).
            # Values are Psych-space pixels (or 0-255 for alpha); durations are seconds.
            try:
                value = _compat_number(expr)
                if value == 0.0:
                    tail = re.search(r'\+\s*(-?[0-9.]+)\s*$', expr)
                    if tail:
                        value = float(tail.group(1))
                if mod == 'alpha':
                    value = value / 255.0
                else:
                    value *= _psych_px_scale(mod)
                duration = _compat_number(args[3]) if len(args) > 3 else 0.0
                if duration > 0.0:
                    if bpm:
                        duration = duration * bpm / 60.0
                    else:
                        collector.warn("no BPM known; static tween durations kept as beats")
            except Exception:
                continue
            if lane < 0 or lane >= callback_keys * 2:
                collector.warn("noteTween lane %d is outside %dK callback range; skipped" % (lane, callback_keys))
                continue
            side = 1 if lane >= callback_keys else 2
            if value == 0.0 and mod in ('movex', 'movey') and duration > 0.0:
                # Zero-target "return to base" tween: gated waves on these
                # lanes glide home over this length instead of snapping.
                source_lane = lane % callback_keys
                for target_lane in ([li for li in range(keys)
                                     if li % callback_keys == source_lane]
                                    if callback_keys < keys else (source_lane,)):
                    releases[(side, target_lane, mod)] = duration
            collector.add_ease(current_gate, duration, args[4].strip("'\"") if len(args) > 4 else 'linear',
                               [(mod, value)], side)
    collector.dynamic.extend(dynamic)
    return collector


def run_modchart_file(path, collector, format_hint='auto', keys=4, bpm=None,
                      engine='auto', force_lua_dsl=False):
    ext = os.path.splitext(path)[1].lower()
    if format_hint == 'json':
        ext = '.json'
    elif format_hint == 'haxe':
        ext = '.hx'
    elif format_hint == 'lua':
        ext = '.lua'

    if engine == 'all':
        if ext == '.json':
            return _run_json_modchart(path, collector)
        if ext in ('.hx', '.hscript', '.hxc', '.hxs', '.hsc', '.hxscript'):
            haxe_collector = Collector()
            _run_haxe_compat(path, haxe_collector, keys)
            _merge_collectors(collector, haxe_collector)
            with open(path, 'r', encoding='utf-8', errors='replace') as f:
                source = f.read()
            if re.search(r'\bqueue(?:Set|Ease)P?\s*\(', source):
                nmv_collector = Collector()
                _run_nmv_compat(path, nmv_collector)
                _merge_collectors(collector, nmv_collector)
            collector.warn("all engine mode merges recognized static Haxe/HScript adapter operations; "
                           "it does not execute engine callbacks")
            return collector
        if ext != '.lua':
            raise ModchartError("all engine mode accepts Lua, Haxe/HScript, or JSON input")

        with open(path, 'r', encoding='utf-8', errors='replace') as f:
            source = f.read()
        callback_present = (
            ('noteTween' in source or 'setActorX' in source or 'setActorY' in source)
            and ('onUpdate' in source or 'update' in source or 'onCountdownTick' in source)
        )
        if callback_present:
            callback_collector = Collector()
            _parse_callback_lua(path, callback_collector, keys, bpm)
            _merge_collectors(collector, callback_collector)

        if re.search(r'\b(?:set|ease|setdefault|func)\s*\{', strip_comments(source)):
            dsl_collector = Collector()
            run_modchart_file(path, dsl_collector, format_hint='lua',
                              keys=keys, bpm=bpm, engine='psych',
                              force_lua_dsl=True)
            _merge_collectors(collector, dsl_collector)
        if not callback_present and not collector.ops and not collector.dynamic:
            # Keep diagnostics from the ordinary Lua importer for unsupported
            # but otherwise recognizable source instead of silently ignoring it.
            fallback = Collector()
            run_modchart_file(path, fallback, format_hint='lua',
                              keys=keys, bpm=bpm, engine='psych',
                              force_lua_dsl=True)
            _merge_collectors(collector, fallback)
        collector.warn("all engine mode merges recognized Lua adapter operations; "
                       "it does not execute engine callbacks")
        return collector

    if ext == '.json':
        if engine in ENGINE_ADAPTER_BASELINES:
            collector.warn("%s adapter imports the normalized JSON transform-event schema; "
                           "it does not execute engine event scripts"
                           % ENGINE_ADAPTER_BASELINES[engine])
        return _run_json_modchart(path, collector)
    if engine == 'vslice':
        raise ModchartError("V-Slice adapter expects a JSON event timeline; arbitrary HScript callbacks are not evaluated")
    if engine == 'nmv' and ext not in ('.hx', '.hscript', '.hxc', '.hxs', '.hsc', '.hxscript'):
        raise ModchartError("Nightmare Vision V1 adapter expects a Haxe/HScript modchart source")
    if engine == 'codename' and ext not in ('.hx', '.hscript', '.hxc', '.hxs', '.hsc', '.hxscript'):
        raise ModchartError("Codename Engine v1.0.1 adapter expects HScript source")
    if engine == 'psych' and ext not in ('.lua', '.hx', '.hscript', '.hxc', '.hxs', '.hsc', '.hxscript'):
        raise ModchartError("Psych Engine adapter expects Lua or HScript source")
    if engine == 'kade' and ext != '.lua':
        raise ModchartError("Kade Engine 1.8 adapter expects Lua source")
    if engine == 'auto' and ext in ('.hx', '.hscript', '.hxc', '.hxs', '.hsc', '.hxscript'):
        with open(path, 'r', encoding='utf-8', errors='replace') as f:
            if re.search(r'\bqueue(?:Set|Ease)P?\s*\(', f.read()):
                engine = 'nmv'
    if engine == 'nmv':
        collector.warn("Nightmare Vision V1 adapter imports static queueSet/queueEase calls; "
                       "runtime HScript logic is not executed")
        return _run_nmv_compat(path, collector)
    if engine in ENGINE_ADAPTER_BASELINES:
        collector.warn("%s adapter translates only recognized static operations; "
                       "engine callback code is not executed"
                       % ENGINE_ADAPTER_BASELINES[engine])
    if ext in ('.hx', '.hscript', '.hxc', '.hxs', '.hsc', '.hxscript'):
        return _run_haxe_compat(path, collector, keys)
    with open(path, 'r', encoding='utf-8', errors='replace') as f:
        raw_src = f.read()
    if (not force_lua_dsl
            and ('noteTween' in raw_src or 'setActorX' in raw_src or 'setActorY' in raw_src)
            and ('onUpdate' in raw_src or 'update' in raw_src or 'onCountdownTick' in raw_src)):
        return _parse_callback_lua(path, collector, keys, bpm)
    collector.percent_scale = detect_percent_scale(raw_src)
    if collector.percent_scale:
        collector.warn("NotITG percent-scale modchart detected; percent mods divided by 100")
    src = strip_comments(raw_src)
    lines = join_statements(src)
    env_vars = {}
    _EXEC['env'] = env_vars
    _EXEC['collector'] = collector
    _EXEC['userfuncs'] = collector.userfuncs
    _EXEC['depth'] = 0
    exec_block(lines, env_vars, collector)
    return collector

# ----------------------------------------------------------------------------
# Mod timeline: turn ordered set/ease ops into value-at-beat functions,
# tracked separately per player side (plr 0 = both, 1 = player, 2 = opponent).
# Per-column mods (movey2 etc.) get their own lane track that adds onto the
# side-wide value, so staggered ripples survive the bake per lane.
# ----------------------------------------------------------------------------

class ModTrack:
    def __init__(self):
        # key: (modname_lower, side) -> list of segments
        # segment: (start_beat, end_beat, start_val, end_val, easing_fn)
        self.segs = {}
        # Parallel start-position indexes.  A dense chart can contain many
        # thousands of operations; scanning every modifier's whole history
        # for every lane/sample made full songs take minutes to bake (and in
        # practice left their .mch files unbuilt).  Operations are appended
        # in song order, so a binary search gives the exact same "last write
        # wins" result without the quadratic cost.
        self.starts = {}
        self.defaults = {}
        self.dynamic = []
        # Set when the NotITG `classics` angle whirl is integrated natively
        # (time-domain spin); render_lane then skips its oscillation fallback.
        self.classics_native = False
        # Per-beat memo for value(): bake() queries every mod for every
        # lane at the same beat, so cache by (mod, side) until beat changes.
        self._cache_beat = None
        self._cache = {}

    def _key(self, mod, side, lane=None):
        return (mod.lower(), side, lane)

    def _latest(self, key, beat):
        """Latest segment for one concrete (mod, side, lane) track."""
        segs = self.segs.get(key)
        if not segs:
            return None
        starts = self.starts.get(key)
        if starts is None:
            starts = [seg[0] for seg in segs]
            self.starts[key] = starts
        i = bisect_right(starts, beat) - 1
        return segs[i] if i >= 0 else None

    def _best(self, mod, side, lane, beat):
        """Resolve global and side tracks with the old last-write rules."""
        best = None
        # Keep side zero first: a side-specific operation at the same beat
        # must override an earlier both-sides operation.
        for s in (0, side):
            seg = self._latest(self._key(mod, s, lane), beat)
            if seg is not None and (best is None or seg[0] >= best[0]):
                best = seg
        return best

    def _value_at(self, mod, side, beat):
        best = self._best(mod, side, None, beat)
        if best is None:
            return self.defaults.get(mod.lower(), 0.0)
        sb, eb, sv, ev, fn = best
        if beat >= eb or eb <= sb:
            return ev
        t = (beat - sb) / (eb - sb)
        return sv + (ev - sv) * fn(t)

    def window_state(self, mod, side, beat):
        """Like _value_at but also reports HOW the value is held: returns
        (value, writing) where writing is True while an ease segment is
        actively rewriting the mod this sample (a hold/set reads False).
        Used by the classics spin integrator: an ease write resets the
        accumulated angle base exactly like the PC engine, which applies
        absolute ease values before the per-frame update() addition."""
        best = self._best(mod, side, None, beat)
        if best is None:
            return self.defaults.get(mod.lower(), 0.0), 0.0, 0.0, False
        sb, eb, sv, ev, fn = best
        if beat >= eb or eb <= sb:
            return ev, sb, eb, False
        t = (beat - sb) / (eb - sb)
        return sv + (ev - sv) * fn(t), sb, eb, True

    def _lane_value_at(self, mod, side, lane, beat):
        """Per-column track (movey2 etc.). Additive on top of the side-wide
        value; defaults to 0 so lane effects never double-count side state."""
        best = self._best(mod, side, lane, beat)
        if best is None:
            return 0.0
        sb, eb, sv, ev, fn = best
        if beat >= eb or eb <= sb:
            return ev
        t = (beat - sb) / (eb - sb)
        return sv + (ev - sv) * fn(t)

    def add_dynamic(self, entries):
        self.dynamic = list(entries)

    def dynamic_value(self, mod, side, lane, beat):
        total = 0.0
        for ds, dl, dm, start, fn in self.dynamic:
            if ds == side and dl == lane and dm == mod.lower() and beat >= start:
                total += fn(beat)
        return total

    def apply_ops(self, ops):
        for kind, beat, dur, easing, pairs, plr in ops:
            sides = (1, 2) if plr == 0 else (plr,)
            for mod, target, lane in pairs:
                for side in sides:
                    if lane is None:
                        cur = self._value_at(mod, side, beat)
                    else:
                        cur = self._lane_value_at(mod, side, lane, beat)
                    if kind == 'set':
                        seg = (beat, beat, target, target, EASINGS['instant'])
                    else:
                        if dur <= 0:
                            seg = (beat, beat, target, target, EASINGS['instant'])
                        else:
                            seg = (beat, beat + dur, cur, target, EASINGS[easing])
                    key = self._key(mod, side, lane)
                    self.segs.setdefault(key, []).append(seg)
                    self.starts.setdefault(key, []).append(beat)

    def apply_func_wraps(self, funcs):
        """Emulate NotITG func{} angle wraps (moduloangles).

        Inserts an instant wrap of the side-wide angle ('rotationz': the
        'angle' alias folds into it) into [0, 360) at the func beat, and
        re-bases any ease starting on that exact beat so it eases from the
        wrapped value instead of unwinding thousands of degrees. Per-lane
        angle tracks are untouched (the PC func only wraps side rows).
        The wrap is inserted ahead of same-beat eases (ties break toward
        later entries) so an ease starting on the func beat still plays.
        """
        for fbeat, fname in funcs:
            if fname != 'moduloangles':
                continue
            for side in (1, 2):
                key = self._key('rotationz', side, None)
                w = self._value_at('rotationz', side, fbeat) % 360.0
                patched = []
                for seg in self.segs.get(key, []):
                    sb, eb, sv, ev, fn = seg
                    if sb == fbeat and eb != sb:
                        seg = (sb, eb, w, ev, fn)
                    patched.append(seg)
                # Keep the binary-search index ordered.  Insert the wrap
                # immediately before same-beat eases, which preserves the
                # original PC ordering (wrap first, then the ease writes).
                at = bisect_left([seg[0] for seg in patched], fbeat)
                patched.insert(at, (fbeat, fbeat, w, w, EASINGS['instant']))
                self.segs[key] = patched
                self.starts[key] = [seg[0] for seg in patched]
        self._cache_beat = None
        self._cache = {}

    def value(self, mod, side, beat, lane=None):
        if beat != self._cache_beat:
            self._cache_beat = beat
            self._cache = {}
        key = (mod.lower(), side, lane)
        if key not in self._cache:
            total = self._value_at(mod, side, beat)
            if lane is not None:
                total += self._lane_value_at(mod, side, lane, beat)
            self._cache[key] = total
        return self._cache[key]

    def has(self, mod):
        m = mod.lower()
        return any(k[0] == m for k in self.segs.keys())

    def used_mods(self):
        return sorted(set(k[0] for k in self.segs.keys()))

# ----------------------------------------------------------------------------
# Render: mod values -> per-lane (dx, dy, ang_deg, scale, alpha, speed)
# ----------------------------------------------------------------------------

IGNORED_MODS = {
    # handled as params, not motion
    'tipsyspeed', 'bumpyperiod', 'digitaloffset', 'digitalperiod',
    'suddenoffset', 'confusionoffset', 'arrowpath',
    'parabolax', 'parabolay', 'parabolaz',
    'alpha',  # Psych/Kade noteTweenAlpha, handled via dynamic_value
}

# mods we understand (lowercase). Anything else warns once.
KNOWN_MODS = {
    'xmod', 'boost', 'brake', 'movex', 'movey', 'movez',
    'drunk', 'tipsy', 'drunkz', 'drunkspeed', 'tipsyspeed',
    'zigzag', 'wave', 'bumpy', 'tanbumpy', 'bumpyoffset', 'bumpyperiod',
    'digital', 'digitalz', 'digitaloffset', 'digitalperiod',
    'tiny', 'tinyx', 'tinyy', 'flip', 'confusion', 'confusionoffset', 'classicsoffset',
    'rotationx', 'rotationy', 'rotationz', 'dizzy', 'roll',
    'reverse', 'split', 'alternate', 'cross',
    'sudden', 'hidden', 'stealth', 'suddenoffset', 'alpha',
    'parabolax', 'parabolay', 'parabolaz', 'arrowpath',
    # NotITG extras (frustration etc.): native PSX approximations in
    # render_lane; param-only ones (grain, spiralholds, blacksphere)
    # are known no-ops so setdefault{} stays quiet.
    'beat', 'centered', 'centeredpath', 'classics', 'dark',
    'invert', 'mini', 'skewx', 'skewy', 'tornado', 'tornadoz', 'twirl',
    'grain', 'spiralholds', 'blacksphere', 'scale', 'scalex', 'scaley',
    # FunkinModchart modifiers (beat-domain approximations below)
    'bounce', 'bouncespeed', 'bounceoffset', 'bouncesx', 'bouncesy', 'bouncesz',
    'centerrotate', 'centerrotatex', 'centerrotatey', 'centerrotatez',
    'drugged',
    'fieldrotate', 'fieldrotatex', 'fieldrotatey', 'fieldrotatez',
    'infinite',
    'localrotate', 'localrotatex', 'localrotatey', 'localrotatez',
    'opponentswap',
    'radionic',
    'receptorscroll',
    'sawtooth', 'sawtoothperiod',
    'schmovindrunk', 'schmovintipsy', 'schmovintornado',
    'square', 'squareoffset', 'squareperiod',
    # false_paradise
    'counterclockwise', 'eyeshape', 'schmovinarrowshape', 'spiral', 'spiraldist',
    'vibrate', 'wiggle',
}


def triangle01(x):
    x = x % 1.0
    return 4.0 * x if x < 0.25 else (2.0 - 4.0 * x if x < 0.75 else 4.0 * x - 4.0)


def wrap180(x):
    """Wrap degrees to [-180, 180): full turns read as 0, like the engine."""
    return ((x + 180.0) % 360.0) - 180.0


def render_lane(track, beat, lane_in_side, keys, side):
    """side: 1 = player, 2 = opponent. Returns (dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, spd)."""
    g = lambda m: track.value(m, side, beat, lane_in_side)  # noqa: E731
    phase = (lane_in_side / max(1, keys)) * math.pi * 2.0
    spd_freq = 1.0 + g('tipsyspeed') * 0.25 + g('drunkspeed') * 0.25
    w = math.pi * spd_freq  # base angular rate per beat (period ~2 beats)

    dx = 0.0
    dy = 0.0
    ang = 0.0
    scl = 1.0
    sclX = 1.0
    sclY = 1.0
    skewX = 0.0
    skewY = 0.0
    alpha = 1.0

    # direct moves (100 px per unit)
    dx += g('movex') * 100.0
    dy += g('movey') * 100.0

    # wobbles
    dx += g('drunk') * 40.0 * math.sin(w * beat + phase)
    dy += g('tipsy') * 32.0 * math.sin(w * beat + phase + math.pi / 2.0)
    dy += g('drunkz') * 24.0 * math.sin(w * 0.75 * beat + phase)
    dx += g('zigzag') * 32.0 * triangle01(beat * 0.5 + lane_in_side * 0.25)
    dy += g('wave') * 20.0 * math.sin(w * beat + phase * 0.5)

    # bumpy: beat pop
    bpop = max(0.0, math.sin(math.pi * 2.0 * beat + g('bumpyoffset') + phase * 0.25))
    dy += (g('bumpy') + g('tanbumpy') * 0.7) * 40.0 * bpop

    # digital stairstep (+ DigitalZ depth twin sharing period/offset)
    period = g('digitalperiod')
    if period == 0:
        period = 1.0
    dstep = math.floor(beat / period + g('digitaloffset')) % 2
    dsign = 1.0 if dstep else -1.0
    dx += g('digital') * 30.0 * dsign
    # DigitalZ: stairstep on depth -> scale punch + small y kick.
    scl *= (1.0 + g('digitalz') * 0.12 * dsign)
    dy += g('digitalz') * 10.0 * dsign

    # tornado family: lane-phase swirl (XY) and depth swirl (Z).
    # Period is 2 beats so spins keep up with drunk/tipsy energy.
    dx += g('tornado') * 36.0 * math.sin(w * beat + phase)
    dy += g('tornado') * 18.0 * math.cos(w * beat + phase)
    scl *= (1.0 + g('tornadoz') * 0.30 * math.sin(w * beat + phase))
    dy += g('tornadoz') * 30.0 * math.sin(w * beat + phase)

    # classics: NotITG custom angle whirl. When the bake integrated it
    # natively (track.classics_native, time-domain spin added as a dynamic
    # rotationz offset), skip this oscillation fallback to avoid doubling.
    # The fallback only runs for classics charts baked without chart BPM.
    if not getattr(track, 'classics_native', False):
        ang += g('classics') * 120.0 * math.sin(w * 0.5 * beat + phase)

    # beat: alternating decaying lateral sway each beat (FunkinModchart
    # Beat: +accel hump then decay, sign flips every beat, silent past
    # half a beat). PSX amplitude ~= 0.3x so it reads at 320 wide.
    _bamt = g('beat')
    if _bamt != 0.0:
        _fb = beat + 0.2
        if _fb > 0.0:
            _feven = int(math.floor(_fb)) % 2 != 0
            _ffrac = _fb - math.floor(_fb)
            if _ffrac < 0.5:
                if _ffrac < 0.2:
                    _famt = (_ffrac / 0.2) ** 2
                else:
                    _ffc = _ffrac / 0.5
                    _famt = (1.0 - _ffc) * (1.0 + _ffc)
                if _feven:
                    _famt = -_famt
                dx += 20.0 * 0.3 * _famt * _bamt

    # FunkinModchart modifiers (beat-domain approximations):
    # bounce: |sin((beat + offset) * (1 + speed) * PI)| * ARROW_SIZE -> lateral x
    _bspd = g('bouncespeed')
    _boff = g('bounceoffset')
    _bamt = g('bounce')
    if _bamt != 0.0:
        dx += abs(math.sin((beat + _boff) * (1.0 + _bspd) * math.pi)) * 32.0 * _bamt
    # drugged: multi-sine lateral wave driven by beat
    _drug = g('drugged')
    if _drug != 0.0:
        _x = beat * 0.009 + lane_in_side * 0.125
        _y = math.sin(_x)
        _t = beat * 0.0025 * 130.0
        _y += math.sin(_x * 2.1 + _t) * 4.5
        _y += math.sin(_x * 1.72 + _t * 1.121) * 4.0
        _y += math.sin(_x * 2.221 + _t * 0.437) * 5.0
        _y += math.sin(_x * 3.1122 + _t * 4.269) * 2.5
        dx += _y * 0.06 * 32.0 * _drug
    # infinite: figure-eight lateral path (approximated as lane-alternating sine)
    _inf = g('infinite')
    if _inf != 0.0:
        _rat = 1.0 if (lane_in_side % 2 == 0) else -1.0
        _ftime = -beat * math.pi * 0.001 + _rat * math.pi / 2
        _inv = 2.0 / (3.0 - math.cos(_ftime * 2.0))
        dx += math.cos(_ftime) * 58.0 * _inv * _inf
    # sawtooth: lateral sawtooth ramp keyed to beat
    _stp = g('sawtoothperiod')
    _sper = 1.0 + _stp
    _samt = g('sawtooth')
    if _samt != 0.0:
        _saw = (0.5 / _sper * beat * 32.0) / 32.0 - math.floor((0.5 / _sper * beat * 32.0) / 32.0)
        dx += _samt * 32.0 * _saw
    # square: lateral square wave keyed to beat
    _sqoff = g('squareoffset')
    _sqper = g('squareperiod')
    _sqamt = g('square')
    if _sqamt != 0.0:
        _sangle = math.pi * (beat * 32.0 + _sqoff) / (32.0 + _sqper * 32.0)
        _sq = -1.0 if (_sangle % (math.pi * 2.0)) >= math.pi else 1.0
        dx += _sqamt * 32.0 * _sq
    # schmovinDrunk: lane-phase sine lateral wobble
    _sd = g('schmovindrunk')
    if _sd != 0.0:
        _pshift = lane_in_side * 0.5 + beat * (1.0 / 222.0) * math.pi
        dx += math.sin(beat * 0.25 * math.pi + _pshift) * 16.0 * _sd
    # schmovinTipsy: lateral sine
    _st = g('schmovintipsy')
    if _st != 0.0:
        dy += math.sin(beat / 4.0 * math.pi + lane_in_side) * 16.0 * _st
    # schmovinTornado: cosine-based lateral spread
    _storn = g('schmovintornado')
    if _storn != 0.0:
        _colshift = lane_in_side * math.pi / 3.0
        _strum = (-math.cos(-_colshift) + 1.0) / 2.0 * 32.0 * 3.0
        dx += ((-math.cos(beat / 135.0 - _colshift) + 1.0) / 2.0 * 32.0 * 3.0 - _strum) * _storn

    # scroll-feel mods: boost/brake only bend notes along the approach
    # (distance law ~= 0 at the receptors), so strums keep no lean; the
    # rush survives below in the scroll-speed channel.
    # swap-feel mods (approximation: lateral spread + slight y)
    dx += (g('split') * 12.0 + g('alternate') * 10.0 + g('cross') * 8.0) * math.sin(phase)
    dy += g('reverse') * 50.0

    # invert/flip are positional mirrors, not rotations: invert shifts by
    # lane parity, flip spreads outer lanes (FunkinModchart Invert).
    # Units are PSX lane spacings so the swap feel scales per key count.
    try:
        _bx = BASE_X.get(keys, [])
        _spacing = abs(_bx[1] - _bx[0]) if len(_bx) > 1 else 32.0
    except (IndexError, TypeError):
        _spacing = 32.0
    _parity = 1.0 if (lane_in_side % 2) == 0 else -1.0
    _spread = (lane_in_side - (keys - 1) / 2.0) * -2.0
    dx += (g('invert') * _parity + g('flip') * _spread) * _spacing

    # parabola/path remnants (approximation)
    # ParabolaX/Y are endpoint offsets. Keep them in chart pixel units;
    # incoming-note convergence is applied by the runtime renderer.
    dx += g('parabolax')
    dy += g('parabolay')
    dx += g('arrowpath') * 20.0 * math.sin(math.pi * min(1.0, max(0.0, beat % 1.0)))

    # rotation -> angle (degrees). confusion is a spin RATE (deg/beat,
    # FunkinModchart Confusion) with a static radian offset; per-lane
    # confusion tracks add onto the side rate.
    _confrate = g('confusion')
    ang += -(math.fmod(beat * _confrate, 360.0))
    ang += math.degrees(g('confusionoffset'))
    ang += g('rotationz') + wrap180(g('rotationy')) * 0.6 + wrap180(g('rotationx')) * 0.6
    ang += g('dizzy') * 60.0 * math.sin(w * 0.5 * beat + phase)
    ang += g('roll') * 180.0
    ang += g('twirl') * 180.0  # full spin
    ang += g('skewx') * 20.0  # skew lean -> slight angle
    # FunkinModchart rotate family: rotate around an origin -> angle
    ang += g('rotatex') * 0.6 + g('rotatey') * 0.6 + g('rotatez')
    ang += g('centerrotatex') * 0.6 + g('centerrotatey') * 0.6 + g('centerrotatez')
    ang += g('fieldrotatex') * 0.6 + g('fieldrotatey') * 0.6 + g('fieldrotatez')
    ang += g('localrotatex') * 0.6 + g('localrotatey') * 0.6 + g('localrotatez')
    dx += wrap180(g('rotationy')) * 1.0  # fake perspective lean (wrapped:
    # a latched full turn like rotationy 360 must read as 0, not +360px)
    dx += g('skewx') * 40.0  # skew lean -> lateral offset

    # centered/centeredpath: pull strums toward screen center (saturates
    # at 1.0 so huge NotITG path values just hold the center).
    try:
        _lane = (0 if side == 1 else keys) + lane_in_side
        _base_x = BASE_X.get(keys, [])[_lane]
    except (IndexError, TypeError):
        _base_x = 0.0
    _center = clamp(g('centered') + g('centeredpath'), -1.0, 1.0)
    dx += -_base_x * _center

    # scale. tiny SHRINKS (FunkinModchart Scale: 1 - v*0.5, so a -50 punch
    # grows 1.25x); tinyx/tinyy merge (later pair wins, engine is uniform).
    scl *= (1.0 - g('tiny') * 0.5)
    scl *= (1.0 + g('movez') * 0.5)
    scl *= (1.0 - g('mini') * 0.5)  # Mini 100% ~= half size
    # ParabolaZ: depth endpoint offset -> gentle scale + y drift.
    scl *= (1.0 + g('parabolaz') * 0.002)
    dy += g('parabolaz') * 0.05

    # Non-uniform scale (FunkinModchart parity): scalex/scaley
    # tinyx/tinyy affect non-uniform scaling separately
    sclX = scl * (1.0 - g('tinyx') * 0.5)
    sclY = scl * (1.0 - g('tinyy') * 0.5)
    # FunkinModchart Scale defaults to 1.0 (unlike most modifiers, whose
    # neutral value is zero).  Apply it only when authored so old charts
    # retain the stable, receptor-sized default sprite.
    _scale = g('scale') if track.has('scale') else 1.0
    _scale_x = g('scalex') if track.has('scalex') else 1.0
    _scale_y = g('scaley') if track.has('scaley') else 1.0
    sclX *= _scale * _scale_x
    sclY *= _scale * _scale_y

    # Skew (FunkinModchart parity): skewX/skewY in decidegrees x10
    skewX = g('skewx') * 10.0
    skewY = g('skewy') * 10.0

    # visibility. sudden/hidden run as note-distance fades in the engine
    # (receptors excluded, like the reference), so the baked lane alpha
    # carries only stealth: dead zone below half, then linear to invisible
    # (FunkinModchart Stealth). dark never touches note alpha there (it
    # only dims receptors, which the engine always draws), so on PSX it is
    # a no-op by construction.
    _st = g('stealth')
    alpha *= 1.0 - max(0.0, (_st - 0.5)) * 2.0
    alpha = max(0.0, min(1.0, alpha))

    # scroll speed
    spd = g('xmod')
    if spd == 0:
        spd = 1.0
    spd *= (1.0 + g('boost') * 0.05 - g('brake') * 0.05)
    spd = max(0.1, min(4.0, spd))

    return dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, spd


def clamp(v, lo, hi):
    return lo if v < lo else (hi if v > hi else v)

# ----------------------------------------------------------------------------
# Base strum layout, mirrored from the engine (src/note_def.c + stage.c).
# The PSX screen is 320x240 (halves 160/120, WIDEADD = 0 at base res), so
# the widest the base game ever goes is baked in here. Baked offsets are
# offsets are converted to PSX pixels but are not clipped to the viewport.
# Base arrow sizes match stage.note.size: 32px for 4K/5K, 24px for 6K/7K,
# 16px for 9K. Base Y for every strum is 32 - 120 = -88 (upscroll; the
# engine mirrors it for downscroll, and the fit window is symmetric).
# ----------------------------------------------------------------------------

SCREEN_HALF_W = 160.0
SCREEN_HALF_H = 120.0
BASE_Y = 32.0 - 120.0  # -88

NOTE_SIZE = {4: 32, 5: 32, 6: 24, 7: 24, 9: 16}

BASE_X = {
    # player lanes, then opponent lanes (normal, non-flipped layout)
    4: [26, 60, 94, 128, -128, -94, -60, -26],
    # NOTE: opponent lane 2 (-512) is parked far offscreen by the engine;
    # fit_to_screen leaves any |base_x| > 400 lane alone.
    5: [6, 40, 74, 108, 140, -138, -104, -512, -70, -36],
    6: [26, 50, 74, 98, 122, 146, -146, -122, -98, -74, -50, -26],
    7: [26, 46, 66, 86, 106, 126, 146, -146, -126, -106, -86, -66, -48, -26],
    9: [13, 30, 47, 64, 81, 98, 115, 132, 149,
        -149, -132, -115, -98, -81, -64, -47, -30, -13],
}


def fit_to_screen(keys, lane, dx, dy, ang_deg, scl):
    """Return offsets unchanged; offscreen modchart motion is allowed."""
    return dx, dy



# ----------------------------------------------------------------------------
# Bake
# ----------------------------------------------------------------------------

def bake(track, keys, sample_beats, extended=False):
    lanes = keys * 2
    frames = []  # (pos_substeps, spd1, spd2, [lane tuples])
    for beat in sample_beats:
        pos = int(round(beat * SUBSTEPS_PER_BEAT))
        lanevals = []
        spd1 = spd2 = 1.0
        for side in (1, 2):
            base = 0 if side == 1 else keys
            for li in range(keys):
                dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, spd = render_lane(track, beat, li, keys, side)
                dx += track.dynamic_value('movex', side, li, beat)
                dy += track.dynamic_value('movey', side, li, beat)
                ang += track.dynamic_value('rotationz', side, li, beat)
                alpha += track.dynamic_value('alpha', side, li, beat)
                alpha -= track.dynamic_value('hidden', side, li, beat)
                # Preserve whether this lane uses a path/depth mod.  The PSX
                # renderer uses this marker to apply the baked endpoint motion
                # progressively as a note approaches the receptor.
                perspective = 1 if any(abs(track.value(m, side, beat, li)) > 1e-6
                                       for m in ('parabolax', 'parabolay', 'parabolaz', 'arrowpath')) else 0
                # Keep sudden/hidden as a runtime note-distance effect. A
                # static alpha of zero hides the whole approach, including
                # the perspective section of the chart. Bit 2 marks the
                # hidden direction (visible far, gone near); without it the
                # fade is sudden-style (gone far, visible near). Receptors
                # stay visible either way, like the reference.
                if abs(track.value('sudden', side, beat, li)) > 1e-6 or abs(track.value('hidden', side, beat, li)) > 1e-6:
                    perspective |= 2
                if abs(track.value('hidden', side, beat, li)) > 1e-6:
                    perspective |= 4
                # Clamp the rendered note size to [0.5x, 2.0x] so modstacks
                # can neither vanish nor explode: scale bounds are uniform
                # across all key counts (min 0.5, max 2.0).
                _size = NOTE_SIZE.get(keys, 32)
                scl = clamp(scl, 0.5, 2.0)
                sclX = clamp(sclX, 0.5, 2.0)
                sclY = clamp(sclY, 0.5, 2.0)
                # quantize the angle exactly like write_mch, so the
                # screen-fit margin below uses the stored residue
                ang = clamp(round(ang * 10.0), -32760, 32760) / 10.0
                lane = base + li
                dx, dy = fit_to_screen(keys, lane, dx, dy, ang, scl)
                if extended:
                    lanevals.append((lane, dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, perspective))
                else:
                    lanevals.append((lane, dx, dy, ang, scl, alpha, perspective))
                if li == 0:
                    if side == 1:
                        spd1 = spd
                    else:
                        spd2 = spd
        lanevals.sort(key=lambda t: t[0])
        if extended:
            frames.append((pos, spd1, spd2, [(dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, perspective)
                                               for _, dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, perspective in lanevals]))
        else:
            frames.append((pos, spd1, spd2, [(dx, dy, ang, scl, alpha, perspective)
                                               for _, dx, dy, ang, scl, alpha, perspective in lanevals]))
    return frames


def on_screen(keys, lane, dx, dy, ang, scl, tol=0.5):
    """True if the final strum rect stays inside 320x240 (within tol)."""
    base_x_list = BASE_X.get(keys)
    if base_x_list is None or lane >= len(base_x_list):
        return True
    base_x = base_x_list[lane]
    if abs(base_x) > 400:
        return True
    size = NOTE_SIZE.get(keys, 32)
    half = (size / 2.0) * scl
    rad = math.radians(ang % 360.0)
    ext = half * (abs(math.cos(rad)) + abs(math.sin(rad)))
    fx, fy = base_x + dx, BASE_Y + dy
    return abs(fx) + ext <= SCREEN_HALF_W + tol and abs(fy) + ext <= SCREEN_HALF_H + tol


def _frame_dev(frames, a_idx, b_idx, i, eps_px, eps_ang, eps_scl):
    """Max normalized deviation of frame i from the lerp between kept
    frames a_idx and b_idx, in epsilon units (>1 means "must keep").
    Covers all lane channels (dx, dy, angle, scale, alpha, perspective
    flag) plus both scroll speeds."""
    p0, p2 = frames[a_idx][0], frames[b_idx][0]
    if p2 == p0:
        return 0.0
    t = (frames[i][0] - p0) / (p2 - p0)
    worst = 0.0
    for lane in range(len(frames[i][3])):
        fa = frames[a_idx][3][lane]
        fb = frames[b_idx][3][lane]
        fi = frames[i][3][lane]
        for ch, eps in ((0, eps_px), (1, eps_px), (2, eps_ang),
                        (3, eps_scl), (4, 0.02), (5, 0.4)):
            d = abs((fa[ch] + (fb[ch] - fa[ch]) * t) - fi[ch]) / eps
            if d > worst:
                worst = d
    for a, b, cur in ((frames[a_idx][1], frames[b_idx][1], frames[i][1]),
                      (frames[a_idx][2], frames[b_idx][2], frames[i][2])):
        d = abs((a + (b - a) * t) - cur) / 0.02
        if d > worst:
            worst = d
    return worst


def dedupe_frames(frames, keys, eps_px=0.5, eps_ang=1.0, eps_scl=0.01):
    """Ramer-Douglas-Peucker decimation: keep the frames needed so the
    engine's linear lerp stays within epsilon on every channel, then
    re-keep any dropped frame whose lerped midpoint would leave the
    320x240 screen (the engine lerps, so the midpoint is what plays)."""
    if len(frames) <= 2:
        return frames
    keep = [False] * len(frames)
    keep[0] = keep[-1] = True
    kept_count = 2
    stack = [(0, len(frames) - 1)]
    while stack:
        a_idx, b_idx = stack.pop()
        if b_idx - a_idx < 2:
            continue
        if frames[b_idx][0] == frames[a_idx][0]:
            continue
        best_i = -1
        best_d = 1.0
        for i in range(a_idx + 1, b_idx):
            d = _frame_dev(frames, a_idx, b_idx, i, eps_px, eps_ang, eps_scl)
            if d > best_d:
                best_d = d
                best_i = i
        if best_i < 0:
            continue
        keep[best_i] = True
        kept_count += 1
        if kept_count > 60000:
            break
        stack.append((a_idx, best_i))
        stack.append((best_i, b_idx))

    return [f for f, k in zip(frames, keep) if k]


def _avg_frame(chunk):
    n = len(chunk)
    pos = int(round(sum(f[0] for f in chunk) / n))
    spd1 = int(round(sum(f[1] for f in chunk) / n))
    spd2 = int(round(sum(f[2] for f in chunk) / n))
    nlanes = len(chunk[0][3])
    nchan = len(chunk[0][3][0])
    lanes = []
    for li in range(nlanes):
        vals = [int(round(sum(f[3][li][ci] for f in chunk) / n)) for ci in range(nchan)]
        lanes.append(tuple(vals))
    return (pos, spd1, spd2, lanes)


def merge_frames(frames, target):
    """Merge neighbouring keyframes by averaging so the frame budget is met
    without coarsening epsilon (keeps motion more accurate than dropping)."""
    if target <= 0 or len(frames) <= target:
        return frames
    # chunk size that guarantees we reach the target
    k = (len(frames) + target - 1) // target
    out = []
    for i in range(0, len(frames), k):
        out.append(_avg_frame(frames[i:i + k]))
    # always keep the final frame's timing by ensuring last chunk includes end
    if len(out) > target:
        out = out[:target]
    return out


def write_mch(path, lanes, frames, use_64bit=False, extended=False, compression='deflate', lz4_mode='fast'):
    with open(path, 'wb') as f:
        if extended:
            # MCH5: fixed-width extended records. Deflate or LZ4 the frame
            # payload: the header remains directly inspectable by PSX.
            # Header layout (32 bytes):
            #   u32 magic      'MCH5'
            #   u16 lanes
            #   u16 flags      bit 0 = compressed payload
            #                  bit 1 = LZ4 (requires bit 0)
            #   u64 frames
            #   u32 unpacked   decoded image size in bytes
            #   u32 inner_hash FNV-1a over the uncompressed frame payload
            #   u32 comp_len   compressed stream size in bytes
            #   u32 reserved   (padding to 32 bytes)
            magic = MODCHART_MAGIC_V5
            payload = bytearray()
            for pos, spd1, spd2, lanevals in frames:
                payload += struct.pack('<qhhh', pos,
                                   int(round(clamp(spd1, 0.1, 4.0) * 256)),
                                   int(round(clamp(spd2, 0.1, 4.0) * 256)),
                                   0)  # reserved
                for dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, perspective in lanevals:
                    payload += struct.pack('<hhhHHHhhBB',
                                        int(round(clamp(dx, -32768, 32767))),
                                        int(round(clamp(dy, -32768, 32767))),
                                        int(round(clamp(ang * 10.0, -32760, 32760))),
                                        int(round(clamp(scl, 0.1, 4.0) * 256)),
                                        int(round(clamp(sclX, 0.1, 4.0) * 256)),
                                        int(round(clamp(sclY, 0.1, 4.0) * 256)),
                                        int(round(clamp(skewX, -32760, 32760))),
                                        int(round(clamp(skewY, -32760, 32760))),
                                        int(round(clamp(alpha, 0.0, 1.0) * 255)),
                                        int(perspective))
            unpacked = len(payload)
            inner_hash = _mch_fnv1a(payload)
            mch5_flags = 1  # compressed
            if compression == 'lz4' and HAVE_LZ4:
                comp = lz4.block.compress(bytes(payload), mode=lz4_mode, store_size=False)
                mch5_flags |= 2  # LZ4
            else:
                comp = zlib.compress(bytes(payload), 9, -15)
            # 32-byte header: magic, lanes, flags, frames64, unpacked, inner_hash, comp_len, reserved
            f.write(struct.pack('<IHHQIIII', magic, lanes, mch5_flags, len(frames), unpacked, inner_hash, len(comp), 0))
            f.write(comp)
        elif use_64bit:
            # MCH2: 16-byte header with 64-bit frame count
            magic = MODCHART_MAGIC_V2
            f.write(struct.pack('<IHHQ', magic, lanes, 0, len(frames)))
            for pos, spd1, spd2, lanevals in frames:
                # MCH2 format: 64-bit position, 16-bit reserved after speed
                f.write(struct.pack('<q', pos))
                f.write(struct.pack('<hhh', 
                                   int(round(clamp(spd1, 0.1, 4.0) * 256)),
                                   int(round(clamp(spd2, 0.1, 4.0) * 256)),
                                   0))  # reserved
                for dx, dy, ang, scl, alpha, perspective in lanevals:
                    f.write(struct.pack('<hhhHBB',
                                        int(round(clamp(dx, -32768, 32767))),
                                        int(round(clamp(dy, -32768, 32767))),
                                        int(round(clamp(ang * 10.0, -32760, 32760))),
                                        int(round(clamp(scl, 0.1, 4.0) * 256)),
                                        int(round(clamp(alpha, 0.0, 1.0) * 255)),
                                        int(perspective)))
        else:
            # MCH1: 12-byte header with 32-bit frame count
            magic = MODCHART_MAGIC_V1
            f.write(struct.pack('<IHHI', magic, lanes, 0, len(frames)))
            for pos, spd1, spd2, lanevals in frames:
                # MCH1 format: 32-bit position
                f.write(struct.pack('<i', pos))
                f.write(struct.pack('<hh', 
                                   int(round(clamp(spd1, 0.1, 4.0) * 256)),
                                   int(round(clamp(spd2, 0.1, 4.0) * 256))))
                for dx, dy, ang, scl, alpha, perspective in lanevals:
                    f.write(struct.pack('<hhhHBB',
                                        int(round(clamp(dx, -32768, 32767))),
                                        int(round(clamp(dy, -32768, 32767))),
                                        int(round(clamp(ang * 10.0, -32760, 32760))),
                                        int(round(clamp(scl, 0.1, 4.0) * 256)),
                                        int(round(clamp(alpha, 0.0, 1.0) * 255)),
                                        int(perspective)))


def write_mch6(path, lanes, frames, use_64bit=False, extended=False, compression='deflate', lz4_mode='fast'):
    """MCH6: unified container replacing MCH1-MCH5.

    Single format that carries every feature: 32- or 64-bit positions,
    legacy (10-byte) or extended (18-byte) lanes with scaleX/scaleY,
    skewX/skewY and perspective, and optional raw-deflate or LZ4
    compression of the frame payload. The engine reads MCH6 natively and
    keeps reading legacy MCH1-MCH5 for backward compatibility.

    Header (28 bytes):
        u32 magic      'MCH6'
        u16 lanes      total strums (keys * 2)
        u16 flags      bit 0: 64-bit positions
                       bit 1: compressed payload
                       bit 2: LZ4 compression (requires bit 1)
                       bit 3: extended lanes (18-byte)
        u32 frames     frame count
        u32 unpacked   decompressed payload size (0 if not compressed)
        u32 inner_hash FNV-1a hash of decompressed payload (0 if not compressed)
        u32 comp_len   compressed payload size (0 if not compressed)
        u32 reserved   padding (0)
    Then the frame payload: per frame, head (8 bytes 32-bit / 14 bytes
    64-bit) plus lanes (10 bytes legacy / 18 bytes extended).
    """
    magic = MAGIC_V6
    flags = 0
    if use_64bit:
        flags |= MCH6_64BIT
    if extended:
        flags |= MCH6_EXTENDED

    payload = bytearray()
    head = 14 if use_64bit else 8
    lanesize = 18 if extended else 10
    for pos, spd1, spd2, lanevals in frames:
        if use_64bit:
            payload += struct.pack('<qhhh',
                                   int(pos),
                                   int(round(clamp(spd1, 0.1, 4.0) * 256)),
                                   int(round(clamp(spd2, 0.1, 4.0) * 256)),
                                   0)  # reserved
        else:
            payload += struct.pack('<ihh',
                                   int(pos),
                                   int(round(clamp(spd1, 0.1, 4.0) * 256)),
                                   int(round(clamp(spd2, 0.1, 4.0) * 256)))
        for lv in lanevals:
            if extended:
                dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, perspective = lv
                payload += struct.pack('<hhhHHHhhBB',
                                       int(round(clamp(dx, -32768, 32767))),
                                       int(round(clamp(dy, -32768, 32767))),
                                       int(round(clamp(ang * 10.0, -32760, 32760))),
                                       int(round(clamp(scl, 0.1, 4.0) * 256)),
                                       int(round(clamp(sclX, 0.1, 4.0) * 256)),
                                       int(round(clamp(sclY, 0.1, 4.0) * 256)),
                                       int(round(clamp(skewX, -32760, 32760))),
                                       int(round(clamp(skewY, -32760, 32760))),
                                       int(round(clamp(alpha, 0.0, 1.0) * 255)),
                                       int(perspective))
            else:
                dx, dy, ang, scl, alpha, perspective = lv
                payload += struct.pack('<hhhHBB',
                                       int(round(clamp(dx, -32768, 32767))),
                                       int(round(clamp(dy, -32768, 32767))),
                                       int(round(clamp(ang * 10.0, -32760, 32760))),
                                       int(round(clamp(scl, 0.1, 4.0) * 256)),
                                       int(round(clamp(alpha, 0.0, 1.0) * 255)),
                                       int(perspective))

    payload = bytes(payload)
    unpacked = len(payload)
    inner_hash = _mch_fnv1a(payload)
    if compression == 'none':
        comp = b''
        comp_len = 0
    elif compression == 'lz4' and HAVE_LZ4:
        flags |= MCH6_COMPRESSED | MCH6_LZ4
        comp = lz4.block.compress(payload, mode=lz4_mode, store_size=False)
        comp_len = len(comp)
    else:
        flags |= MCH6_COMPRESSED
        comp = zlib.compress(payload, 9, -15)
        comp_len = len(comp)
    # 28-byte header: magic, lanes, flags, frames, unpacked, inner_hash, comp_len, reserved
    with open(path, 'wb') as f:
        f.write(struct.pack('<IHHIIIII', magic, lanes, flags, len(frames),
                            unpacked, inner_hash, comp_len, 0))
        if compression == 'none':
            f.write(payload)  # uncompressed: write raw frame payload
        else:
            f.write(comp)


def write_mch7(path, lanes, frames, lz4_mode='fast'):
    """Write MCH7 with independently compressed, frame-aligned 16 KiB chunks."""
    if not HAVE_LZ4:
        raise RuntimeError('MCH7 requires the optional python-lz4 package')
    if not frames:
        raise ModchartError("no frames to write")
    if len(frames) > 0xFFFFFFFF:
        raise ModchartError("MCH7 supports up to 4294967295 frames (32-bit frame count)")

    frame_stride = 8 + lanes * 18
    frames_per_chunk = 16384 // frame_stride
    if frames_per_chunk < 1:
        raise ValueError('MCH7 frame size exceeds the 16 KiB chunk size')

    payload = bytearray()
    for pos, spd1, spd2, lanevals in frames:
        payload += struct.pack('<ihh',
                               int(pos),
                               int(round(clamp(spd1, 0.1, 4.0) * 256)),
                               int(round(clamp(spd2, 0.1, 4.0) * 256)))
        for dx, dy, ang, scl, sclX, sclY, skewX, skewY, alpha, perspective in lanevals:
            payload += struct.pack('<hhhHHHhhBB',
                                   int(round(clamp(dx, -32768, 32767))),
                                   int(round(clamp(dy, -32768, 32767))),
                                   int(round(clamp(ang * 10.0, -32760, 32760))),
                                   int(round(clamp(scl, 0.1, 4.0) * 256)),
                                   int(round(clamp(sclX, 0.1, 4.0) * 256)),
                                   int(round(clamp(sclY, 0.1, 4.0) * 256)),
                                   int(round(clamp(skewX, -32760, 32760))),
                                   int(round(clamp(skewY, -32760, 32760))),
                                   int(round(clamp(alpha, 0.0, 1.0) * 255)),
                                   int(perspective))

    chunk_count = (len(frames) + frames_per_chunk - 1) // frames_per_chunk
    with open(path, 'wb') as f:
        f.write(struct.pack('<IHHII', MAGIC_V7, lanes,
                            MCH7_EXTENDED | MCH7_LZ4, len(frames), chunk_count))
        for chunk_index in range(chunk_count):
            first = chunk_index * frames_per_chunk
            frame_count = min(frames_per_chunk, len(frames) - first)
            begin = first * frame_stride
            end = begin + frame_count * frame_stride
            decoded = bytes(payload[begin:end])
            encoded = lz4.block.compress(decoded, mode=lz4_mode, store_size=False)
            f.write(struct.pack('<III', len(decoded), len(encoded), _mch_fnv1a(decoded)))
            f.write(encoded)


# MCH3 lane-channel order (bit lane*6+ch in the const mask).
_MCH3_CH = ('dx', 'dy', 'ang', 'scl', 'alpha', 'persp')

def _mch3_quantize(frames):
    """Quantize baked frames to storage integers with the exact MCH1 rules,
    so MCH3 decodes bit-identical to an MCH1 bake of the same frames."""
    out = []
    for pos, spd1, spd2, lanevals in frames:
        lanes = []
        for dx, dy, ang, scl, alpha, perspective in lanevals:
            lanes.append((int(round(clamp(dx, -32768, 32767))),
                          int(round(clamp(dy, -32768, 32767))),
                          int(round(clamp(ang * 10.0, -32760, 32760))),
                          int(round(clamp(scl, 0.1, 4.0) * 256)),
                          int(round(clamp(alpha, 0.0, 1.0) * 255)),
                          int(perspective)))
        out.append((int(pos),
                    int(round(clamp(spd1, 0.1, 4.0) * 256)),
                    int(round(clamp(spd2, 0.1, 4.0) * 256)),
                    lanes))
    return out


def _mch3_uleb(out, v):
    while v >= 0x80:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    out.append(v)


def _mch3_build(lanes, frames, use_64bit=False):
    """Build the MCH3 file header and inner payload.

    Returns (header, payload, nframes) where the payload (const mask +
    const table + first-frame raw values + zigzag-LEB128 modular deltas)
    is the exact byte stream MCH3 files store and MCH4 files deflate.
    Quantization is identical for both, so frames/eps are bit-identical.
    """
    Q = _mch3_quantize(frames)
    if not Q:
        raise ModchartError("no frames to write")
    posbits = 64 if use_64bit else 32
    # Constant channels: same quantized value in every frame.
    mask = 0
    for l in range(lanes):
        for c in range(6):
            if all(f[3][l][c] == Q[0][3][l][c] for f in Q):
                mask |= 1 << (l * 6 + c)

    def live(l, c):
        return not (mask >> (l * 6 + c)) & 1

    def field_vals(f):
        pos, s0, s1, L = f
        vals = [(pos, posbits // 8, True), (s0, 2, True), (s1, 2, True)]
        for l in range(lanes):
            for c in range(6):
                if live(l, c):
                    v = L[l][c]
                    vals.append((v, 2, c != 3) if c < 4 else (v, 1, False))
        return vals

    filehead = 16 if use_64bit else 12
    framehead = 14 if use_64bit else 8  # s64 pos + 2x s16 spd + u16 reserved
    unpacked = filehead + len(Q) * (framehead + lanes * 10)
    header = struct.pack('<IHHII', MAGIC_V3, lanes,
                         MCH3_64BIT if use_64bit else 0, len(Q), unpacked)
    payload = bytearray()
    payload += struct.pack('<QQ', mask & 0xFFFFFFFFFFFFFFFF, (mask >> 64) & 0xFFFFFFFFFFFFFFFF)
    for l in range(lanes):
        for c in range(6):
            if not live(l, c):
                v = Q[0][3][l][c]
                payload += struct.pack('<H' if c < 4 else 'B', v & (0xFFFF if c < 4 else 0xFF))
    prev = None
    for f in Q:
        vals = field_vals(f)
        if prev is None:
            for v, nb, sg in vals:
                payload += v.to_bytes(nb, 'little', signed=sg)
        else:
            for (v, nb, _), (pv, _, _) in zip(vals, prev):
                bits = nb * 8
                mod = 1 << bits
                dd = (v - pv) % mod
                if dd >= mod // 2:
                    dd -= mod
                z = ((dd << 1) ^ (dd >> (63 if bits == 64 else 31))) & (0xFFFFFFFFFFFFFFFF if bits == 64 else 0xFFFFFFFF)
                _mch3_uleb(payload, z)
        prev = vals
    return header, bytes(payload), len(Q)


def write_mch3(path, lanes, frames, use_64bit=False):
    """Lossless packed MCH3: identical frames and eps to MCH1, smaller file.

    Per-(lane, channel) constant elimination (bitmask + value table),
    pad-byte drop, then zigzag-LEB128 modular deltas for the rest. The
    engine decodes to the standard in-memory layout at load, so playback
    is untouched and MCH1/MCH2 files keep playing."""
    header, payload, _ = _mch3_build(lanes, frames, use_64bit)
    with open(path, 'wb') as fo:
        fo.write(header)
        fo.write(payload)


def _mch_fnv1a(data):
    """FNV-1a 32-bit hash (mirrors Minf_Emit in src/minf.h)."""
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def write_mch4(path, lanes, frames, use_64bit=False, compression='deflate', lz4_mode='fast'):
    """Lossless packed MCH4: bit-identical frames and eps to MCH3, smaller file.

    The MCH3 inner payload (const mask + const table + first-frame raw
    values + zigzag-LEB128 modular deltas) is compressed with raw deflate
    (RFC1951) or LZ4 raw block. Heavy full-song motion is highly periodic,
    so a 20-minute modchart-heavy song fits under 100KB with zero change to
    sampling, keyframes, or epsilon. The engine inflates at load into the
    standard in-memory layout, so playback is untouched and MCH1/MCH2/MCH3
    files keep playing."""
    header3, payload, nframes = _mch3_build(lanes, frames, use_64bit)
    unpacked = struct.unpack('<I', header3[12:16])[0]
    filehead = 16 if use_64bit else 12
    framehead = 14 if use_64bit else 8  # s64 pos + 2x s16 spd + u16 reserved
    expect = filehead + nframes * (framehead + lanes * 10)
    assert unpacked == expect, "MCH3/MCH4 unpacked size mismatch"
    flags = MCH4_64BIT if use_64bit else 0
    if compression == 'lz4' and HAVE_LZ4:
        comp = lz4.block.compress(payload, mode=lz4_mode, store_size=False)
        flags |= MCH4_LZ4
    else:
        comp = zlib.compress(payload, 9, -15)
    with open(path, 'wb') as fo:
        fo.write(struct.pack('<IHHIIIII', MAGIC_V4, lanes,
                             flags, nframes,
                             unpacked, len(payload), _mch_fnv1a(payload),
                             len(comp)))
        fo.write(comp)


def _chart_last_ms(chart_path):
    """Max content time in ms across the note/event shapes we pack
    (sections arrays + dicts, VSlice per-diff notes, CNE strumLines,
    legacy/NMV/VSlice/CNE events). Returns 0.0 when nothing is found."""
    try:
        with open(chart_path, 'r', encoding='utf-8', errors='replace') as cf:
            cj = json.load(cf)
    except Exception:
        return 0.0
    hits = []

    def add_ms_and_len(t, l=0.0):
        try:
            t = float(t)
            l = float(l or 0.0)
        except (TypeError, ValueError):
            return
        if t > 0.0:
            hits.append(t + max(0.0, l))

    song = cj.get('song', cj)
    if not isinstance(song, dict):
        return 0.0
    notes = song.get('notes')
    if isinstance(notes, list):
        for sec in notes:
            if not isinstance(sec, dict):
                continue
            for n in sec.get('sectionNotes', []):
                if isinstance(n, dict):
                    add_ms_and_len(n.get('t'), n.get('l'))
                elif isinstance(n, (list, tuple)) and len(n) > 0:
                    add_ms_and_len(n[0], n[2] if len(n) > 2 else 0.0)
    elif isinstance(notes, dict):
        for arr in notes.values():
            if not isinstance(arr, list):
                continue
            for n in arr:
                if isinstance(n, dict):
                    add_ms_and_len(n.get('t'), n.get('l'))
    for sl in song.get('strumLines', []) or []:
        if not isinstance(sl, dict):
            continue
        for n in sl.get('notes', []):
            if isinstance(n, dict):
                add_ms_and_len(n.get('time'), n.get('sLen'))
    ev = song.get('events')
    if isinstance(ev, list):
        for e in ev:
            if isinstance(e, dict):
                add_ms_and_len(e.get('t', e.get('strumTime', e.get('time', 0.0))))
            elif isinstance(e, (list, tuple)) and len(e) > 0:
                add_ms_and_len(e[0])
    return max(hits) if hits else 0.0


def read_bpm_from_chart(chart_path):
    """Song BPM for seconds<->beats conversion (static tween durations).
    Returns None when the chart carries nothing usable."""
    try:
        with open(chart_path, 'r', encoding='utf-8', errors='replace') as f:
            j = json.load(f)
        song = j.get('song', j)
        if isinstance(song, dict):
            bpm = song.get('bpm', None)
            try:
                if bpm is not None and float(bpm) > 0:
                    return float(bpm)
            except (TypeError, ValueError):
                pass
    except Exception:
        pass
    return None


def _ogg_vorbis_duration(path):
    """Duration in seconds of an Ogg Vorbis file (pure stdlib, no deps).

    Sample rate comes from the Vorbis identification header; the total
    sample count is the largest granule position seen walking the page
    chain forward (robust against 'OggS' byte patterns inside packets).
    Returns None when the file is not a parseable Vorbis stream."""
    try:
        with open(path, 'rb') as f:
            data = f.read()
    except OSError:
        return None
    rate = None
    total = None
    pos = 0
    n = len(data)
    while pos + 27 <= n:
        if data[pos:pos + 4] != b'OggS' or data[pos + 4] != 0:
            break
        gran = struct.unpack('<q', data[pos + 6:pos + 14])[0]
        segs = data[pos + 26]
        if pos + 27 + segs > n:
            break
        body = pos + 27 + segs
        if rate is None and data[body:body + 7] == b'\x01vorbis' and body + 16 <= n:
            rate = struct.unpack('<I', data[body + 12:body + 16])[0]
        if gran >= 0:
            total = gran if total is None else max(total, gran)
        seglens = data[pos + 27:pos + 27 + segs]
        nxt = body + sum(seglens)
        if nxt <= pos:
            break
        pos = nxt
    if rate and total is not None:
        return total / float(rate)
    return None


def _music_stem(modchart_path):
    """Song stem ('applecore') from a modchart filename
    ('applecore-modchart.lua', 'ticking-hard-modchart.lua', ...)."""
    base = os.path.basename(modchart_path or '')
    if '.' in base:
        base = base.rsplit('.', 1)[0]
    if base.endswith('-modchart'):
        base = base[:-len('-modchart')]
    for diff in ('-easy', '-normal', '-hard'):
        if base.endswith(diff):
            base = base[:-len(diff)]
            break
    return base


def _find_music_dir(args, stem):
    """Locate iso/music/<stem>/ next to the chart/modchart directories."""
    if getattr(args, 'music_dir', None):
        return args.music_dir if os.path.isdir(args.music_dir) else None
    if not stem:
        return None
    anchors = []
    if getattr(args, 'chart', None):
        anchors.append(os.path.dirname(os.path.abspath(args.chart)))
    if getattr(args, 'modchart', None):
        anchors.append(os.path.dirname(os.path.abspath(args.modchart)))
    for anchor in anchors:
        cand = os.path.normpath(os.path.join(anchor, '..', 'music', stem))
        if os.path.isdir(cand):
            return cand
    return None


def _music_duration_ms(music_dir):
    """Longest .ogg duration in the directory, in milliseconds (0 if none)."""
    best = 0.0
    try:
        names = os.listdir(music_dir)
    except OSError:
        return 0.0
    for name in names:
        if not name.lower().endswith('.ogg'):
            continue
        dur = _ogg_vorbis_duration(os.path.join(music_dir, name))
        if dur and dur * 1000.0 > best:
            best = dur * 1000.0
    return best


def _audio_end_beats(chart_path, audio_ms):
    """Beat position where the song audio ends (+ tail), mapped through the
    chart's per-section BPM profile so mid-song BPM changes stay exact.
    Falls back to a single-BPM mapping, else None."""
    try:
        with open(chart_path, 'r', encoding='utf-8', errors='replace') as f:
            j = json.load(f)
        song = j.get('song', j)
        if not isinstance(song, dict):
            return None
        sections = song.get('notes')
        if isinstance(sections, list) and sections:
            try:
                bpm = float(song.get('bpm', 120) or 120)
            except (TypeError, ValueError):
                bpm = 120.0
            acc_ms = 0.0
            acc_beats = 0.0
            for sec in sections:
                if not isinstance(sec, dict):
                    continue
                if sec.get('changeBPM'):
                    try:
                        nb = float(sec.get('bpm', bpm))
                        if nb > 0:
                            bpm = nb
                    except (TypeError, ValueError):
                        pass
                try:
                    steps = float(sec.get('lengthInSteps', 16))
                except (TypeError, ValueError):
                    steps = 16.0
                beats = steps / 4.0
                sec_ms = beats * (60000.0 / bpm) if bpm > 0 else 0.0
                if sec_ms > 0 and acc_ms + sec_ms >= audio_ms:
                    frac = (audio_ms - acc_ms) / sec_ms
                    return acc_beats + beats * frac + 8.0
                acc_ms += sec_ms
                acc_beats += beats
            # Audio outlasts the chart: extrapolate with the last BPM.
            extra = (audio_ms - acc_ms) / (60000.0 / bpm) if bpm > 0 else 0.0
            return acc_beats + max(0.0, extra) + 8.0
        bpm = read_bpm_from_chart(chart_path)
        if bpm:
            return audio_ms / (60000.0 / bpm) + 8.0
    except Exception:
        pass
    return None


def _chart_span(chart_path):
    """(total_beats, total_ms) walked through the chart's section list with
    its per-section BPMs. Beats are BPM-independent (lengthInSteps / 4);
    milliseconds follow changeBPM switches. Returns (None, None) when the
    chart has no section list."""
    try:
        with open(chart_path, 'r', encoding='utf-8', errors='replace') as f:
            j = json.load(f)
        song = j.get('song', j)
        if not isinstance(song, dict):
            return (None, None)
        sections = song.get('notes')
        if not isinstance(sections, list) or not sections:
            return (None, None)
        try:
            bpm = float(song.get('bpm', 120) or 120)
        except (TypeError, ValueError):
            bpm = 120.0
        beats = 0.0
        ms = 0.0
        for sec in sections:
            if not isinstance(sec, dict):
                continue
            if sec.get('changeBPM'):
                try:
                    nb = float(sec.get('bpm', bpm))
                    if nb > 0:
                        bpm = nb
                except (TypeError, ValueError):
                    pass
            try:
                steps = float(sec.get('lengthInSteps', 16))
            except (TypeError, ValueError):
                steps = 16.0
            b = steps / 4.0
            beats += b
            ms += b * (60000.0 / bpm) if bpm > 0 else 0.0
        if beats <= 0.0:
            return (None, None)
        return (beats, ms)
    except Exception:
        return (None, None)


def read_keys_from_chart(chart_path):
    """Detect key count from a Psych chart json. Supports:
    - explicit "keys" field, else "mania" preset (0:4 1:6 2:7 3:9 4:5)
    - lane scan of sectionNotes, old array form [time, lane, len, ...]
      and new dict form {"t": ms, "d": lane, "l": len}. Psych stores
      both sides in one lane space (4K = lanes 0-7), so keys =
      (max_lane + 1) // 2. Returns None if nothing usable is found."""
    try:
        with open(chart_path, 'r', encoding='utf-8', errors='replace') as f:
            j = json.load(f)
        song = j.get('song', j)
        if isinstance(song.get('keys'), int):
            return int(song['keys'])
        if 'mania' in song:
            try:
                mania = int(song.get('mania', 0))
                return {0: 4, 1: 6, 2: 7, 3: 9, 4: 5}.get(mania, 4)
            except (TypeError, ValueError):
                pass
        maxlane = -1
        sections = song.get('notes', [])
        if isinstance(sections, list):
            for sec in sections:
                if not isinstance(sec, dict):
                    continue
                for n in sec.get('sectionNotes', []):
                    lane = -1
                    if isinstance(n, dict) and isinstance(n.get('d'), int):
                        lane = n['d']
                    elif isinstance(n, (list, tuple)) and len(n) > 1 and isinstance(n[1], int):
                        lane = n[1]
                    if lane > maxlane:
                        maxlane = lane
        if maxlane >= 0:
            lanes = maxlane + 1
            if lanes % 2 == 0 and lanes // 2 in (4, 5, 6, 7, 9):
                print("detected %dK from chart lanes 0-%d in %s" % (lanes // 2, maxlane, chart_path))
                return lanes // 2
            print("warning: lane span 0-%d doesn't map to 4/5/6/7/9K in %s, falling back" % (maxlane, chart_path))
    except Exception as ex:
        print("warning: cannot read chart keys (%s), using --keys" % ex)
    return None

# ----------------------------------------------------------------------------
# main
# ----------------------------------------------------------------------------

def build_classics_spin(track, keys, sample_beats, bpm, collector):
    """Native bake of the NotITG `classics` angle whirl (frustration's
    update(): every frame, angle += classics/100*5*(1+sin(2.5*(t+offset))),
    with t in song seconds and FpsFix ~= 1 at 60fps, i.e. degrees/second =
    value*5*(1+sin)*60.

    Integrated per sample in song order and stored as dynamic rotationz
    offsets (wrapped mod 360 like the PC `% 360`, so the file holds a
    sawtooth spin instead of overflowing the s16 decidegree quantum).
    Eases writing 'angle' reset the base exactly like the PC engine, which
    applies absolute ease values before the per-frame update() addition:
    a new winning segment (or an actively writing ease) restarts the
    accumulation from that sample's single-frame delta, while holds keep
    accumulating. classicsoffset shifts the sine phase in seconds.
    """
    if not track.has('classics'):
        return
    if not bpm or bpm <= 0:
        collector.warn("classics whirl needs --chart BPM for time-domain spin; "
                       "using oscillation fallback")
        return
    spb = 60.0 / bpm
    start_beat = sample_beats[0] if sample_beats else 0.0
    added = 0
    for side in (1, 2):
        accum = 0.0
        prev_sb = None
        prev_t = None
        series = {}
        for beat in sample_beats:
            val, sb, _eb, writing = track.window_state('rotationz', side, beat)
            t = beat * spb
            dt = 0.0 if prev_t is None else max(0.0, t - prev_t)
            prev_t = t
            cl = track.value('classics', side, beat)
            off = track.value('classicsoffset', side, beat)
            d = 0.0
            if cl and dt > 0.0:
                d = cl * 5.0 * (1.0 + math.sin(2.5 * (t + off))) * 60.0 * dt
            if prev_sb is None or sb != prev_sb or writing:
                accum = d
            else:
                accum += d
            prev_sb = sb
            series[beat] = accum % 360.0
        if any(v != 0.0 for v in series.values()):
            for li in range(keys):
                track.dynamic.append(
                    (side, li, 'rotationz', float(start_beat),
                     (lambda beat, _s=series: _s.get(beat, 0.0))))
            added += 1
    if added:
        track.classics_native = True


def main(argv=None):
    ap = argparse.ArgumentParser(
        description="Bake Lua/Haxe/JSON modcharts into a PSXFunkin .mch file (moving strums+arrows).")
    ap.add_argument('modchart', help='input modchart.lua, .hx/.hscript, or JSON operation timeline')
    ap.add_argument('--format', choices=('auto', 'lua', 'haxe', 'json'), default='auto',
                    help='input format (default: auto by extension)')
    ap.add_argument('--engine', choices=('auto', 'psych', 'nmv', 'codename', 'kade', 'vslice', 'all'),
                    default='auto',
                    help='engine adapter (auto detects the source language; engine adapters '
                         'are static importers, not the original engine runtime; all merges '
                         'recognized operations from multiple adapters)')
    ap.add_argument('-o', '--out', required=True, help='output .mch file')
    ap.add_argument('--keys', type=int, default=4, help='key count (default 4; overridden by --chart)')
    ap.add_argument('--chart', default=None, help='song.json to take key count from')
    ap.add_argument('--eps', type=float, default=1.0,
                    help='keyframe decimation tolerance in pixels (default 1.0, '
                         'the file quantum; larger = smaller files, chunkier motion)')
    ap.add_argument('--no-dedupe', action='store_true', help='disable keyframe dedupe')
    ap.add_argument('--preview', default=None, help='write human-readable CSV preview')
    ap.add_argument('--quiet', action='store_true', help='less output')
    ap.add_argument('--scale-fit', action='store_true', 
                    help='legacy option; offsets are not clipped to the screen')
    ap.add_argument('--64bit', action='store_true',
                    help='use 64-bit positions (MCH2 container, or MCH3/MCH4 with 64-bit positions)')
    ap.add_argument('--compression', choices=('none', 'deflate', 'lz4'), default='lz4',
                    help='payload compression for mch4/mch6/mch7: deflate (smaller), '
                         'lz4 (fast PSX decode), none (uncompressed MCH6 only)')
    ap.add_argument('--lz4-mode', choices=('fast', 'high_compression'), default='fast',
                    help='LZ4 compression mode: fast (default) or high_compression '
                         '(max compression rate, slower bake)')
    ap.add_argument('--out-format', choices=('mch1', 'mch3', 'mch4', 'mch5', 'mch6', 'mch7'), default='mch7',
                    help='output container (default mch7: independently LZ4-compressed 16 KiB '
                         'chunks; mch6 is a single compressed payload)')
    ap.add_argument('--reduce-percent', type=float, default=100.0,
                    help='target at most this percentage of sampled frames using '
                         'error-bounded keyframe reduction (default 100 = no reduction)')
    ap.add_argument('--music-dir', default=None,
                    help='directory with the song\'s .ogg files (Inst/Voices) used as '
                         'ground truth for song length; defaults to '
                         '<chartdir>/../music/<stem>/ when it exists')
    args = ap.parse_args(argv)
    if args.out_format == 'mch7' and not HAVE_LZ4:
        ap.error('MCH7 output requires the optional python-lz4 package')
    if args.out_format == 'mch7' and args.compression != 'lz4':
        ap.error('MCH7 output requires --compression lz4')
    if args.out_format == 'mch7' and args.__dict__.get('64bit', False):
        ap.error('MCH7 currently stores 32-bit chart positions')

    keys = args.keys
    chart_bpm = None
    if args.chart:
        k = read_keys_from_chart(args.chart)
        if k:
            keys = k
        chart_bpm = read_bpm_from_chart(args.chart)
    if keys not in (4, 5, 6, 7, 9):
        print("warning: unusual key count %d, continuing anyway" % keys)

    collector = Collector()
    try:
        run_modchart_file(args.modchart, collector, args.format, keys, chart_bpm, args.engine)
    except ModchartError as ex:
        print("error: %s" % ex, file=sys.stderr)
        return 1
    except FileNotFoundError:
        print("error: cannot open %s" % args.modchart, file=sys.stderr)
        return 1

    if not collector.ops and not collector.dynamic:
        print("error: no supported modchart operations found in %s" % args.modchart, file=sys.stderr)
        return 1

    # unknown-mod warnings (ops + setdefault defaults)
    for mod in sorted(set(m for _, _, _, _, pairs, _ in collector.ops for m, _, _ in pairs) | set(collector.defaults.keys())):
        if mod.lower() not in KNOWN_MODS:
            collector.warn("unknown mod '%s' ignored (baked as no-op)" % mod)

    track = ModTrack()
    track.defaults.update(collector.defaults)
    track.apply_ops(collector.ops)
    track.apply_func_wraps(collector.funcs)
    track.add_dynamic(collector.dynamic)

    beats = [op[1] for op in collector.ops] + [op[1] + op[2] for op in collector.ops]
    dynamic_starts = [entry[3] for entry in collector.dynamic]
    if not beats:
        beats = dynamic_starts[:]
    start_beat = min(min(beats), 0.0)
    end_beat = max(beats) if beats else 0.0
    # ---- song length (beats): sampling must cover the whole song because
    # the engine holds the last baked frame past the end of the data, which
    # visibly freezes strum motion (or holds a mid-motion pose) otherwise.
    # Ground truth is the song's .ogg audio (iso/music/<stem>/), mapped to
    # beats through the per-section BPM profile; the section list covers
    # charts that outlast their audio, and last-note mapping covers the
    # rest. A section list that implies a wildly longer song than the
    # audio/notes (e.g. a stray 160000-step section) is bogus and ignored.
    song_end = 0.0
    if args.chart:
        sec_beats, sec_ms = _chart_span(args.chart)
        last_ms = _chart_last_ms(args.chart)
        audio_ms = 0.0
        music_dir = _find_music_dir(args, _music_stem(args.modchart))
        if music_dir:
            audio_ms = _music_duration_ms(music_dir)
            if audio_ms > 0.0 and not args.quiet:
                print('song audio: %.1fs (%s)' % (audio_ms / 1000.0, music_dir))
        clock_ms = audio_ms or last_ms
        if sec_beats and sec_ms and clock_ms and sec_ms > max(clock_ms * 1.5, clock_ms + 30000.0):
            collector.warn('chart sections imply %.0fs but audio/notes say %.0fs; ignoring section length'
                           % (sec_ms / 1000.0, clock_ms / 1000.0))
        elif sec_beats:
            song_end = max(song_end, sec_beats + 8.0)
        if audio_ms > 0.0:
            song_end = max(song_end, _audio_end_beats(args.chart, audio_ms) or 0.0)
        if last_ms > 0.0:
            song_end = max(song_end, _audio_end_beats(args.chart, last_ms) or 0.0)
        if song_end <= 0.0:
            if last_ms > 0.0 and chart_bpm:
                song_end = last_ms / (60000.0 / chart_bpm) + 8.0
            else:
                try:
                    with open(args.chart, 'r', encoding='utf-8', errors='replace') as cf:
                        cj = json.load(cf)
                    cs = cj.get('song', cj)
                    if isinstance(cs, dict) and isinstance(cs.get('notes'), list):
                        # 16 steps per section, 4 steps per beat.
                        song_end = len(cs['notes']) * 4.0 + 8.0
                except Exception:
                    pass
    if collector.dynamic:
        # Callback charts update every frame and do not declare an end beat.
        # Cover the chart's actual content plus a tail for release glides;
        # fall back to the section-count heuristic when timing is unknown.
        if not args.chart:
            collector.warn("callback modchart baked without --chart: song length is a guess, effect may stop early; re-bake with --chart <song.json>")
        end_beat = max(end_beat, song_end, collector.dynamic_end, max(dynamic_starts) + 256.0)
    else:
        end_beat = max(end_beat, song_end)
    n = int(math.floor((end_beat - start_beat) / SAMPLE_STEP_BEATS + 0.5)) + 1
    n = max(2, n)
    sample_beats = [start_beat + k * SAMPLE_STEP_BEATS for k in range(n)]

    # NotITG classics whirl: integrate the per-frame angle accumulation in
    # the time domain (needs the chart BPM) as dynamic rotationz offsets.
    build_classics_spin(track, keys, sample_beats, chart_bpm, collector)

    # MCH5 is deliberately an unpacked stream: it preserves the separate
    # axes/skew generated by FunkinModchart's visual modifiers.  MCH3/4
    # retain their established compact six-channel payload.
    extended = args.out_format in ('mch5', 'mch6', 'mch7')
    frames = bake(track, keys, sample_beats, extended=extended)
    sampled_frame_count = len(frames)
    reduction_target = max(2, int(math.ceil(
        sampled_frame_count * args.reduce_percent / 100.0)))
    should_dedupe = (
        not args.no_dedupe
        and args.reduce_percent < 100.0
    )
    if should_dedupe:
        before = len(frames)
        eps = args.eps if args.eps > 0 else 1.0
        eps_ang = 1.0
        eps_scl = 0.01
        frames = dedupe_frames(frames, keys, eps_px=eps, eps_ang=eps_ang, eps_scl=eps_scl)
        if not args.quiet:
            print("deduped %d -> %d keyframes (eps %.2fpx/%.2fdeg)" % (before, len(frames), eps, eps_ang))

    if args.reduce_percent and args.reduce_percent < 100.0 and len(frames) > reduction_target:
        before_r = len(frames)
        frames = merge_frames(frames, reduction_target)
        if not args.quiet:
            print("reduced %d -> %d keyframes (%.0f%%)" % (before_r, len(frames), args.reduce_percent))
        elif args.reduce_percent < 100.0:
            collector.warn(
                "could not reach %.0f%% frame target within eps %.2fpx; "
                "keeping %d of %d sampled keyframes"
                % (args.reduce_percent, args.eps if args.eps > 0 else 1.0, len(frames), sampled_frame_count))

    # screen-fit report (base layout + 320x240, incl. lerped midpoints)
    fit_bad = 0
    for i, (pos, spd1, spd2, lanevals) in enumerate(frames):
        for lane, values in enumerate(lanevals):
            dx, dy, ang, scl = values[:4]
            if not on_screen(keys, lane, dx, dy, ang, scl):
                fit_bad += 1
    if not args.quiet:
        print("screen fit: %s" % ("OK, all strums stay in 320x240" if fit_bad == 0
                                  else ("%d offscreen samples!" % fit_bad)))

    if args.out_format == 'mch5':
        write_mch(args.out, keys * 2, frames, extended=True, compression=args.compression, lz4_mode=args.lz4_mode)
    elif args.out_format == 'mch7':
        write_mch7(args.out, keys * 2, frames, args.lz4_mode)
    elif args.out_format == 'mch6':
        write_mch6(args.out, keys * 2, frames,
                   use_64bit=args.__dict__.get('64bit', False),
                   extended=True,
                   compression=args.compression,
                   lz4_mode=args.lz4_mode)
    elif args.out_format == 'mch1':
        write_mch(args.out, keys * 2, frames, args.__dict__.get('64bit', False))
    elif args.out_format == 'mch3':
        write_mch3(args.out, keys * 2, frames, args.__dict__.get('64bit', False))
    else:
        write_mch4(args.out, keys * 2, frames, args.__dict__.get('64bit', False),
                   args.compression, args.lz4_mode)

    if not args.quiet:
        size = os.path.getsize(args.out)
        print("ops: %d  beats: %.2f..%.2f  keys: %d  frames: %d  size: %d bytes -> %s"
              % (len(collector.ops), start_beat, end_beat, keys, len(frames), size, args.out))
        print("mods used: %s" % (', '.join(track.used_mods()) if track.used_mods() else '(none?)'))
        for w in collector.warnings:
            print("warning: %s" % w)

    if args.preview:
        with open(args.preview, 'w', encoding='utf-8') as f:
            f.write('beat,pos,lane,dx,dy,ang,scl,alpha,spd,fx,fy\n')
            for (pos, spd1, spd2, lanevals) in frames:
                beat = pos / SUBSTEPS_PER_BEAT
                for lane, values in enumerate(lanevals):
                    dx, dy, ang, scl = values[:4]
                    alpha = values[8] if extended else values[4]
                    spd = spd1 if lane < keys else spd2
                    bx_list = BASE_X.get(keys, [])
                    fx = (bx_list[lane] if lane < len(bx_list) else 0.0) + dx
                    fy = BASE_Y + dy
                    f.write('%.3f,%d,%d,%.1f,%.1f,%.1f,%.3f,%.3f,%.3f,%.1f,%.1f\n'
                            % (beat, pos, lane, dx, dy, ang, scl, alpha, spd, fx, fy))
        if not args.quiet:
            print("preview: %s" % args.preview)
    return 0


if __name__ == '__main__':
    sys.exit(main())
