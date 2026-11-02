#!/usr/bin/env python3
"""Generate C stage files from stage assets (json, hx, hxs, lua, manifest formats).

Two output formats:
  legacy : weekN.c style (WeekN_Load/WeekN_DrawBG, overlay EXE packing)
  omni   : Omniplasm src/stage style (Back_X struct, per-layer DrawBG/MD/FG/HUD,
           ARC loading) including Week4-style animated actors when items carry
           'frames'/'animations' (CharFrame + Animation + SetFrame/Draw helpers
           driven through an Animatable).
"""

import os
import sys
import json
import re
import struct
import argparse
from collections import Counter

try:
    sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', '..', '..', 'PSXFunkin-CharacterMaker-main', 'PSXFunkin-CharacterMaker-main', 'src'))
    from generate_stage_ch import parse_all_stages, StageFileGenerator
    HAVE_LEGACY = True
except Exception:
    HAVE_LEGACY = False


# Max PSX stage element draw width. TIM art stays small; the draw may
# upscale to this width with height scaled proportionally to the width.
STAGE_DST_MAX_W = 640


def parse_lua_file(filepath):
    """Parse Lua stage file - converts to JSON-like structure."""
    with open(filepath, 'r', encoding='utf-8') as f:
        lua_content = f.read()

    data = {}
    items = []

    # Parse makeLuaSprite / makeAnimatedLuaSprite calls
    sprite_pattern = r"(?:makeLuaSprite|makeAnimatedLuaSprite)\s*\(\s*['\"]([^'\"]+)['\"](?:\s*,\s*['\"]([^'\"]+)['\"])?(?:\s*,\s*(-?[\d.]+)\s*,\s*(-?[\d.]+))?"
    for order, match in enumerate(re.finditer(sprite_pattern, lua_content)):
        name, image, x, y = match.groups()
        if not image:
            continue
        items.append({
            'name': name,
            'image': image,
            'position': [float(x or 0), float(y or 0)],
            'scroll': [1.0, 1.0],
            'layer': 'bg',
            'order': order,
            'animated': 'makeAnimatedLuaSprite' in match.group(0)
        })

    # Parse scale objects
    for item in items:
        name = re.escape(item['name'])
        scale = re.search(r"scaleObject\s*\(\s*['\"]" + name + r"['\"]\s*,\s*([\d.]+)\s*,\s*([\d.]+)", lua_content)
        if scale:
            item['scale'] = [float(scale.group(1)), float(scale.group(2))]
        scroll = re.search(r"setScrollFactor\s*\(\s*['\"]" + name + r"['\"]\s*,\s*(-?[\d.]+)\s*,\s*(-?[\d.]+)", lua_content)
        if scroll:
            item['scroll'] = [float(scroll.group(1)), float(scroll.group(2))]
        for axis in ('x', 'y'):
            prop = re.search(r"setProperty\s*\(\s*['\"]" + name + r"\." + axis + r"['\"]\s*,\s*[^\n]*?([+-])\s*([\d.]+)", lua_content)
            if prop:
                item['position'][0 if axis == 'x' else 1] += (1 if prop.group(1) == '+' else -1) * float(prop.group(2))
        hud = re.search(r"setObjectCamera\s*\(\s*['\"]" + name + r"['\"]\s*,\s*['\"](camHUD|camOther)['\"]", lua_content)
        if hud:
            item['layer'] = 'hud'

    if items:
        data['items'] = items

    # Extract stage properties
    image_match = re.search(r'image\s*=\s*["\']([^"\']+)["\']', lua_content)
    if image_match:
        data["image"] = image_match.group(1)

    scale_match = re.search(r'scale\s*=\s*([\d.]+)', lua_content)
    if scale_match:
        data["scale"] = float(scale_match.group(1))

    position_match = re.search(r'position\s*=\s*\{([^}]+)\}', lua_content)
    if position_match:
        positions = [float(x.strip()) for x in position_match.group(1).split(',')]
        if len(positions) > 1:
            data["position"] = positions
        elif len(positions) == 1:
            data["position"] = [positions[0], 0]
        else:
            data["position"] = [0, 0]

    # Parse table-style items
    item_pattern = r'\{[^}]*name\s*=\s*["\']([^"\']+)["\'][^}]*\}'
    for match in re.finditer(item_pattern, lua_content):
        item_name = match.group(1)
        item_data = {"name": item_name}

        item_image = re.search(r'image\s*=\s*["\']([^"\']+)["\']', match.group(0))
        if item_image:
            item_data["image"] = item_image.group(1)

        item_scale = re.search(r'scale\s*=\s*([\d.]+)', match.group(0))
        if item_scale:
            item_data["scale"] = float(item_scale.group(1))

        item_pos = re.search(r'position\s*=\s*\{([^}]+)\}', match.group(0))
        if item_pos:
            positions = [float(x.strip()) for x in item_pos.group(1).split(',')]
            item_data["position"] = positions if len(positions) > 1 else [positions[0], 0]

        item_layer = re.search(r'layer\s*=\s*["\']([^"\']+)["\']', match.group(0))
        if item_layer:
            item_data["layer"] = item_layer.group(1)

        items.append(item_data)

    if items:
        data["items"] = items

    return data


def parse_hx_file(filepath):
    """Parse HX (Haxe) format stage data."""
    with open(filepath, 'r', encoding='utf-8') as f:
        hx_content = f.read()

    items = []

    def _eval_expr(s):
        s = s.strip()
        try:
            return float(s)
        except:
            pass
        try:
            return float(eval(s, {"__builtins__": {}}, {}))
        except:
            return 0.0

    pattern = r"new\s+BGSprite\s*\(\s*['\"]([^'\"]+)['\"]\s*,\s*([^,\n]+)\s*,\s*([^,\n]+)(?:\s*,\s*([^,\n]+)\s*,\s*([^,\n]+))?"
    for index, match in enumerate(re.finditer(pattern, hx_content)):
        image, x, y, sx, sy = match.groups()
        items.append({
            'name': os.path.basename(image).replace(' ', '_') or f'element_{index}',
            'image': image,
            'position': [_eval_expr(x), _eval_expr(y)],
            'scroll': [_eval_expr(sx) if sx else 1.0, _eval_expr(sy) if sy else 1.0],
            'layer': 'bg',
            'order': index
        })

    # Try to extract basic properties
    data = {}
    image_match = re.search(r'image\s*[:=]\s*["\']([^"\']+)["\']', hx_content)
    if image_match:
        data["image"] = image_match.group(1)

    scale_match = re.search(r'scale\s*[:=]\s*([\d.]+)', hx_content)
    if scale_match:
        data["scale"] = float(scale_match.group(1))

    return data, items


def parse_hxs_file(filepath):
    """Parse HXS (Haxe Serialize) format stage data."""
    with open(filepath, 'r', encoding='utf-8') as f:
        hxs_content = f.read()

    data = {}

    image_match = re.search(r'image["\']?\s*[:=]\s*["\']([^"\']+)["\']', hxs_content)
    if image_match:
        data["image"] = image_match.group(1)

    scale_match = re.search(r'scale["\']?\s*[:=]\s*([\d.]+)', hxs_content)
    if scale_match:
        data["scale"] = float(scale_match.group(1))

    return data


def parse_json_file(filepath):
    """Parse JSON stage file."""
    with open(filepath, 'r', encoding='utf-8') as f:
        return json.load(f)


def find_stage_files(folder):
    """Find all stage files (json, hx, hxs, lua, manifest) in a folder."""
    stage_files = {
        'json': None,
        'hx': None,
        'hxs': None,
        'lua': None,
        'manifest': None
    }

    for filename in os.listdir(folder):
        filepath = os.path.join(folder, filename)
        if not os.path.isfile(filepath):
            continue

        lower = filename.lower()
        if lower.endswith('.json'):
            stage_files['json'] = filepath
        elif lower.endswith('.hx'):
            stage_files['hx'] = filepath
        elif lower.endswith('.hxs'):
            stage_files['hxs'] = filepath
        elif lower.endswith('.lua'):
            stage_files['lua'] = filepath
        elif lower.endswith('.txt') or lower.endswith('.manifest'):
            stage_files['manifest'] = filepath

    return stage_files


def parse_manifest_file(filepath):
    """Parse PSXFunkin export manifest format.
    
    Format: image_name | alias | scale=VALUE | rect=[x, y, w, h] | pos=[x, y] | vram=[vx, vy, ow, oh, ???] | source=PATH
    Also supports [actN] sections to group items by act.
    """
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    items = []
    current_act = None

    # Parse each line: image | alias | scale=VALUE | rect=[x, y, w, h] | pos=[x, y] | vram=[vx, vy, ow, oh, ???] | source=PATH
    # [actN] headers switch the act for the lines that follow them.
    line_pattern = r'^(.+?)\s*\|\s*(.+?)\s*\|\s*scale=([\d.]+)\s*\|\s*rect=\[([^\]]+)\]\s*\|\s*pos=\[([^\]]+)\]\s*\|\s*vram=\[([^\]]+)\]\s*\|\s*source=(.+)$'

    for line in content.split('\n'):
        s = line.strip()
        if not s:
            continue
        mact = re.match(r'\[act(\d+)\]', s, re.I)
        if mact:
            current_act = f"act{mact.group(1)}"
            continue
        if s.startswith('['):
            continue

        m = re.match(line_pattern, s)
        if m:
            image_name = m.group(1).strip()
            alias = m.group(2).strip()
            scale = float(m.group(3))
            rect = [int(x.strip()) for x in m.group(4).split(',')]
            pos = [int(x.strip()) for x in m.group(5).split(',')]
            vram = [int(x.strip()) for x in m.group(6).split(',')]
            source = m.group(7).strip()
            
            # Determine layer from source path or alias
            layer = 'bg'
            if 'bg' in source.lower() or alias.lower() == 'bg':
                layer = 'bg'
            elif 'fg' in source.lower() or alias.lower() == 'fg':
                layer = 'fg'
            elif 'md' in source.lower():
                layer = 'md'
            elif 'hud' in source.lower():
                layer = 'hud'
            
            item = {
                'name': alias,
                'image': image_name,
                'rect': rect,       # crop inside the packed sheet (TIM px)
                'src': rect,        # alias kept for the static emitter
                'pos': pos,         # pack offset (NOT a stage position)
                'position': pos,    # replaced by hx merge when matched
                'pack_scale': scale,  # art->TIM shrink; metadata only
                'scale': [scale, scale],
                'scroll': [1.0, 1.0],
                'layer': layer,
                'act': current_act,
                'source': source,
                'flip_x': False,
                'animations': [],
            }
            
            # Extract VRAM position (first two values are vram, next two are clut)
            if len(vram) >= 4:
                item['vram_position'] = vram[:2]
                item['clut_position'] = vram[2:4]
            
            items.append(item)

    return {'items': items, 'image': None, 'scale': 1.0, 'position': [0, 0], 'scroll': [1, 1]}


def _eval_num(s):
    """Safe float eval for hx arithmetic like '-730 - 275'. 0.0 if not numeric."""
    s = (s or '').strip()
    try:
        return float(s)
    except (TypeError, ValueError):
        pass
    if not s or not re.fullmatch(r'[\d\s\.\+\-\*/\(\)]+', s):
        return 0.0
    try:
        return float(eval(s, {"__builtins__": {}}, {}))
    except Exception:
        return 0.0


def _oncreate_body(hx_content):
    """Body of function onCreate() (brace-balanced).

    Follow-up props (scale/alpha/...) and x/y adjustments must only come
    from onCreate: onEvent bodies reuse the same syntax for runtime state
    (e.g. act2IntroGF.alpha = 1, act4Intro.scale.set(0.01)) which must not
    leak into initial placements.
    """
    m = re.search(r'function\s+onCreate\s*\(\)\s*\{', hx_content)
    if not m:
        return hx_content
    i = m.end()
    depth = 1
    in_str = None
    while i < len(hx_content) and depth > 0:
        c = hx_content[i]
        if in_str:
            if c == '\\':
                i += 1
            elif c == in_str:
                in_str = None
        elif c in ('"', "'"):
            in_str = c
        elif c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
        i += 1
    return hx_content[m.end():i - 1]


def parse_hx_placements(hx_content):
    """BGSprite placements from stars.hx: var -> placement dict.

    Captures the constructor (image, x, y, scroll) plus follow-up props:
    scale.set (FNF display scale -> dst multiplier), scrollFactor.set
    (scroll override), cameras (camOther/camHUD -> hud layer),
    screenCenter (centered flag), flipX, alpha (0..1 -> blend opacity),
    visible flags, post-construction x/y adjustments, FlxBackdrop layers
    and `new Character` cameos (kind='character', no TIMs to pack).
    Everything is read from the onCreate() body only: onEvent bodies reuse
    the same syntax for runtime state which must not leak into placements.
    """
    body = _oncreate_body(hx_content)
    out = {}
    ctor = re.compile(
        r"(\w+)\s*=\s*new\s+BGSprite\s*\(\s*['\"]([^'\"]+)['\"]"
        r"\s*,\s*([^,]+?)\s*,\s*([^,]+?)\s*,\s*([^,]+?)\s*,\s*([^,\)\]]+?)"
        r"(?:\s*,\s*(\[[^\]]*\]))?\s*\)")
    for m in ctor.finditer(body):
        var, image, x, y, sx, sy, anims = m.groups()
        anim_list = []
        if anims:
            anim_list = re.findall(r"['\"]([^'\"]+)['\"]", anims)
        out[var] = {
            'var': var,
            'image': image,
            'x': _eval_num(x), 'y': _eval_num(y),
            'scroll': [_eval_num(sx), _eval_num(sy)],
            'anims': anim_list,
            'hud': False,
            'scale': [1.0, 1.0],
            'scroll_override': None,
            'centered': False,
            'flip_x': False,
            'alpha': None,
            'visible': True,
            'adjust': [],
            'kind': 'sprite',
        }
    # Scrolling backdrops (ctor carries no x/y; those come from assigns).
    for m in re.finditer(
            r"(\w+)\s*=\s*new\s+FlxBackdrop\s*\(\s*Paths\.image\s*\(\s*['\"]([^'\"]+)['\"]\s*\)"
            r"([^;]*);", body):
        var, image, rest = m.groups()
        if var in out:
            continue
        entry = {
            'var': var,
            'image': image,
            'x': 0.0, 'y': 0.0,
            'scroll': [1.0, 1.0],
            'anims': [],
            'hud': False,
            'scale': [1.0, 1.0],
            'scroll_override': None,
            'centered': False,
            'flip_x': False,
            'alpha': None,
            'visible': True,
            'adjust': [],
            'kind': 'backdrop',
            'velocity': None,
        }
        vel = re.search(r'velocity\.set\(\s*([^,]+?)\s*,\s*([^\)]+?)\)', rest)
        if vel:
            try:
                entry['velocity'] = [float(vel.group(1)), float(vel.group(2))]
            except ValueError:
                pass
        out[var] = entry
    # Character cameos (engine-owned characters, no stage TIMs to pack).
    for m in re.finditer(
            r"(\w+)\s*=\s*new\s+Character\s*\(\s*([^,]+?)\s*,\s*([^,]+?)\s*,\s*['\"]([^'\"]+)['\"]\s*\)",
            body):
        var = m.group(1)
        if var in out:
            continue
        out[var] = {
            'var': var,
            'image': 'characters/' + m.group(4),
            'x': _eval_num(m.group(2)), 'y': _eval_num(m.group(3)),
            'scroll': [1.0, 1.0],
            'anims': [],
            'hud': False,
            'scale': [1.0, 1.0],
            'scroll_override': None,
            'centered': False,
            'flip_x': False,
            'alpha': None,
            'visible': True,
            'adjust': [],
            'kind': 'character',
            'character': m.group(4),
        }
    for m in re.finditer(r"(\w+)\.scale\.set\(\s*([^,]+?)\s*,\s*([^\)]+?)\)", body):
        var = m.group(1)
        if var in out:
            out[var]['scale'] = [_eval_num(m.group(2)), _eval_num(m.group(3))]
    for m in re.finditer(r"(\w+)\.scrollFactor\.set\(\s*([^,]+?)\s*,\s*([^\)]+?)\)", body):
        var = m.group(1)
        if var in out:
            out[var]['scroll_override'] = [_eval_num(m.group(2)), _eval_num(m.group(3))]
    for m in re.finditer(r"(\w+)\.cameras\s*=\s*(\[[^\]]*\])", body):
        var = m.group(1)
        if var in out and re.search(r'camOther|camHUD', m.group(2)):
            out[var]['hud'] = True
    for m in re.finditer(r"(\w+)\.screenCenter\s*\(", body):
        if m.group(1) in out:
            out[m.group(1)]['centered'] = True
    for m in re.finditer(r"(\w+)\.flipX\s*=\s*true", body):
        if m.group(1) in out:
            out[m.group(1)]['flip_x'] = True
    for m in re.finditer(r"(\w+)\.alpha\s*=\s*([\d.]+)", body):
        if m.group(1) in out:
            try:
                out[m.group(1)]['alpha'] = float(m.group(2))
            except ValueError:
                pass
    for m in re.finditer(r"(\w+)\.visible\s*=\s*(true|false)", body):
        if m.group(1) in out:
            out[m.group(1)]['visible'] = (m.group(2) == 'true')
    # Post-construction position tweaks, in source order
    # (e.g. act2IntroGF.x -= 40). Plain `=` overrides (act2Sky pattern).
    for m in re.finditer(r"(\w+)\.(x|y)\s*([-+])=\s*(-?[\d.]+)", body):
        var = m.group(1)
        if var in out:
            try:
                out[var]['adjust'].append((m.group(2), m.group(3), float(m.group(4))))
            except ValueError:
                pass
    for m in re.finditer(r"(\w+)\.(x|y)\s*=\s*(-?[\d.]+)(?![-+=\d.])", body):
        var = m.group(1)
        if var in out:
            try:
                out[var]['adjust'].append((m.group(2), '=', float(m.group(3))))
            except ValueError:
                pass
    # addByPrefix('name', 'prefix', fps, looped) per sprite var, either quote style
    for m in re.finditer(r"(\w+)\.animation\.addByPrefix\(\s*['\"]([^'\"]*)['\"]"
                         r"\s*,\s*['\"]([^'\"]*)['\"]\s*,\s*([\d.]+)\s*,\s*(true|false)",
                         body):
        var = m.group(1)
        if var in out:
            try:
                fps = float(m.group(4))
            except ValueError:
                fps = 24.0
            out[var].setdefault('hx_anims', []).append({
                'name': m.group(2), 'prefix': m.group(3),
                'fps': fps, 'looped': m.group(5) == 'true',
            })
    return out


def _norm_prefix(name):
    """Animation prefix of a SubTexture name: strip trailing digits, trim."""
    return re.sub(r'\d+$', '', str(name or '')).strip()


def parse_source_xmls(source_dir):
    """Sparrow atlases under <folder>/source: xml basename -> atlas info.

    Returns {key: {'path', 'png' (or None), 'defs': [{name, prefix, x, y, w,
    h, fx, fy, fw, fh, idx}]}}. Only XMLs with a sibling PNG are usable
    (the packed TIMs must exist for the frames to be drawable).
    """
    index = {}
    if not source_dir or not os.path.isdir(source_dir):
        return index
    for root, _dirs, files in os.walk(source_dir):
        for fn in sorted(files):
            if not fn.lower().endswith('.xml'):
                continue
            path = os.path.join(root, fn)
            try:
                import xml.etree.ElementTree as ET
                tree = ET.parse(path)
            except Exception:
                continue
            png = os.path.join(root, os.path.splitext(fn)[0] + '.png')
            if not os.path.isfile(png):
                # case-insensitive stem fallback (e.g. 'gray static')
                same = [p for p in os.listdir(root)
                        if p.lower().endswith('.png')
                        and os.path.splitext(p)[0].lower() == os.path.splitext(fn)[0].lower()]
                png = os.path.join(root, same[0]) if same else None
            defs = []
            for idx, elem in enumerate(tree.getroot().iter()):
                nm = elem.attrib.get('name')
                if not nm:
                    continue

                def _i(key):
                    try:
                        return int(float(elem.attrib.get(key, 0)))
                    except (TypeError, ValueError):
                        return 0

                w = _i('width') or _i('w')
                h = _i('height') or _i('h')
                if w <= 0 or h <= 0:
                    continue
                defs.append({
                    'name': nm, 'prefix': _norm_prefix(nm), 'idx': idx,
                    'x': _i('x'), 'y': _i('y'), 'w': w, 'h': h,
                    'fx': _i('frameX'), 'fy': _i('frameY'),
                    'fw': _i('frameWidth'), 'fh': _i('frameHeight'),
                })
            if defs:
                index[os.path.splitext(fn)[0].lower()] = {
                    'path': path, 'png': png, 'defs': defs,
                }
    return index


def parse_stars_json(path):
    """stars.json character/stage positions. {} when absent or unrelated."""
    try:
        with open(path, 'r', encoding='utf-8') as f:
            data = json.load(f)
    except Exception:
        return {}
    if not isinstance(data, dict) or 'boyfriend' not in data:
        return {}
    out = {'characters': {}}
    for key in ('boyfriend', 'opponent', 'girlfriend'):
        if key in data:
            try:
                out['characters'][key] = [float(data[key][0]), float(data[key][1])]
            except (TypeError, ValueError, IndexError):
                pass
    for key in ('defaultZoom', 'isPixelStage', 'directory', 'hide_girlfriend'):
        if key in data:
            out[key] = data[key]
    return out


def _apply_adjust(pos, adjust, pos_scale):
    """Apply onCreate x/y tweaks (FNF px) onto a PSX-px position, in order."""
    x, y = float(pos[0]), float(pos[1])
    for axis, op, val in adjust or []:
        v = float(val) * pos_scale
        if axis == 'x':
            if op == '-':
                x -= v
            elif op == '+':
                x += v
            else:
                x = v
        else:
            if op == '-':
                y -= v
            elif op == '+':
                y += v
            else:
                y = v
    return [x, y]


def merge_hx_positions(items, placements, pos_scale=0.1):
    """Apply hx placements onto manifest items (matched by source image).

    Position, scroll, display scale, hud layer, flip and alpha come from hx;
    rect/TIM/sheet elements stay from the manifest. A placement only applies
    when its var carries the item's act (act1 items <- act1Stat, ...), so
    shared sheets (e.g. Act_2_Intro) don't leak across acts. Items without a
    match keep manifest values. Mutates items in place, returns (matched, total).
    """
    by_image = {}
    for var, p in placements.items():
        base = os.path.splitext(os.path.basename(p['image']))[0].lower()
        by_image.setdefault(base, []).append((var, p))
    # aliases forming a numeric sequence (stat0..3, p2tran0..42, body0..)
    # are animation frames, not placed singletons: leave them unmerged
    # (consumed via --animate grouping or left at manifest pos)
    seq_re = re.compile(r'^([A-Za-z_][A-Za-z0-9_]*?)\d+$')
    counts = {}
    for it in items:
        m = seq_re.match(str(it.get('name') or ''))
        if m:
            key = ((it.get('act') or '').lower(), m.group(1).lower())
            counts[key] = counts.get(key, 0) + 1
    matched = 0
    for it in items:
        m = seq_re.match(str(it.get('name') or ''))
        if m and counts.get(((it.get('act') or '').lower(), m.group(1).lower()), 0) > 1:
            continue
        srcbase = os.path.splitext(
            os.path.basename(str(it.get('source') or '')))[0].lower()
        cands = by_image.get(srcbase, [])
        # character-cameo and backdrop placements never merge into packed items
        cands = [c for c in cands if c[1].get('kind', 'sprite') == 'sprite']
        act = (it.get('act') or '').lower()
        if act:
            same = [c for c in cands if act in c[0].lower()]
            if same:
                cands = same
            elif any(re.search(r'act\d', c[0].lower()) for c in cands):
                # every candidate belongs to another act: no merge
                cands = []
        if not cands:
            continue
        var, p = cands[0]
        matched += 1
        it['hx_var'] = var
        it['hx_anims'] = p['anims']
        it['scroll'] = list(p['scroll_override'] or p['scroll'])
        it['hx_scale'] = list(p['scale'])
        if p['hud']:
            it['layer'] = 'hud'
        if p['flip_x']:
            it['flip_x'] = True
        if 'visible' in p:
            it['visible'] = bool(p['visible'])
        if p['alpha'] is not None:
            try:
                it['blend'] = {'mode': 0, 'opacity': int(round(float(p['alpha']) * 255))}
            except (TypeError, ValueError):
                pass
        dw = it['rect'][2] * p['scale'][0] if it.get('rect') else 0
        dh = it['rect'][3] * p['scale'][1] if it.get('rect') else 0
        if p['centered']:
            it['position'] = [-dw / 2.0, -dh / 2.0]
        else:
            # manifest pos is a fine pixel offset on top of the hx position
            off = it.get('pos') or [0, 0]
            try:
                ox, oy = float(off[0]), float(off[1])
            except (TypeError, ValueError, IndexError):
                ox, oy = 0.0, 0.0
            it['position'] = [p['x'] * pos_scale + ox, p['y'] * pos_scale + oy]
        it['position'] = _apply_adjust(it['position'], p.get('adjust'), pos_scale)
    return matched, len(items)


def _match_xml_frame(member, xml, skey, used, warnings, aid):
    """Greedy nearest art-size match of a manifest member to an XML def.

    Used when alias numbers can't be doc indices (e.g. headp steps exceed
    the atlas). Expected art size = packed rect / pack scale. used holds
    (source, idx) keys so multi-source buckets can't collide.
    """
    defs = xml['defs']
    scale = float(member.get('scale', [1.0, 1.0])[0]
                  if isinstance(member.get('scale'), list)
                  else (member.get('scale') or 1.0))
    rect = member.get('rect') or [0, 0, 0, 0]
    ew, eh = rect[2] / (scale or 1.0), rect[3] / (scale or 1.0)
    best, best_err, best_def = None, None, None
    for idx, d in enumerate(defs):
        if (skey, idx) in used:
            continue
        err = abs(d['w'] - ew) + abs(d['h'] - eh)
        if best is None or err < best_err:
            best, best_err, best_def = idx, err, d
    if best is not None:
        denom = max(1.0, ew + eh)
        if best_err / denom > 0.35:
            warnings.append(
                f"{aid}: frame '{member.get('name')}' size-matched to "
                f"'{best_def['name']}' with {best_err / denom:.0%} error")
    return best_def


def group_stat_actors(items, placements, pos_scale=0.1, prefixes=('stat',),
                      xml_index=None, dst_max_w=STAGE_DST_MAX_W):
    """Pull <prefix><N> sequences (per act) out of statics into actor items.

    Source XML atlases (when found under <folder>/source) upgrade the actor:
    SubTexture trims become proper CharFrame offsets and each XML animation
    prefix becomes its own Animation entry (speed/loop from hx addByPrefix).
    Without XML the previous behavior holds (manifest pos offsets, one
    looping animation). Returns (actors, rest, warnings).
    """
    xml_index = xml_index or {}
    seq_re = re.compile(r'^([A-Za-z_][A-Za-z0-9_]*?)(\d+)$')
    buckets = {}
    rest = []
    want_all = '*' in prefixes
    wanted = [p.lower() for p in prefixes]
    for it in items:
        m = seq_re.match(str(it.get('name') or ''))
        if m and (want_all or m.group(1).lower() in wanted):
            sbase = os.path.splitext(
                os.path.basename(str(it.get('source') or '')))[0].lower()
            buckets.setdefault((it.get('act'), m.group(1).lower(), sbase), []).append(
                (int(m.group(2)), it))
        else:
            rest.append(it)
    # Group buckets sharing (act, prefix): a single source keeps the plain
    # aid, while colliding packs (e.g. headp1 vs headp2 sheets) are
    # disambiguated with the pack's own family digit.
    grouped = {}
    for (act, pre, src), members in buckets.items():
        grouped.setdefault((act, pre), []).append((src, members))
    jobs = []
    warnings = []
    for (act, prefix) in sorted(grouped, key=lambda kv: (kv[0] or '', kv[1])):
        glist = grouped[(act, prefix)]
        if len(glist) == 1:
            _src, members = glist[0]
            aid = prefix if not act else f'{prefix}_{act}'
            sym = aid.capitalize() if not act else f'{prefix.capitalize()}_{act}'
            jobs.append((act, prefix, members, aid, sym))
        else:
            for _src, members in sorted(glist, key=lambda t: t[0]):
                digits = []
                for _num, it in members:
                    stem = os.path.splitext(os.path.basename(str(it.get('image') or '')))[0]
                    mm = re.search(r'(\d+)$', stem)
                    if mm:
                        digits.append(int(mm.group(1)))
                digit = str(min(digits))[0] if digits else ''
                aid = f'{prefix}{digit}' if not act else f'{prefix}{digit}_{act}'
                sym = aid.capitalize() if not act else f'{prefix.capitalize()}{digit}_{act}'
                warnings.append(
                    f'{aid}: split from {prefix} by pack family ({_src})')
                jobs.append((act, prefix, members, aid, sym))
    actors = []
    for act, prefix, members, aid, sym in jobs:
        members.sort(key=lambda t: t[0])
        if len(members) < 2:
            # lone numbered alias, not a sequence: stays static
            rest.extend(it for _, it in members)
            continue
        # TIM sheets in frame order
        tims, seen = [], set()
        frames = []
        for _num, it in members:
            sheet = str(it.get('image') or '')
            if sheet not in seen:
                seen.add(sheet)
                tims.append(sheet)
            rect = it.get('rect') or [0, 0, 0, 0]
            frames.append({'tex': tims.index(sheet),
                           'src': [rect[0], rect[1], rect[2], rect[3]],
                           'off': [0, 0]})
        if not frames:
            continue
        # manifest pos doubles as the per-frame draw offset (Sparrow-style
        # alignment: dead0 [15,8] vs dead1 [8,4]); the Draw helper
        # subtracts it when any frame carries a nonzero offset
        for _f, (_num, _it) in zip(frames, members):
            _f['off'] = list(_it.get('pos', [0, 0]) or [0, 0])[:2]
            while len(_f['off']) < 2:
                _f['off'].append(0)
        # placements whose image matches the frames' source art: one
        # instance per placement (same-act preferred), so e.g. p2tran can
        # play different animations at two stage positions at once
        srcbase = os.path.splitext(os.path.basename(
            str(members[0][1].get('source') or '')))[0].lower()
        places = []
        for var, p in placements.items():
            if p.get('kind', 'sprite') != 'sprite':
                continue
            if os.path.splitext(os.path.basename(p['image']))[0].lower() == srcbase:
                places.append(p)
        if act:
            same = [p for p in places if act.lower() in p['var'].lower()]
            if same:
                places = same
        place = places[0] if places else None

        def _place_groups(p, groups):
            """XML prefix groups belonging to one placement (fuzzy)."""
            want = []
            for ha in list(p.get('hx_anims') or []):
                pre = str(ha.get('prefix') or '')
                if pre:
                    want.append(pre.lower())
            if not want:
                for a in p.get('anims') or []:
                    if a:
                        want.append(str(a).lower())
            matched = []
            for gkey in groups:
                kl = gkey.lower()
                if any(w == kl or w in kl or kl in w for w in want):
                    matched.append(gkey)
            return matched

        def _make_inst(p, anim, anim_dst=None):
            ins = {'x': 0.0, 'y': 0.0, 'par': [1.0, 1.0],
                   'layer': 'bg', 'anim': anim, 'visible': True}
            if p is None:
                return ins
            ad = (anim_dst or {}).get(anim)
            if p.get('centered') and ad:
                ix, iy = -ad[0] / 2.0, -ad[1] / 2.0
            else:
                ix, iy = p['x'] * pos_scale, p['y'] * pos_scale
            ix, iy = _apply_adjust([ix, iy], p.get('adjust'), pos_scale)
            ins['x'], ins['y'] = ix, iy
            ins['par'] = list(p['scroll_override'] or p['scroll'])
            ins['visible'] = bool(p.get('visible', True))
            if p['hud']:
                ins['layer'] = 'hud'
            if p['alpha'] is not None:
                try:
                    ins['blend'] = {'mode': 0,
                                    'opacity': int(round(float(p['alpha']) * 255))}
                except (TypeError, ValueError):
                    pass
            return ins

        scale = list(place['scale']) if place else [1.0, 1.0]
        # Draw scale maps TIM px to draw px: display scale x (0.25 / pack
        # scale), so draws match the art-sized dst (0.25 x art x display).
        try:
            _pms = Counter(float(it.get('scale', [1.0, 1.0])[0]
                                 if isinstance(it.get('scale'), list)
                                 else float(it.get('scale') or 1.0))
                           for _n, it in members)
            _ps = _pms.most_common(1)[0][0]
        except (TypeError, ValueError, IndexError):
            _ps = 0.0
        if _ps:
            scale = [scale[0] * (0.25 / _ps), scale[1] * (0.25 / _ps)]
        # ---- source XML upgrade: trims -> offsets, prefixes -> animations
        anims_out = None
        anim_dst = {}
        groups = {}
        by_source = {}
        for _num, it in members:
            by_source.setdefault(os.path.splitext(
                os.path.basename(str(it.get('source') or '')))[0].lower(),
                []).append((_num, it))
        xml_frames = {}  # table index -> xml def
        if any(s in xml_index and xml_index[s]['png'] for s in by_source):
            use_index = True
            for s, sub in by_source.items():
                xml = xml_index.get(s)
                if not (xml and xml['png']):
                    use_index = False
                    break
                for _num, _it in sub:
                    if _num >= len(xml['defs']):
                        use_index = False
                        break
            used_defs = set()
            order = []
            for pos, (_num, it) in enumerate(members):
                s = os.path.splitext(os.path.basename(
                    str(it.get('source') or '')))[0].lower()
                xml = xml_index.get(s)
                d = None
                if xml and xml['png'] and use_index:
                    if (s, _num) not in used_defs:
                        d = xml['defs'][_num]
                        used_defs.add((s, _num))
                elif xml and xml['png']:
                    d = _match_xml_frame(it, xml, s, used_defs,
                                         warnings, aid)
                    if d is not None:
                        used_defs.add((s, xml['defs'].index(d)))
                if d is not None:
                    xml_frames[pos] = d
                    order.append(pos)
            if xml_frames:
                # proper offsets from XML trims (art px -> TIM px -> dst px);
                # fall back to manifest pos where the atlas is untrimmed
                ds = scale
                try:
                    dsx, dsy = float(ds[0]), float(ds[1])
                except (TypeError, ValueError, IndexError):
                    dsx = dsy = 1.0
                for pos, d in xml_frames.items():
                    _num, it = members[pos]
                    try:
                        ps = float(it.get('scale', [1.0, 1.0])[0]
                                   if isinstance(it.get('scale'), list)
                                   else (it.get('scale') or 1.0))
                    except (TypeError, ValueError, IndexError):
                        ps = 1.0
                    if (d['fx'], d['fy']) != (0, 0):
                        frames[pos]['off'] = [round(d['fx'] * ps * dsx),
                                              round(d['fy'] * ps * dsy)]
                # one animation per XML prefix present in the table
                groups = {}
                for pos in order:
                    pre = xml_frames[pos].get('prefix') or 'anim'
                    groups.setdefault(pre, []).append(pos)
                hx_speed = {}
                if place:
                    for ha in list(place.get('hx_anims') or []) + \
                            [{'prefix': a, 'fps': None, 'looped': True}
                             for a in place.get('anims') or []]:
                        hx_speed.setdefault(str(ha.get('prefix') or '').lower(),
                                            ha)
                anims_out = []
                anim_dst = {}
                for pre, seq in groups.items():
                    key = pre.lower()
                    ha = hx_speed.get(key)
                    if ha is None:
                        for k, v in hx_speed.items():
                            if k and (k in key or key in k):
                                ha = v
                                break
                    if ha is not None and ha.get('fps'):
                        try:
                            speed = max(1, round(float(ha['fps']) / 12))
                        except (TypeError, ValueError):
                            speed = 2
                        looped = ha.get('looped', True)
                    else:
                        speed, looped = 2, True
                    anims_out.append({'speed': speed,
                                      'seq': list(seq) + ['ASCR_LOOP' if looped
                                                          else 'ASCR_HOLD']})
                    # constant dst for this animation: most common canvas of
                    # its frames (0.25 x canvas x draw scale, trio-style).
                    # Falls back to frame art size when untrimmed.
                    sizes = []
                    for pos in seq:
                        d = xml_frames.get(pos)
                        if not d:
                            continue
                        if d.get('fw') and d.get('fh'):
                            sizes.append((d['fw'], d['fh']))
                    if not sizes:
                        for pos in seq:
                            d = xml_frames.get(pos)
                            if d:
                                sizes.append((d['w'], d['h']))
                    if sizes:
                        cw, ch = Counter(sizes).most_common(1)[0][0]
                        adw, adh = (round(cw * 0.25 * dsx), round(ch * 0.25 * dsy))
                        adw, adh = _cap_dst(adw, adh, dst_max_w)
                        anim_dst[len(anims_out) - 1] = (adw, adh)
        nanims = len(anims_out) if anims_out else 1
        # (e.g. p2tran GF @2.0 vs eyes @0.8): each actor keeps its own
        # size/dst plus a single instance playing its own animation.
        # Otherwise one shared actor, one instance per placement.
        split_actors = []
        if anims_out and groups and len(places) > 1:
            try:
                scales = {(float(p['scale'][0]), float(p['scale'][1])) for p in places}
            except (TypeError, ValueError, IndexError):
                scales = set()
            if len(scales) > 1 and all(_place_groups(p, groups) for p in places):
                order_groups = list(groups.items())
                for p in places:
                    want = _place_groups(p, groups)
                    keep = [i for i, (pre, _seq) in enumerate(order_groups) if pre in want]
                    sub_pos = sorted(pos for i in keep for pos in order_groups[i][1])
                    posmap = {pos: n for n, pos in enumerate(sub_pos)}
                    newframes = [frames[pos] for pos in sub_pos]
                    newanims, newdst = [], {}
                    for i in keep:
                        seq = order_groups[i][1]
                        tail = [s for s in anims_out[i]['seq'] if isinstance(s, str)]
                        newanims.append({'speed': anims_out[i]['speed'],
                                         'seq': [posmap[pos] for pos in seq] + tail})
                        if i in anim_dst:
                            newdst[len(newanims) - 1] = anim_dst[i]
                    s_names = {}
                    for ha in list(p.get('hx_anims') or []):
                        kp = str(ha.get('prefix') or '').lower()
                        for ni, i in enumerate(keep):
                            kl = order_groups[i][0].lower()
                            if kp and (kp == kl or kp in kl or kl in kp):
                                s_names.setdefault(ha.get('name', order_groups[i][0]), ni)
                                break
                    said = p['var'] if not act else f"{p['var']}_{act}"
                    ssym = p['var'].capitalize() if not act else f"{p['var'].capitalize()}_{act}"
                    ins = _make_inst(p, 0, newdst)
                    try:
                        _ssx, _ssy = float(p['scale'][0]), float(p['scale'][1])
                    except (TypeError, ValueError, IndexError):
                        _ssx = _ssy = 1.0
                    if _ps:
                        _ssx, _ssy = _ssx * (0.25 / _ps), _ssy * (0.25 / _ps)
                    split_actors.append({
                        'name': said,
                        'act': act,
                        'layer': ins['layer'],
                        'arc': None,
                        'tims': [os.path.splitext(t)[0] + '.tim' for t in tims],
                        'sym': ssym,
                        'scale': [_ssx, _ssy],
                        'frames': newframes,
                        'animations': newanims,
                        'anim_dst': newdst,
                        'instances': [ins],
                        'hx_vars': [p['var']],
                        'anim_names': s_names,
                    })
        if split_actors:
            actors.extend(split_actors)
            continue
        # FNF anim name -> anim index (for event-driven play).
        shared_names = {}
        if place:
            glist = list(groups.items())
            for ha in list(place.get('hx_anims') or []):
                kp = str(ha.get('prefix') or '').lower()
                for i, (pre, _s) in enumerate(glist):
                    kl = pre.lower()
                    if kp and (kp == kl or kp in kl or kl in kp):
                        shared_names.setdefault(ha.get('name', pre), i)
                        break
        # one instance per placement; extra placements spread across the
        # available animations (clamped) so distinct stage positions can
        # play different animations simultaneously (override via actors.json)
        instances = []
        for idx, p in enumerate(places):
            ins = _make_inst(p, min(idx, nanims - 1), anim_dst)
            instances.append(ins)
        if not instances:
            instances = [_make_inst(None, 0)]
        actors.append({
            'name': aid,
            'act': act,
            'layer': instances[0]['layer'],
            'arc': None,  # generator default BACK arc
            'tims': [os.path.splitext(t)[0] + '.tim' for t in tims],
            'sym': sym,
            'scale': scale,
            'frames': frames,
            'animations': anims_out or [{'speed': 1,
                                         'seq': list(range(len(frames))) + ['ASCR_LOOP']}],
            'anim_dst': anim_dst,
            'instances': instances,
            'hx_vars': [p['var'] for p in places],
            'anim_names': shared_names,
        })
    return actors, rest, warnings


# ================= Omniplasm (src/stage) generator =================

MPL = """/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/
"""

LAYER_FNS = {'bg': 'DrawBG', 'md': 'DrawMD', 'fg': 'DrawFG', 'hud': 'DrawHUD'}


def _cap_dst(dw, dh, cap=STAGE_DST_MAX_W):
    """Cap a draw size at `cap` wide, height scaled to the width.
    Uncapped (cap falsy) returns inputs untouched."""
    if not cap:
        return dw, dh
    try:
        dw, dh = round(float(dw)), round(float(dh))
    except (TypeError, ValueError):
        return dw, dh
    if dw > cap:
        dh = round(dh * cap / dw) if dw else dh
        dw = cap
    return dw, dh


def _png_size(path):
    """PNG dimensions without Pillow (IHDR). None when unreadable."""
    try:
        with open(path, 'rb') as f:
            head = f.read(26)
        if head[:8] != b'\x89PNG\r\n\x1a\n':
            return None
        w, h = struct.unpack('>II', head[16:24])
        return (w, h)
    except (OSError, struct.error):
        return None


def _content_bbox(path):
    """Tight content box of a PNG in art px: {x, y, w, h} (transparency cut).

    None when Pillow is unavailable, the file can't be read, or the image
    is fully transparent."""
    if not path or not os.path.isfile(path):
        return None
    try:
        from PIL import Image
    except ImportError:
        return None
    try:
        with Image.open(path) as img:
            box = img.convert('RGBA').getbbox()
    except Exception:
        return None
    if not box:
        return None
    left, top, right, bottom = box
    return {'x': left, 'y': top, 'w': right - left, 'h': bottom - top}


def _sanitize(name):
    out = ''.join(c if (c.isalnum() or c == '_') else '_' for c in str(name))
    return out or 'x'


def _cap(name):
    # capitalize every _-separated word: stars_act1 -> Stars_Act1
    out = '_'.join(p[:1].upper() + p[1:] for p in str(name).split('_') if p)
    return out or 'Stage'


def _act_tag(act):
    return _sanitize(act) if act else ''


def _sheet_base(image):
    """TIM/sheet base without act scope: stat0.png -> stat0."""
    return _sanitize(os.path.splitext(os.path.basename(str(image or 'back0')))[0])


def _field_base(item):
    """C-symbol base with act scope: act1 + bg.png -> act1_bg."""
    t = _sheet_base(item.get('image', 'back0'))
    a = _act_tag(item.get('act'))
    return f'{a}_{t}' if a else t


def _item_arc(item, upper, def_arc):
    """ARC path: explicit item arc, else per-act ARC, else BACK.ARC."""
    if item.get('arc'):
        return item['arc']
    a = item.get('act')
    if a:
        return '\\\\%s\\\\%s.ARC;1' % (upper, re.sub(r'\W', '_', str(a)).upper())
    return def_arc


def _num(v, default=0.0):
    try:
        return float(v)
    except (TypeError, ValueError):
        return default


def _fxd(v):
    try:
        f = float(v)
    except (TypeError, ValueError):
        return '0'
    f = round(f, 4)  # kill binary float noise (427/320 products etc.)
    if abs(f - round(f)) < 1e-6:
        return f'FIXED_DEC({int(round(f))},1)'
    # Decimal-shift FIXED_DEC (integer-only macro): 1.1 -> (11,10),
    # 1.25 -> (125,100), 1.125 -> (1125,1000). No fraction reduction.
    s = f'{abs(f):.4f}'.rstrip('0').rstrip('.')
    if '.' in s:
        whole, frac = s.split('.')
        den = 10 ** len(frac)
        num = int(whole + frac)
    else:
        den, num = 1, int(s)
    if f < 0:
        num = -num
    return f'FIXED_DEC({num},{den})'


def _par_expr(f):
    """Integer-only camera factor (engine style, no float math on PSX).

    1 -> '' (bare stage.camera.x), 0.5 -> '>> 1', 1.25 -> '* 5 >> 2',
    0.4 -> '* 2 / 5'. None when no follow. NOTE: a pure '>> N' can only
    express dyadic fractions, so 0.4 can never be '>> 4' (that is 0.0625).
    """
    if f == 0:
        return None
    if f == 1:
        return ''
    if float(f).is_integer():
        return f' * {int(f)}'
    for b in range(1, 11):
        a = round(f * (1 << b))
        if a > 0 and abs(a / (1 << b) - f) < 1e-9:
            return f' >> {b}' if a == 1 else f' * {a} >> {b}'
    from fractions import Fraction
    fr = Fraction(f).limit_denominator(100)
    if abs(float(fr) - f) < 1e-9 and fr.denominator > 1:
        return f' * {fr.numerator} / {fr.denominator}'
    return f' * {f:g}'


def _par_lines(par, indent='\t'):
    """C fx/fy assignments for a [sx, sy] scroll pair. [] when no follow."""
    lines = []
    for axis, v in (('x', par[0] if len(par) > 0 else 0),
                    ('y', par[1] if len(par) > 1 else 0)):
        try:
            f = float(v)
        except (TypeError, ValueError):
            continue
        e = _par_expr(f)
        if e is None:
            continue
        lines.append(f'{indent}f{axis} = stage.camera.{axis}{e};')
    return lines


def _actor_states(a):
    """Playback states of an actor: [(suffix, anim_idx)].

    Single-state actors get [('', anim)] (classic unsuffixed symbols,
    byte-identical to the old output). Multi-state actors get one suffixed
    state per animation index used by their instances ('_0', '_1', ...),
    so several instances can play different animations at the same time
    (each state has its own Animatable + frame/tex_id). Instances sharing
    an animation share its state (synchronized playback).
    """
    nanims = max(1, len(a.get('animations') or []))
    idxs = set()
    for ins in (a.get('instances') or [{}]):
        try:
            idx = int(ins.get('anim', 0))
        except (TypeError, ValueError):
            idx = 0
        idxs.add(min(max(0, idx), nanims - 1))
    if len(idxs) <= 1:
        return [('', next(iter(idxs), 0))]
    return [(f'_{i}', i) for i in sorted(idxs)]


def _inst_state(a, ins):
    """(suffix, anim_idx) for one instance (sidecar may omit 'anim')."""
    nanims = max(1, len(a.get('animations') or []))
    try:
        idx = int(ins.get('anim', 0))
    except (TypeError, ValueError):
        idx = 0
    idx = min(max(0, idx), nanims - 1)
    for sfx, ai in a.get('_states', [('', 0)]):
        if ai == idx:
            return sfx, idx
    return '', idx


def generate_omni_files(stage_name, items, output_dir, extra=None, dst_max_w=STAGE_DST_MAX_W):
    """Emit Back_<Stage>.c/.h in Omniplasm style. Returns (c_path, h_path).

    Static item keys: name, image, position [x, y] (hx-merged PSX px),
    rect [x, y, w, h] (TIM crop), hx_scale [sx, sy] (dst multiplier),
    scroll [sx, sy], layer bg/md/fg/hud, flip_x, blend {mode, opacity},
    cond, arc. Without 'rect' (lua/hx items), size+scale drive dst.
    Animated item keys: frames [{tex, src, off}], animations [{speed, seq}],
    tims [..], arc, animatable, scale [sx, sy] (Draw helper dst multiplier),
    instances [{x, y, par, layer, anim, blend}] (or position+scroll).
    Each extra placement becomes an instance; instance 'anim' selects which
    animation it plays (default spreads placements across animations).
    Single-state actors emit byte-identical code to previous versions.
    extra: optional {'characters': {...}, ...} emitted as a comment block.
    """
    back = 'Back_' + _cap(stage_name)
    upper = re.sub(r'\W', '_', stage_name).upper() or 'STAGE'
    # ARC folder drops a split _ACTn suffix (stars_act1 -> STARS\ACT1.ARC)
    arc_upper = re.sub(r'_ACT\d+$', '', upper) or upper
    def_arc = f'\\\\{arc_upper}\\\\BACK.ARC;1'

    statics, actors = [], []
    load_statics = []
    for it in items:
        if it.get('frames'):
            actors.append(it)
            continue
        # Every static's TIM loads (hidden/event-gated elements still need
        # their textures, e.g. scroll.tim); only drawn ones are emitted.
        load_statics.append(it)
        # Split files are static snapshots: event-gated elements (initially
        # hidden or fully transparent, e.g. act1Fog visible=false) are not
        # drawn. The merged emitter owns the runtime dynamics.
        if it.get('visible') is False:
            continue
        try:
            _op0 = int(round(float((it.get('blend') or {}).get('opacity', 255))))
        except (TypeError, ValueError):
            _op0 = 255
        if _op0 <= 0:
            continue
        statics.append(it)
    for a in actors:
        a['_states'] = _actor_states(a)
    # per-act files hold a single act: drop its tag from fn bases
    # (Stars_Act1_P2tran_Act1_* -> Stars_Act1_P2tran_*)
    _file_acts = set(a.get('act') for a in actors if a.get('act')) | \
        set(it.get('act') for it in statics if it.get('act'))
    _solo_act = next(iter(_file_acts)) if len(_file_acts) == 1 else None

    def _fn_sym(sym):
        if _solo_act:
            suf = '_' + str(_solo_act)
            if sym.lower().endswith(suf.lower()):
                return sym[:-len(suf)]
        return sym

    # texture loads: (field base, TIM base, ARC) deduped, first-seen order.
    # field bases carry act scope (act1_bg) so multi-act stages can't
    # collide; TIM bases stay sheet names (bg.tim lives in each act ARC).
    # Loads cover every static (hidden ones too); draws below are filtered.
    triplets, seen_f = [], set()
    for it in load_statics:
        tbase = _sheet_base(it.get('image', 'back0'))
        fbase = _field_base(it)
        arc = _item_arc(it, arc_upper, def_arc)
        it['_fbase'], it['_tbase'], it['_arc'] = fbase, tbase, arc
        if fbase not in seen_f:
            seen_f.add(fbase)
            triplets.append((fbase, tbase, arc))

    L = []
    L.append(MPL)
    L.append(f'\n#include "{stage_name}.h"\n\n')
    L.append('#include "../archive.h"\n#include "../mem.h"\n#include "../stage.h"\n')
    if actors:
        L.append('#include "../animation.h"\n')
    L.append('\n')

    chars = (extra or {}).get('characters', {})
    if chars or (extra or {}).get('defaultZoom') is not None:
        L.append('//Stage reference from stars.json (FNF px, not engine code)\n')
        for key in ('boyfriend', 'opponent', 'girlfriend'):
            if key in chars:
                L.append(f'//  {key}: [{chars[key][0]:g}, {chars[key][1]:g}]\n')
        for key in ('defaultZoom', 'isPixelStage', 'directory', 'hide_girlfriend'):
            if key in (extra or {}):
                L.append(f'//  {key}: {(extra or {})[key]}\n')
        L.append('\n')

    # struct
    L.append(f'//{back} background structure\ntypedef struct\n{{\n')
    L.append('\t//Stage background base structure\n\tStageBack back;\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        arcvar = f'arc_{aid}'
        nptr = max(len(a.get('tims', [])), 1)
        L.append(f'\t\n\tIO_Data {arcvar}, {arcvar}_ptr[{nptr}];\n')
    L.append('\t\n\t//Textures\n')
    for (fbase, tbase, _arc) in triplets:
        L.append(f'\tGfx_Tex tex_{fbase}; //{tbase}.tim\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        L.append(f'\tGfx_Tex tex_{aid}; //animated {aid}\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        sym = _cap(a.get('sym', aid))
        atable = a.get('animatable', f'{aid}_animatable')
        L.append(f'\t\n\t//{sym} state\n')
        for sfx, _anim in a['_states']:
            L.append(f'\tu8 {aid}_frame{sfx}, {aid}_tex_id{sfx};\n')
            L.append(f'\tAnimatable {atable}{sfx};\n')
    L.append(f'}} {back};\n')

    # animated scaffolding (one SetFrame/Draw pair per playback state)
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        sym = _cap(a.get('sym', aid))
        fnbase = a.get('fnbase', f'{_cap(stage_name)}_{_fn_sym(sym)}')
        atable = a.get('animatable', f'{aid}_animatable')
        L.append(f'\n//{sym} animation and rects\n')
        L.append(f'static const CharFrame {aid}_frame[] = {{\n')
        for f in a.get('frames', []):
            s = f.get('src', [0, 0, 0, 0])
            o = f.get('off', [0, 0])
            ox = o[0] if len(o) > 0 else 0
            oy = o[1] if len(o) > 1 else 0
            L.append(f'\t{{{f.get("tex", 0)}, {{  {s[0]},  {s[1]},  {s[2]},  {s[3]}}}, '
                     f'{{ {ox},  {oy}}}}},\n')
        L.append('};\n')
        L.append(f'\nstatic const Animation {aid}_anim[] = {{\n')
        for an in a.get('animations', [{"speed": 1, "seq": [0]}]):
            seq = ', '.join(str(x) for x in an.get('seq', [0]))
            L.append(f'\t{{{an.get("speed", 1)}, (const u8[]) {{{seq}}}}},\n')
        L.append('};\n')
        use_off = any(f.get('off', [0, 0]) != [0, 0] for f in a.get('frames', []))
        asc = a.get('scale', [1, 1])
        try:
            asx, asy = float(asc[0]), float(asc[1])
        except (TypeError, ValueError, IndexError):
            asx = asy = 1.0
        flip = 'FlipX' if a.get('flip_x') else ''
        for sfx, _anim in a['_states']:
            L.append(f'\nvoid {fnbase}_SetFrame{sfx}(void *user, u8 frame)\n{{\n')
            L.append(f'\t{back} *this = ({back}*)user;\n\t\n')
            L.append('\t//Check if this is a new frame\n\tif (frame != this->'
                     f'{aid}_frame{sfx})\n\t{{\n')
            L.append('\t\t//Check if new art shall be loaded\n\t\tconst CharFrame *cframe = '
                     f'&{aid}_frame[this->{aid}_frame{sfx} = frame];\n')
            L.append(f'\t\tif (cframe->tex != this->{aid}_tex_id{sfx})\n')
            L.append(f'\t\t\tGfx_LoadTex(&this->tex_{aid}, this->arc_{aid}_ptr'
                     f'[this->{aid}_tex_id{sfx} = cframe->tex], 0);\n\t}}\n}}\n')
            L.append(f'\nvoid {fnbase}_Draw{sfx}({back} *this, fixed_t x, fixed_t y, u8 op)\n{{\n')
            L.append('\t//Draw character\n\tconst CharFrame *cframe = '
                     f'&{aid}_frame[this->{aid}_frame{sfx}];\n\t\n')
            if use_off:
                L.append('\tfixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);\n')
                L.append('\tfixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);\n')
            else:
                L.append('\tfixed_t ox = x;\n\tfixed_t oy = y;\n')
            L.append('\n\tRECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};\n')
            ad = (a.get('anim_dst') or {}).get(_anim)
            if ad:
                # constant canvas dst for this animation (0.25 x canvas x hx)
                L.append(f'\tRECT_FIXED dst = {{ox, oy, FIXED_DEC({ad[0]},1), FIXED_DEC({ad[1]},1)}};\n')
            elif not dst_max_w:
                if asx == 1 and asy == 1:
                    L.append('\tRECT_FIXED dst = {ox, oy, src.w << FIXED_SHIFT, src.h << FIXED_SHIFT};\n')
                else:
                    L.append(f'\tRECT_FIXED dst = {{ox, oy, (src.w * {asx:g}) << FIXED_SHIFT, (src.h * {asy:g}) << FIXED_SHIFT}};\n')
            else:
                # per-frame src varies: clamp draw width at dst_max_w with
                # height scaled to the width (int temporaries keep this
                # valid C even for fractional display scales). ox/oy shift
                # by half the capped delta so the draw stays centered
                # (no-op when uncapped).
                if asx == 1 and asy == 1:
                    L.append(f'\tint _adw = src.w, _adh = src.h;\n')
                else:
                    L.append(f'\tint _adw = (int)(src.w * {asx:g}), _adh = (int)(src.h * {asy:g});\n')
                L.append(f'\tint _aow = _adw, _aoh = _adh;\n')
                L.append(f'\tif (_adw > {dst_max_w}) {{ _adh = _adh * {dst_max_w} / _adw; _adw = {dst_max_w}; }}\n')
                L.append('\tox += (((fixed_t)(_aow - _adw) / 2) << FIXED_SHIFT);\n')
                L.append('\toy += (((fixed_t)(_aoh - _adh) / 2) << FIXED_SHIFT);\n')
                L.append('\tRECT_FIXED dst = {ox, oy, _adw << FIXED_SHIFT, _adh << FIXED_SHIFT};\n')
            if flip:
                L.append(f'\tif (op >= 255)\n')
                L.append(f'\t\tStage_DrawTex_FlipX(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle);\n')
                L.append(f'\telse\n')
                L.append(f'\t\tStage_DrawTexAll(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle, 0, 255, 255, 255, op, 1, 0, 0);\n}}\n')
            else:
                L.append(f'\tif (op >= 255)\n')
                L.append(f'\t\tStage_DrawTex(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle);\n')
                L.append(f'\telse\n')
                L.append(f'\t\tStage_DrawTexOpacity(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle, op);\n}}\n')

    # per-layer draw functions
    by_layer = {'bg': [], 'md': [], 'fg': [], 'hud': []}
    for it in statics:
        by_layer.get(str(it.get('layer', 'bg')).lower(), by_layer['bg']).append(('s', it))
    for a in actors:
        insts = a.get('instances') or [{'x': (a.get('position') or [0, 0])[0],
                                        'y': (a.get('position') or [0, 0])[1],
                                        'par': a.get('scroll', [1, 1]),
                                        'layer': a.get('layer', 'bg')}]
        for ins in insts:
            # Split files are static snapshots: hidden/fully transparent
            # instances (event-gated) are not drawn.
            if not ins.get('visible', True):
                continue
            try:
                _op = int(round(float((ins.get('blend') or {}).get('opacity', 255))))
            except (TypeError, ValueError):
                _op = 255
            if _op <= 0:
                continue
            by_layer.get(str(ins.get('layer', a.get('layer', 'bg'))).lower(),
                         by_layer['bg']).append(('a', (a, ins, _op)))

    for layer, fn in LAYER_FNS.items():
        members = by_layer[layer]
        if not members:
            continue
        L.append(f'\nvoid {back}_{fn}(StageBack *back)\n{{\n')
        L.append(f'\t{back} *this = ({back}*)back;\n\t\n\tfixed_t fx, fy;\n\t\n')
        done_animate = set()
        cur = [None, None]
        used_vars = set()  # RECT var names are function-scoped: dedup them
        for kind, payload in members:
            if kind == 'a':
                a, ins, _op = payload
                aid = _sanitize(a.get('name', 'actor'))
                sym = _cap(a.get('sym', aid))
                fnbase = a.get('fnbase', f'{_cap(stage_name)}_{_fn_sym(sym)}')
                atable = a.get('animatable', f'{aid}_animatable')
                sfx, _anim = _inst_state(a, ins)
                if (aid, sfx) not in done_animate:
                    L.append(f'\tAnimatable_Animate(&this->{atable}{sfx}, (void*)this, {fnbase}_SetFrame{sfx});\n\t\n')
                    done_animate.add((aid, sfx))
                par = ins.get('par', a.get('scroll', [1, 1]))
                for pl in _par_lines(par):
                    key = 0 if 'fx' in pl else 1
                    if cur[key] != pl:
                        L.append(pl + '\n')
                        cur[key] = pl
                sx = f'{_fxd(_num(ins.get("x", 0)))}' + (' - fx' if float(par[0]) != 0 else '')
                sy = f'{_fxd(_num(ins.get("y", 0)))}' + (' - fy' if len(par) > 1 and float(par[1]) != 0 else '')
                L.append(f'\t{fnbase}_Draw{sfx}(this, {sx}, {sy}, {_op});\n\n')
                continue
            it = payload
            fbase = it.get('_fbase') or _field_base(it)
            vbase, k = fbase, 2
            while vbase in used_vars:
                vbase = f'{fbase}_{k}'
                k += 1
            used_vars.add(vbase)
            v = vbase
            par = it.get('scroll', [1, 1])
            pos = it.get('position', [0, 0])
            src = it.get('src')
            size = it.get('size')
            hxs = it.get('hx_scale', [1, 1])
            try:
                hsw, hsh = float(hxs[0]), float(hxs[1])
            except (TypeError, ValueError, IndexError):
                hsw = hsh = 1.0
            # dst = 0.25 x source art x hx display scale. The TIM crop only
            # locates the draw; the art size comes from the source PNG
            # (restored from packed rect / pack scale when unresolvable).
            art = it.get('art')
            if art and len(art) >= 2:
                dw, dh = round(art[0] * 0.25 * hsw), round(art[1] * 0.25 * hsh)
                content = it.get('content') or {}
                try:
                    cw, ch = int(content['w']), int(content['h'])
                    cx, cy = int(content.get('x', 0)), int(content.get('y', 0))
                except (TypeError, ValueError, KeyError):
                    cw = ch = 0
                    cx = cy = 0
                if cw > 0 and ch > 0:
                    # Transparency cut: size/position the content, not the
                    # padding, so content pixels land identically.
                    dw, dh = round(cw * 0.25 * hsw), round(ch * 0.25 * hsh)
                    try:
                        pos = [float(pos[0]) + cx * 0.25 * hsw,
                               float(pos[1]) + cy * 0.25 * hsh]
                    except (TypeError, ValueError, IndexError):
                        pass
            elif src and len(src) >= 4:
                try:
                    sc0 = it.get('scale', [1, 1])
                    ps = float(sc0[0]) if isinstance(sc0, list) else float(sc0 or 1.0)
                except (TypeError, ValueError, IndexError):
                    ps = 1.0
                if not ps:
                    ps = 1.0
                dw, dh = round(src[2] / ps * 0.25 * hsw), round(src[3] / ps * 0.25 * hsh)
            elif size and len(size) >= 2:
                dw, dh = size[0], size[1]
            else:
                dw, dh = 0, 0
            cond = it.get('cond')
            ind = '\t'
            if cond:
                L.append(f'\tif ({cond})\n\t{{\n')
                ind = '\t\t'
                cur = [None, None]
            if not art and not (src and len(src) >= 4):
                # non-manifest items only: item scale sizes the draw
                sc = it.get('scale', [1, 1])
                if isinstance(sc, (int, float)):
                    sc = [sc, sc]
                try:
                    dw, dh = float(dw) * float(sc[0]), float(dh) * float(sc[1])
                except (TypeError, ValueError, IndexError):
                    pass
            # Max draw width with height scaled to the width. Untouched
            # unless the cap actually bites (byte-identical otherwise).
            _dw0, _dh0 = dw, dh
            try:
                _over = bool(dst_max_w) and float(dw) > dst_max_w
            except (TypeError, ValueError):
                _over = False
            if _over:
                dw, dh = _cap_dst(dw, dh, dst_max_w)
                # Cap-only centering: shift top-left by half the capped
                # delta so the draw stays centered on its placed point.
                try:
                    _ddx = (float(dw) - float(_dw0)) / 2.0
                    _ddy = (float(dh) - float(_dh0)) / 2.0
                except (TypeError, ValueError):
                    _ddx = _ddy = 0.0
                try:
                    pos = [float(pos[0]) - _ddx, float(pos[1]) - _ddy]
                except (TypeError, ValueError, IndexError):
                    pass
            if src and len(src) >= 4:
                L.append(f'{ind}RECT {v}_src = {{{src[0]}, {src[1]}, {src[2]}, {src[3]}}};\n')
            elif size and len(size) >= 2:
                L.append(f'{ind}RECT {v}_src = {{0, 0, {size[0]}, {size[1]}}};\n')
            else:
                # No manifest/src info (hx/lua/json items): draw the whole
                # TIM, sized at the draw dims.
                L.append(f'{ind}RECT {v}_src = {{0, 0, {dw:g}, {dh:g}}};\n')
            for pl in _par_lines(par, ind):
                key = 0 if 'fx' in pl else 1
                if cur[key] != pl:
                    L.append(pl + '\n')
                    cur[key] = pl
            L.append(f'{ind}RECT_FIXED {v}_dst = {{\n')
            L.append(f'{ind}\t{_fxd(_num(pos[0]))}' + (' - fx' if float(par[0]) != 0 else '') + ',\n')
            L.append(f'{ind}\t{_fxd(_num(pos[1]))}' + (' - fy' if len(par) > 1 and float(par[1]) != 0 else '') + ',\n')
            L.append(f'{ind}\t{_fxd(dw)},\n{ind}\t{_fxd(dh)}\n{ind}}};\n')
            if it.get('blend'):
                bl = it['blend'] if isinstance(it['blend'], dict) else {}
                L.append(f'{ind}Stage_BlendTexV2(&this->tex_{fbase}, &{v}_src, &{v}_dst, '
                         f'stage.camera.bzoom, {bl.get("mode", 0)}, {bl.get("opacity", 128)});\n')
            elif it.get('flip_x'):
                L.append(f'{ind}Stage_DrawTex_FlipX(&this->tex_{fbase}, &{v}_src, &{v}_dst, '
                         f'stage.camera.bzoom, stage.camera.angle);\n')
            else:
                L.append(f'{ind}Stage_DrawTex(&this->tex_{fbase}, &{v}_src, &{v}_dst, '
                         f'stage.camera.bzoom, stage.camera.angle);\n')
            if cond:
                L.append('\t}\n')
            L.append('\n')
        L.append('}\n')
    # Free
    L.append(f'\nvoid {back}_Free(StageBack *back)\n{{\n')
    L.append(f'\t{back} *this = ({back}*)back;\n\t\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        L.append(f'\t//Free {aid} archive\n\tMem_Free(this->arc_{aid});\n\t\n')
    L.append('\t//Free structure\n\tMem_Free(this);\n}\n')
    # New
    L.append(f'\nStageBack *{back}_New(void)\n{{\n')
    L.append(f'\t//Allocate background structure\n\t{back} *this = ({back}*)Mem_Alloc(sizeof({back}));\n')
    L.append('\tif (this == NULL)\n\t\treturn NULL;\n\t\n')
    L.append('\t//Set background functions\n')
    for layer, fn in LAYER_FNS.items():
        attr = {'bg': 'draw_bg', 'md': 'draw_md',
                'fg': 'draw_fg', 'hud': 'draw_hud'}[layer]
        if by_layer[layer]:
            L.append(f'\tthis->back.{attr} = {back}_{fn};\n')
        else:
            L.append(f'\tthis->back.{attr} = NULL;\n')
    L.append(f'\tthis->back.free = {back}_Free;\n')
    # static arcs grouped by path (per-act ARCs when items carry acts)
    groups, gorder = {}, []
    for (fbase, tbase, arc) in triplets:
        if arc not in groups:
            groups[arc] = []
            gorder.append(arc)
        groups[arc].append((fbase, tbase))
    if triplets:
        L.append('\t\n\t//Load background textures\n')
        for gi, arc in enumerate(gorder):
            var = 'arc_back' if gi == 0 else f'arc_back{gi + 1}'
            L.append(f'\tIO_Data {var} = IO_Read("{arc}");\n')
            for (fbase, tbase) in groups[arc]:
                L.append(f'\tGfx_LoadTex(&this->tex_{fbase}, Archive_Find({var}, "{tbase}.tim"), 0);\n')
            L.append(f'\tMem_Free({var});\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        sym = _cap(a.get('sym', aid))
        atable = a.get('animatable', f'{aid}_animatable')
        arc = a.get('arc') or _item_arc(a, arc_upper, def_arc)
        L.append(f'\t\n\t//Load {aid} textures\n')
        L.append(f'\tthis->arc_{aid} = IO_Read("{arc}");\n')
        for ti, tim in enumerate(a.get('tims', [f'{aid}0.tim'])):
            L.append(f'\tthis->arc_{aid}_ptr[{ti}] = Archive_Find(this->arc_{aid}, "{tim}");\n')
        for sfx, anim in a['_states']:
            L.append(f'\t\n\tAnimatable_Init(&this->{atable}{sfx}, {aid}_anim);\n')
            L.append(f'\tAnimatable_SetAnim(&this->{atable}{sfx}, {anim});\n')
            L.append(f'\tthis->{aid}_frame{sfx} = this->{aid}_tex_id{sfx} = 0xFF; //Force art load\n')
    L.append('\t\n\treturn (StageBack*)this;\n}\n')

    os.makedirs(output_dir, exist_ok=True)
    c_path = os.path.join(output_dir, f'{stage_name}.c')
    h_path = os.path.join(output_dir, f'{stage_name}.h')
    with open(c_path, 'w', encoding='utf-8') as f:
        f.write(''.join(L))
    with open(h_path, 'w', encoding='utf-8') as f:
        f.write(MPL + f'\n#ifndef PSXF_GUARD_{upper}_H\n#define PSXF_GUARD_{upper}_H\n\n'
                f'#include "../stage.h"\n\n//{_cap(stage_name)} functions\n'
                f'StageBack *{back}_New();\n\n#endif\n')
    return c_path, h_path


def _act_from_var(var):
    m = re.search(r'act(\d)', str(var or '').lower())
    return f'act{m.group(1)}' if m else None


# Placements played as ingame STR movies, not sprites:
# stem -> (lba field, has flag, note)
MOVIE_STEMS = {
    'all_stars_intro': ('str_asintro_lba', 'has_asintro', 'asintro.str (engine auto-plays at song step 0)'),
    'act_4_voiceline': ('str_act4_lba', 'has_act4', 'act4.str (played from Back_Stars_Event 4/14)'),
}

# hx-only placements whose own art was never packed: borrow an existing
# packed sheet (art, content and TIM all resolve from the substitute).
TIM_SUBST = {
    'act2_pipes_lgbf': 'pipelr',
    'act2_pipes_waryosh': 'pipelr',
}


def _find_source_png(folder_path, stem):
    """Case-insensitive stem search for a source PNG under folder/source."""
    srcdir = os.path.join(folder_path, 'source')
    if not os.path.isdir(srcdir):
        return None
    want = str(stem or '').lower()
    for root, _dirs, files in os.walk(srcdir):
        for fn in files:
            if fn.lower().endswith('.png') and os.path.splitext(fn)[0].lower() == want:
                return os.path.join(root, fn)
    return None


def hx_direct_items(placements, used_vars, folder_path, xml_index, pos_scale=0.1,
                    dst_max_w=STAGE_DST_MAX_W):
    """Items/actors for hx placements with no manifest element (e.g. the
    All_Stars_Intro actor, lgbf pipes, voiceline).

    Art resolves from <folder>/source (case-insensitive stem). Animated
    placements become actors built straight from the source XML atlas;
    frames are emitted in art px assuming the TIM is packed 1:1 from the
    source PNG - pack those TIMs or fix the sheets up afterwards.
    Returns (items, actors, char_notes, missing_tims).
    """
    items, actors, char_notes, missing_tims = [], [], [], []
    for var, p in placements.items():
        if var in used_vars:
            continue
        if p.get('kind') == 'character':
            char_notes.append({
                'var': var, 'character': p.get('character'),
                'x': p['x'] * pos_scale, 'y': p['y'] * pos_scale,
                'scroll': list(p['scroll_override'] or p['scroll']),
                'alpha': p.get('alpha'),
            })
            continue
        stem = os.path.splitext(os.path.basename(p['image']))[0]
        if stem.lower() in MOVIE_STEMS:
            _lba, _has, _note = MOVIE_STEMS[stem.lower()]
            print(f"  note: {var} plays as STR movie {_note} (no sprite emitted)")
            continue
        art_stem = TIM_SUBST.get(stem.lower(), stem)
        if art_stem != stem:
            print(f"  note: {var} borrows packed sheet '{art_stem}.tim' "
                  f"(no '{stem}.tim' packed)")
        art_path = _find_source_png(folder_path, art_stem)
        art = _png_size(art_path) if art_path else None
        content = _content_bbox(art_path) if art_path else None
        if art_path is None:
            print(f"  warning: {var}: no source art for '{stem}' "
                  f"(skipped, nothing drawable)", file=sys.stderr)
            continue
        base = {
            'name': var,
            'image': art_stem + '.png',
            'scroll': list(p['scroll_override'] or p['scroll']),
            'layer': 'hud' if p.get('hud') else 'bg',
            'hx_var': var,
            'hx_scale': list(p.get('scale', [1.0, 1.0])),
            'flip_x': bool(p.get('flip_x')),
            'visible': bool(p.get('visible', True)),
            'act': _act_from_var(var),
            'source': art_path,
            'hx_only': True,
        }
        if art:
            base['art'] = art
        if content:
            base['content'] = content
        if p.get('alpha') is not None:
            try:
                base['blend'] = {'mode': 0, 'opacity': int(round(float(p['alpha']) * 255))}
            except (TypeError, ValueError):
                pass
        # position: centered on the trimmed content when requested,
        # else placed
        try:
            dsx, dsy = float(base['hx_scale'][0]), float(base['hx_scale'][1])
        except (TypeError, ValueError, IndexError):
            dsx = dsy = 1.0
        cut = base.get('content') or {}
        if p.get('centered') and art:
            try:
                _cw, _ch = int(cut.get('w', art[0])), int(cut.get('h', art[1]))
                _cx, _cy = int(cut.get('x', 0)), int(cut.get('y', 0))
            except (TypeError, ValueError):
                _cw, _ch, _cx, _cy = art[0], art[1], 0, 0
            pos = [-(2 * _cx + _cw) * 0.25 * dsx / 2.0,
                   -(2 * _cy + _ch) * 0.25 * dsy / 2.0]
        else:
            pos = [p['x'] * pos_scale, p['y'] * pos_scale]
        base['position'] = _apply_adjust(pos, p.get('adjust'), pos_scale)
        hx_anims = list(p.get('hx_anims') or [])
        xml = xml_index.get(stem.lower()) if xml_index else None
        if hx_anims and xml and xml.get('defs'):
            # Direct actor from the source atlas (pack TIM 1:1 to match).
            defs = xml['defs']
            frames = []
            for d in defs:
                frames.append({
                    'tex': 0,
                    'src': [d['x'], d['y'], d['w'], d['h']],
                    'off': [round(d['fx'] * dsx), round(d['fy'] * dsy)],
                })
            groups = {}
            for n, d in enumerate(defs):
                groups.setdefault(d.get('prefix') or 'anim', []).append(n)
            anims_out, anim_dst = [], {}
            for pre, seq in groups.items():
                ha = None
                for cand in hx_anims:
                    cp = str(cand.get('prefix') or '').lower()
                    if cp and (cp == pre.lower() or cp in pre.lower() or pre.lower() in cp):
                        ha = cand
                        break
                if ha is not None and ha.get('fps'):
                    try:
                        speed = max(1, round(float(ha['fps']) / 12))
                    except (TypeError, ValueError):
                        speed = 2
                    looped = ha.get('looped', True)
                else:
                    speed, looped = 2, True
                anims_out.append({'speed': speed,
                                  'seq': list(seq) + ['ASCR_LOOP' if looped else 'ASCR_HOLD']})
                sizes = [(d['fw'], d['fh']) for d in (defs[n] for n in seq)
                         if d.get('fw') and d.get('fh')] or \
                        [(defs[n]['w'], defs[n]['h']) for n in seq]
                if sizes:
                    cw, ch = Counter(sizes).most_common(1)[0][0]
                    adw, adh = round(cw * 0.25 * dsx), round(ch * 0.25 * dsy)
                    adw, adh = _cap_dst(adw, adh, dst_max_w)
                    anim_dst[len(anims_out) - 1] = (adw, adh)
            ad = anim_dst.get(0)
            if p.get('centered') and ad:
                ix, iy = -ad[0] / 2.0, -ad[1] / 2.0
            else:
                ix, iy = p['x'] * pos_scale, p['y'] * pos_scale
            ix, iy = _apply_adjust([ix, iy], p.get('adjust'), pos_scale)
            ins = {'x': ix, 'y': iy,
                   'par': list(p['scroll_override'] or p['scroll']),
                   'layer': 'hud' if p.get('hud') else 'bg',
                   'anim': 0, 'visible': bool(p.get('visible', True))}
            if p.get('alpha') is not None:
                try:
                    ins['blend'] = {'mode': 0,
                                    'opacity': int(round(float(p['alpha']) * 255))}
                except (TypeError, ValueError):
                    pass
            aid = var if base['act'] is None else f"{var}_{base['act']}"
            x_names = {}
            for ha in hx_anims:
                kp = str(ha.get('prefix') or '').lower()
                for ni, (pre, _s) in enumerate(groups.items()):
                    kl = pre.lower()
                    if kp and (kp == kl or kp in kl or kl in kp):
                        x_names.setdefault(ha.get('name', pre), ni)
                        break
            actors.append({
                'name': aid,
                'act': base['act'],
                'layer': ins['layer'],
                'arc': None,
                'tims': [stem + '.tim'],
                'sym': aid.capitalize(),
                'scale': [dsx, dsy],
                'frames': frames,
                'animations': anims_out,
                'anim_dst': anim_dst,
                'instances': [ins],
                'hx_vars': [var],
                'anim_names': x_names,
                'needs_pack': True,
            })
            missing_tims.append(stem + '.tim')
        else:
            if hx_anims and not (xml and xml.get('defs')):
                base['note'] = 'animated placement but no source atlas; emitted static'
            if art_path is None:
                base['note'] = (base.get('note', '') + '; no source art found').strip('; ')
            items.append(base)
    return items, actors, char_notes, missing_tims


def generate_omni_split(stage_name, items, output_dir, extra=None, split=None, dst_max_w=STAGE_DST_MAX_W):
    """One Back_* file per act (each loads only its own ARC), or a single
    file. split=None auto-splits when items carry acts. Returns [(c, h)]."""
    acts = sorted(set(it.get('act') for it in items if it.get('act')))
    if split is None:
        split = bool(acts)
    if not split or not acts:
        c, h = generate_omni_files(stage_name, items, output_dir, extra, dst_max_w)
        return [(c, h)]
    noact = [it for it in items if not it.get('act')]
    out = []
    for act in acts:
        sub = [it for it in items if it.get('act') == act] + noact
        sub_name = f'{stage_name}_{act}'
        c, h = generate_omni_files(sub_name, sub, output_dir, extra, dst_max_w)
        out.append((c, h))
    return out


# ================= Merged stars emitter =================
# Single Back_Stars with every act, runtime visibility/opacity/position
# state, the Triggers Universal event table from stars.hx and tween/timer
# machinery on top of the engine's Tween_* / Animatable_* APIs.
# Hookup: call Back_Stars_Event(back, v1, v2) from the EVENTS_FLAG_TRIGGER
# chart-event path (see events.c) while the stars background is loaded.

STARS_TW_MAX = 40
STARS_TM_MAX = 8

# Additional icon slots (drawn from hud1 in DrawHUD, bump-synced).
# LG plays normal notes, W4R gf-sing notes, Y0SH yoshi notes, all together
# on as-bud notes (bounce follows the beat bump; per-hit sync is a TODO).
STARS_ICONS = {'ACT4_0': 0, 'ACT4_1': 1, 'LG': 2, 'W4R': 3, 'Y0SH': 4}
STARS_ICON_RECTS = [
    (72, 216, 36, 36),    # ACT4_0 (user-defined)
    (108, 216, 36, 36),   # ACT4_1 (user-defined)
    (0, 0, 32, 32),       # LG (TODO: set rect in hud1)
    (0, 0, 32, 32),       # W4R (TODO: set rect in hud1)
    (0, 0, 32, 32),       # Y0SH (TODO: set rect in hud1)
]
STARS_ICON_POS = [(48, 32), (88, 32), (272, 40), (272, 80), (272, 120)]

# Haxe easing -> engine Eases (nearest available; approximation noted).
EASE_MAP = {
    'linear': 'EASING_LINEAR',
    'quadin': 'EASING_QUAD_IN', 'quadout': 'EASING_QUAD_OUT',
    'quadinout': 'EASING_QUAD_IN_OUT',
    'cubein': 'EASING_QUAD_IN', 'cubeout': 'EASING_QUAD_OUT',
    'cubeinout': 'EASING_QUAD_IN_OUT',
    'expoin': 'EASING_QUAD_IN', 'expoout': 'EASING_QUAD_OUT',
    'circin': 'EASING_QUAD_IN', 'circout': 'EASING_QUAD_OUT',
    'sinein': 'EASING_QUAD_IN', 'sineout': 'EASING_QUAD_OUT',
}

# Triggers Universal table, transcribed from stars.hx onEvent.
# Targets: hx placement vars, overlays (blackBar, whiteFlash, flash),
# cameras (camfollow.x/y, camgame.zoom, camhud_alpha, camhud_oy).
# Ops: vis/op/play/set/rel/tw/twrel/timer/flash/swap/pchar/snapcam/cmt,
# flashcond (flash only when stage.prefs.flash), then-chains, delay.
STARS_EVENTS = [
    ((1, 1), [
        ('vis', 'camhud', False),
        ('op', 'blackBar', 255),
        ('cmt', "asintro.str plays via engine songswap (Str_PlayFileEx), no sprite"),
    ]),
    ((1, 2), [
        ('flash', 'RED', 0.8),
        ('vis', 'camhud', True),
        ('op', 'blackBar', 0),
        ('vis', 'act1Fog', True),
    ]),
    ((0, 0), [
        ('vis', 'act1Fog', False),
        ('op', 'act2IntroGF', 255),
        ('play', 'act2introgf_act1', 'idle'),
        ('tw', 'act2IntroGF', 'sx', 0.01, 3.0, 'expoout'),
        ('tw', 'act2IntroGF', 'sy', 0.01, 3.0, 'expoout'),
        ('twrel', 'act2IntroGF', 'y', -400, 3.0, 'circout'),
        ('tw', 'act2IntroGF', 'angle', 5, 3.0, 'expoout'),
    ]),
    ((0, 1), [
        ('tw', 'act2IntroGF', 'op', 0, 0.6, 'linear'),
    ]),
    ((0, 2), [
        ('op', 'act2IntroEyes', 255),
        ('play', 'act2introeyes_act1', 'idle'),
        ('tw', 'act2IntroEyes', 'sx', 1.8, 0.8, 'expoin'),
        ('tw', 'act2IntroEyes', 'sy', 1.8, 0.8, 'expoin'),
        ('twrel', 'act2IntroEyes', 'x', -185, 0.8, 'expoin'),
        ('tw', 'act2IntroEyes', 'y', 120, 0.8, 'circout'),
    ]),
    ((0, 3), [
        ('tw', 'blackBar', 'op', 0, 0.7, 'expoout'),
        ('tw', 'act2IntroEyes', 'op', 0, 0.2, 'expoout'),
        ('tw', 'act2Fog', 'op', 178, 0.7, 'expoout'),
        ('vis', 'act2IntroEyes', False),
        ('vis', 'act2IntroGF', False),
        ('vis', 'camhud', True),
        ('cmt', "setVar dadZoom 0.6, posValDad [520,350] (FNF camera vars)"),
    ]),
    ((2, 0), [
        ('cmt', "titles: All-Stars (Act 2) / Sandi ft. iKenny"),
        ('op', 'blackBar', 255),
        ('op', 'camhud_alpha', 0),
        ('swap', 1, 'omega'),
        ('swap', 0, 'bf_behind'),
        ('cmt', "dad.x=320 y=-130 scroll 0.5; gf.visible=false; dadGroup reorder (engine chars)"),
        ('cmt', "act1Stage removed except fog/intro handling below"),
        ('vis', 'act1Stat', False), ('vis', 'act1Sky', False),
        ('vis', 'act1Skyline', False), ('vis', 'act1Buildings', False),
        ('vis', 'act1Floor', False), ('vis', 'act1FG', False),
        ('vis', 'act1Gradient', False),
        ('op', 'act2Stat', 255), ('op', 'act2Sky', 255),
        ('op', 'act2PipesFar', 255), ('op', 'act2Gradient', 255),
        ('op', 'act2PipesMiddle', 255), ('op', 'act2PipesClose', 255),
        ('op', 'act2LPipe', 255), ('op', 'act2WPipe', 255),
        ('op', 'act2YPipe', 255), ('op', 'act2BFPipe', 255),
        ('op', 'act2Fog', 255),
        ('op', 'whiteFlash', 0),
    ]),
    ((2, 1), [
        ('cmt', "LG.alpha=1; posValGF (engine char LG)"),
        ('icon', 'LG', 1),
        ('twrel', 'act2LPipe', 'y', -800, 2.0, 'circout'),
        ('cmt', "LG.y -800; act2Sky.velocity.x -> 10 (engine/char ops)"),
    ]),
    ((2, 2), [
        ('cmt', "posValDad/bfZoom/dadZoom vars; w4r.alpha=1 (engine char)"),
        ('icon', 'W4R', 1),
        ('twrel', 'act2WPipe', 'y', -800, 2.0, 'circout'),
    ]),
    ((2, 3), [
        ('cmt', "y0sh.alpha=1 (engine char)"),
        ('icon', 'Y0SH', 1),
        ('cmt', "act2Sky.velocity.x -> -700 (scroll backdrop)"),
        ('twrel', 'act2YPipe', 'y', -800, 2.0, 'circout'),
    ]),
    ((2, 4), [
        ('tw', 'blackBar', 'op', 255, 0.8, 'quadinout'),
        ('tw', 'act2Fog', 'op', 0, 0.8, 'quadinout'),
        ('tw', 'camhud_alpha', 'op', 0, 3.6, 'quadinout'),
        ('cmt', "camHUD angle -> 15 (no hud-rotate support)"),
        ('tw', 'camhud_oy', 'op', 500, 3.6, 'quadin'),
    ]),
    ((2, 5), [
        ('pchar', 'dad', 'scream'),
        ('cmt', "camMove off (FNF var)"),
        ('timer', 1.1, [('cmt', "camMove on (FNF var)")]),
        ('timer', 0.2, [('cmt', "Screen Shake 0.8/0.01 (chart-driven)")]),
        ('tw', 'camfollow', 'y', -470, 0.8, 'cubeout'),
        ('cmt', "camGame.zoom -> dadZoom+0.5 (unresolvable FNF var)"),
    ]),
    ((2, 6), [
        ('cmt', "camMove off (FNF var)"),
        ('tw', 'camfollow', 'y', 130, 0.6, 'quadout'),
        ('tw', 'camgame', 'zoom', 0.9, 0.6, 'quadout'),
    ]),
    ((2, 7), [
        ('cmt', "dad.visible=false (engine char)"),
    ]),
    ((2, 8), [
        ('twrel', 'act2Sky', 'x', -75, 0.35, 'quadout'),
        ('flashcond', 'WHITE', 0.35),
    ]),
    ((3, 0), [
        ('cmt', "titles: All-Stars (Act 3); swaps bfASsad/gx; camera vars; dad/bf placement (engine)"),
        ('swap', 0, 'bfASsad'),
        ('swap', 1, 'gx'),
        ('icon', 'LG', 0), ('icon', 'W4R', 0), ('icon', 'Y0SH', 0),
        ('op', 'act3Stat', 255), ('op', 'act3Hills', 255),
        ('op', 'act3UltraArm', 255), ('op', 'act3UltraBody', 255),
        ('op', 'act3UltraHead1', 255),
        ('op', 'act3UltraPupils', 255),
        ('op', 'act3BFPipe', 255), ('op', 'act3Spotlight', 178),
        ('op', 'act2Stat', 0), ('op', 'act2Sky', 0),
        ('op', 'act2PipesFar', 0), ('op', 'act2Gradient', 0),
        ('op', 'act2PipesMiddle', 0), ('op', 'act2PipesClose', 0),
        ('op', 'act2LPipe', 0), ('op', 'act2WPipe', 0),
        ('op', 'act2YPipe', 0), ('op', 'act2BFPipe', 0),
        ('op', 'act2Fog', 0),
        ('cmt', "y0sh/LG/w4r/gf hidden (engine chars)"),
        ('pchar', 'bf', 'cut'),
        ('op', 'act3Fog', 0),
        ('tw', 'act3Fog', 'op', 178, 1.0, 'quadin'),
        ('tw', 'blackBar', 'op', 0, 1.0, 'quadout'),
        ('tw', 'camfollow', 'x', -800, 3.2, 'quadinout', 'delay', 1.6),
        ('tw', 'camfollow', 'y', 400, 3.2, 'quadinout', 'delay', 1.6),
        ('tw', 'camgame', 'zoom', 0.6, 3.2, 'quadout', 'delay', 1.6),
    ]),
    ((3, 1), [
        ('cmt', "dad.y +900 (engine char)"),
        ('tw', 'act3Spotlight', 'op', 0, 3.2, 'quadinout'),
    ]),
    ((3, 2), [
        ('cmt', "posValDad/bfZoom vars reset (FNF vars)"),
    ]),
    ((3, 3), [
        ('play', 'headp_act3', 'sing'),
    ]),
    ((3, 4), [
        ('vis', 'act3UltraHead1', False),
        ('op', 'act3UltraHead2', 255),
        ('play', 'act3ultrahead2_act3', 'sing'),
        ('play', 'body_act3', 'change'),
        ('cmt', "posVal/dadMove/bfMove/camMoveZoom vars (FNF vars)"),
        ('set', 'camgame', 'zoom', 0.5),
        ('tw', 'camgame', 'zoom', 0.5, 0.8, 'cubeinout'),
        ('cmt', "defaultCamZoom 0.5 (engine song var)"),
    ]),
    ((3, 5), [
        ('cmt', "camHUD.angle = 0 (no hud-rotate support)"),
        ('set', 'camhud_oy', 'op', 0),
        ('tw', 'camhud_alpha', 'op', 255, 2.4, 'quadinout'),
    ]),
    ((3, 6), [
        ('vis', 'act3UltraPupils', False),
    ]),
    ((3, 7), [
        ('cmt', "camMove off (FNF var)"),
        ('play', 'act3ultrahead2_act3', 'laugh'),
        ('tw', 'camhud_alpha', 'op', 0, 1.0, 'quadinout'),
        ('tw', 'camfollow', 'y', 750, 1.6, 'quadinout', 'then', [
            ('tw', 'act3Fog', 'op', 0, 0.35, 'quadinout', 'then', [
                ('tw', 'camgame', 'zoom', 8, 0.35, 'expoin', 'then', [
                    ('op', 'blackBar', 255),
                ]),
            ]),
        ]),
    ]),
    ((4, 0), [
        ('cmt', "titles: All-Stars (Act 4); camera vars (FNF vars)"),
        ('swap', 0, 'bf_ultrafinale'),
        ('swap', 1, 'mario_ultra2'),
        ('cmt', "dadGroup/boyfriendGroup shifts (engine chars)"),
        ('cmt', "act4Floaters spawner: random floating-objects drift x -> -450 (not auto-spawned; obj_act4 covers the art)"),
        ('vis', 'act3Stat', False), ('vis', 'act3Hills', False),
        ('vis', 'act3UltraArm', False), ('vis', 'act3UltraBody', False),
        ('vis', 'act3UltraHead1', False), ('vis', 'act3UltraPupils', False),
        ('vis', 'act3BFPipe', False), ('vis', 'act3Spotlight', False),
        ('vis', 'act3Fog', False),
        ('op', 'act4Stat', 255), ('op', 'act4Ripple', 255),
        ('op', 'act4Pipe1', 255),
        ('cmt', "dad.visible=true (engine char); act4Intro inserted to draw order (drawn late-hud)"),
    ]),
    ((4, 1), [
        ('cmt', "posValBF/bfZoom vars; uiGroup alpha (engine UI)"),
        ('tw', 'blackBar', 'op', 255, 1.6, 'quadinout'),
        ('tw', 'camfollow', 'x', 720, 1.6, 'quadinout', 'then', [
            ('rel', 'camfollow', 'x', 40), ('rel', 'camfollow', 'y', -250),
        ]),
        ('tw', 'camfollow', 'y', 480, 1.6, 'quadinout'),
        ('cmt', "camGame.zoom -> bfZoom (unresolvable FNF var)"),
    ]),
    ((4, 2), [
        ('op', 'act4Stat', 0), ('op', 'act4Ripple', 0),
        ('op', 'act4Pipe1', 0),
        ('op', 'act4Pipe2', 255), ('op', 'act4Memory1', 255),
        ('op', 'act4Memory2', 255), ('op', 'act4Spotlight', 64),
        ('cmt', "dad.visible=false (engine char); act4SpawnNum=1"),
        ('cmt', "floaters tint (no live floaters)"),
        ('swap', 0, 'bf_ultrafinale2'),
        ('cmt', "posValBF/bfZoom vars"),
        ('tw', 'blackBar', 'op', 0, 0.8, 'quadinout'),
        ('cmt', "act4Spotlight inserted after boyfriendGroup (draw order note)"),
    ]),
    ((4, 3), [
        ('cmt', "bfZoom var"),
        ('tw', 'act4Spotlight', 'op', 255, 20.0, 'linear'),
        ('twrel', 'act4Memory1', 'y', -300, 9.0, 'linear'),
        ('tw', 'act4Memory1', 'op', 102, 4.5, 'quadin', 'then', [
            ('tw', 'act4Memory1', 'op', 0, 4.5, 'quadout'),
        ]),
    ]),
    ((4, 4), [
        ('twrel', 'act4Memory2', 'y', 300, 9.0, 'linear'),
        ('tw', 'act4Memory2', 'op', 102, 4.5, 'quadin', 'then', [
            ('tw', 'act4Memory2', 'op', 0, 4.5, 'quadout'),
        ]),
    ]),
    ((4, 5), [
        ('cmt', "camMoveZoom off (FNF var)"),
        ('tw', 'camgame', 'zoom', 0.5, 0.8, 'quadinout', 'then', [
            ('cmt', "act4SpawnNum=4 (spawner var)"),
            ('tw', 'camgame', 'zoom', 1.2, 0.8, 'cubein'),
        ]),
    ]),
    ((4, 6), [
        ('cmt', "uiGroup alpha (engine UI); floaters tint (no live floaters)"),
        ('flash', 'WHITE', 0.8),
        ('swap', 0, 'bf_ultrafinale3'),
        ('swap', 1, 'mario_ultra3'),
        ('cmt', "defaultCamZoom 1.05 (engine song var)"),
        ('cmt', "boyfriendGroup/dadGroup shifts (engine chars)"),
        ('op', 'act4Stat', 255), ('op', 'act4Ripple', 255),
        ('op', 'act4Pipe2', 255),
        ('op', 'act4Memory1', 0), ('op', 'act4Memory2', 0),
        ('vis', 'act4Pipe1', False), ('vis', 'act4Spotlight', False),
        ('rel', 'act4Ripple', 'x', 300), ('rel', 'act4Ripple', 'y', 75),
        ('rel', 'act4Stat', 'x', 150), ('rel', 'act4Stat', 'y', 75),
        ('cmt', "posVal snapshots (FNF vars)"),
        ('tw', 'camfollow', 'x', 720, 0.1, 'linear'),
        ('tw', 'camfollow', 'y', 480, 0.1, 'linear'),
        ('cmt', "act4Lightning inserted after boyfriendGroup (draw order note)"),
    ]),
    ((4, 7), [
        ('flash', 'RED', 1.0),
        ('op', 'whiteFlash', 255),
        ('icon', 'ACT4_0', 1), ('icon', 'ACT4_1', 1),
        ('play', 'dead_act4', 'die'),
        ('op', 'act4DeadBF', 255),
        ('op', 'act4GameOver', 0),
        ('vis', 'camhud', False),
        ('cmt', "camMove off; groups hidden (engine chars/layers)"),
        ('vis', 'act3Fog', False),
        ('vis', 'act4Lightning', False),
        ('vis', 'act4Stat', False), ('vis', 'act4Ripple', False),
        ('vis', 'act4Pipe1', False),
        ('vis', 'act4Pipe2', False), ('vis', 'act4Memory1', False),
        ('vis', 'act4Memory2', False), ('vis', 'act4Spotlight', False),
        ('timercancel',),
        ('cmt', "extraTimers cancelled"),
        ('cmt', "camMoveZoom/bfZoom/defaultCamZoom/camZooming vars"),
        ('set', 'camgame', 'zoom', 0.7),
    ]),
    ((4, 8), [
        ('tw', 'camgame', 'zoom', 0.25, 7.2, 'quadin'),
        ('tw', 'act4DeadBF', 'op', 0, 4.8, 'quadin'),
    ]),
    ((4, 9), [
        ('tw', 'act4GameOver', 'op', 255, 4.8, 'quadinout'),
    ]),
    ((4, 10), [
        ('tw', 'blackBar', 'op', 255, 4.8, 'quadinout'),
    ]),
    ((4, 11), [
        ('cmt', "act4SpawnNum=3 (spawner var)"),
    ]),
    ((4, 12), [
        ('cmt', "act4SpawnNum=2 (spawner var)"),
    ]),
    ((4, 13), [
        ('tw', 'camgame', 'zoom', 1.1, 0.8, 'cubein'),
        ('tw', 'camfollow', 'x', 1150, 0.8, 'cubein', 'then', [
            ('set', 'camfollow', 'x', 1000), ('set', 'camfollow', 'y', 425),
        ]),
        ('tw', 'camfollow', 'y', 475, 0.8, 'cubein'),
    ]),
    ((4, 14), [
        ('movie', 'act4'),
    ]),
    ((4, 15), [
        ('cmt', "posVal snapshots (FNF vars)"),
        ('snapcam', 570, 440),
        ('cmt', "defaultCamZoom 1 (engine song var)"),
        ('cmt', "onSectionHit/opponentNoteHit lua calls"),
        ('tw', 'blackBar', 'op', 0, 0.7, 'quadout'),
        ('tw', 'act3Fog', 'op', 178, 0.7, 'quadout'),
        ('op', 'camhud_alpha', 255),
        ('icon', 'ACT4_0', 0), ('icon', 'ACT4_1', 0),
    ]),
]


def _merged_act_num(act):
    try:
        return int(str(act or '').lower().replace('act', '') or 0)
    except ValueError:
        return 0


_FLASH_COLORS = {'RED': (255, 0, 0), 'WHITE': (255, 255, 255),
                 'BLACK': (0, 0, 0)}


def _ev_norm_ops(ops, reg):
    """Normalize event ops, registering chained/timer children once.
    Returns new op list using 'twx'/'twr'/'timer_id' (ids, no nesting)."""
    out = []
    for op in ops or []:
        if not isinstance(op, tuple) or not op:
            continue
        kind = op[0]
        if kind in ('tw', 'twrel'):
            _t, _f = op[1], op[2]
            _v, _dur, _ease = op[3], op[4], op[5]
            then, delay = [], None
            if 'then' in op:
                try:
                    then = op[op.index('then') + 1]
                except (ValueError, IndexError):
                    then = []
            if 'delay' in op:
                try:
                    delay = op[op.index('delay') + 1]
                except (ValueError, IndexError):
                    delay = None
            entry = ('twr' if kind == 'twrel' else 'twx', _t, _f, _v, _dur, _ease,
                     reg(list(then)) if then else -1)
            if delay is not None:
                out.append(('timer_id', delay, reg([entry])))
            else:
                out.append(entry)
        elif kind == 'timer':
            _dur = op[1]
            _do = list(op[2]) if len(op) > 2 and isinstance(op[2], list) else []
            out.append(('timer_id', _dur, reg(_do)))
        else:
            out.append(op)
    return out


def _ev_emit_ops(ops, varmap, aid_of, act_id, ind, warnings):
    """Emit C lines for event ops. Returns list of lines."""
    out = []
    for op in ops or []:
        if not isinstance(op, tuple) or not op:
            continue
        kind = op[0]
        if kind == 'cmt':
            out.append(f'{ind}// {op[1]}\n')
        elif kind == 'vis':
            fields = _ev_fields(op[1], varmap, aid_of)
            if fields is None or 'vis' not in fields:
                out.append(f'{ind}// TODO: visible {op[2]} on unknown target {op[1]}\n')
                warnings.append(str(op[1]))
            else:
                out.append(f'{ind}' + _ev_set_line(fields['vis'][0], 'bool', op[2]) + '\n')
        elif kind in ('op', 'set'):
            # ('op'|'set', target, field_or_value, [value])
            if kind == 'op':
                _t, _f, _v = op[1], 'op', op[2]
            else:
                _t, _f, _v = op[1], op[2], op[3]
            fields = _ev_fields(_t, varmap, aid_of)
            if fields is None or _f not in fields:
                out.append(f'{ind}// TODO: set {_t}.{_f} = {_v} (unresolved)\n')
                warnings.append(str(_t))
            else:
                lval, fkind = fields[_f]
                out.append(f'{ind}' + _ev_set_line(lval, fkind, _v) + '\n')
        elif kind == 'rel':
            _t, _f, _v = op[1], op[2], op[3]
            fields = _ev_fields(_t, varmap, aid_of)
            if fields is None or _f not in fields:
                out.append(f'{ind}// TODO: rel {_t}.{_f} += {_v} (unresolved)\n')
                warnings.append(str(_t))
            else:
                lval, fkind = fields[_f]
                out.append(f'{ind}' + _ev_rel_line(lval, fkind, _v) + '\n')
        elif kind == 'play':
            out.extend(_ev_play_lines(op[1], op[2], aid_of, ind))
        elif kind == 'snapcam':
            out.append(f'{ind}stage.camera.tx = {_fxd(op[1])};\n')
            out.append(f'{ind}stage.camera.ty = {_fxd(op[2])};\n')
        elif kind in ('twx', 'twr'):
            # Normalized chained tween: ('twx'|'twr', target, field, to,
            # dur, ease, then_id). No registration happens here.
            _t, _f = op[1], op[2]
            _v, _dur, _ease = op[3], op[4], op[5]
            _then = op[6] if len(op) > 6 else -1
            fields = _ev_fields(_t, varmap, aid_of)
            if fields is None or _f not in fields or fields[_f][1] != 'fixed':
                out.append(f'{ind}// TODO: tween {_t}.{_f} (unresolved)\n')
                warnings.append(str(_t))
                continue
            lval = fields[_f][0]
            if kind == 'twr':
                out.append(f'{ind}Stars_TweenRel(this, &{lval}, {_fxd(_v)}, {_fxd(_dur)}, {_ev_ease(_ease)}, {_then});\n')
            else:
                out.append(f'{ind}Stars_Tween(this, &{lval}, {_fxd(_v)}, {_fxd(_dur)}, {_ev_ease(_ease)}, {_then});\n')
        elif kind in ('tw', 'twrel', 'timer'):
            # Raw chained ops must be normalized before emission (see
            # _ev_norm_ops); reaching here means a missed normalization.
            out.append(f'{ind}// TODO: unnormalized chained op {op[0]} (fix generator)\n')
            warnings.append(f'unnormalized-{op[0]}')
        elif kind == 'timer_id':
            out.append(f'{ind}Stars_Timer(this, {_fxd(op[1])}, {op[2]});\n')
        elif kind == 'icon':
            _idx = STARS_ICONS.get(str(op[1]).upper())
            if _idx is None:
                out.append(f'{ind}// TODO: icon {op[1]} (unknown slot)\n')
                warnings.append(str(op[1]))
            else:
                out.append(f'{ind}this->icon_vis[{_idx}] = {1 if op[2] else 0};\n')
        elif kind == 'movie':
            _which = str(op[1]).lower()
            if _which == 'act4':
                out.append(f'{ind}if (stage.has_act4) Str_PlayFile(&stage.str_act4_lba);\n')
            else:
                out.append(f'{ind}if (stage.has_asintro) Str_PlayFile(&stage.str_asintro_lba);\n')
        elif kind == 'timercancel':
            out.append(f'{ind}for (int _ti = 0; _ti < {STARS_TM_MAX}; _ti++) this->ev_tmon[_ti] = 0;\n')
        elif kind in ('flash', 'flashcond'):
            color = _FLASH_COLORS.get(str(op[1]).upper(), (255, 255, 255))
            _dur = op[2] if len(op) > 2 else 0.8
            pre = f'{ind}if (stage.prefs.flash) ' if kind == 'flashcond' else ind
            # flash overlay shows, then a timer hides it again
            hide = act_id([('set', 'flash', 'op', 0)])
            out.append(f'{pre}{{\n')
            out.append(f'{ind}\tthis->flash_r = {color[0]};\n')
            out.append(f'{ind}\tthis->flash_g = {color[1]};\n')
            out.append(f'{ind}\tthis->flash_b = {color[2]};\n')
            out.append(f'{ind}\tthis->flash_a = FIXED_DEC(255,1);\n')
            out.append(f'{ind}\tStars_Timer(this, {_fxd(_dur)}, {hide});\n')
            out.append(f'{ind}}}\n')
        elif kind == 'swap':
            slot, name = op[1], op[2]
            out.append(f'{ind}if (CharMap_GetCharacterByName("{name}") != NULL)\n')
            out.append(f'{ind}\tStage_QueueCharacterSwap({slot}, CharMap_GetCharacterByName("{name}"));\n')
            out.append(f'{ind}else\n')
            out.append(f'{ind}\tStage_QueueCharacterSwap({slot}, CharMap_GetCharacterByName(STARS_FALLBACK_CHAR)); '
                       '// placeholder while the real character is missing\n')
        elif kind == 'pchar':
            who = {'dad': 'opponent', 'bf': 'player', 'gf': 'gf'}.get(str(op[1]).lower(), 'opponent')
            out.append(f'{ind}if (stage.{who} != NULL && stage.{who}->set_anim != NULL)\n')
            out.append(f'{ind}\tstage.{who}->set_anim(stage.{who}, CharMap_GetAnimationByName("{op[2]}", ""));\n')
        else:
            out.append(f'{ind}// TODO: unhandled op {op}\n')
    return out


def _merged_act_id(actions, ops):
    actions.append(list(ops) if isinstance(ops, list) else [])
    return len(actions) - 1


def _merged_emit_pump(back):
    out = [f'\nstatic void Stars_Pump(Back_Stars *this)\n{{\n']
    out.append('\tif (stage.song_beat != this->beat_last)\n\t{\n')
    out.append('\t\tthis->beat_last = stage.song_beat;\n')
    out.append('\t\tStars_Beat(this, stage.song_beat);\n\t}\n')
    out.append('\tint i;\n')
    out.append(f'\tfor (i = 0; i < {STARS_TW_MAX}; i++) {{\n')
    out.append('\t\tif (this->ev_tw[i].value_pointer == NULL) continue;\n')
    out.append('\t\tTween_Tick(&this->ev_tw[i]);\n')
    out.append('\t\tif (this->ev_tw[i].elapsed_time >= this->ev_tw[i].duration && this->ev_then[i] >= 0 && !this->ev_done[i]) {\n')
    out.append('\t\t\tthis->ev_done[i] = 1;\n')
    out.append('\t\t\tStars_Action(this, this->ev_then[i]);\n')
    out.append('\t\t}\n\t}\n')
    out.append(f'\tfor (i = 0; i < {STARS_TM_MAX}; i++) {{\n')
    out.append('\t\tif (!this->ev_tmon[i]) continue;\n')
    out.append('\t\tthis->ev_tm[i] -= timer_dt;\n')
    out.append('\t\tif (this->ev_tm[i] <= 0) { this->ev_tmon[i] = 0; Stars_Action(this, this->ev_tmid[i]); }\n')
    out.append('\t}\n}\n')
    return out


def _merged_emit_event(back, norm_events, varmap, aid_of):
    out = [f'\nvoid {back}_Event(StageBack *back, int v1, int v2)\n{{\n']
    out.append(f'\t{back} *this = ({back}*)back;\n\t\n')
    out.append('\tswitch (v1)\n\t{\n')
    cur1 = None
    warnings = []
    for (v1, v2), ops in norm_events:
        if v1 != cur1:
            if cur1 is not None:
                out.append('\t\tbreak;\n\t}\n')
            out.append(f'\tcase {v1}:\n\t\tswitch (v2)\n\t\t{{\n')
            cur1 = v1
        out.append(f'\t\tcase {v2}:\n\t\t{{\n')
        out.extend(_ev_emit_ops(ops, varmap, aid_of, lambda o: None, '\t\t\t', warnings))
        out.append('\t\t\tbreak;\n\t\t}\n')
    if cur1 is not None:
        out.append('\t\tbreak;\n\t}\n')
    out.append('\t\tdefault:\n\t\t\tbreak;\n\t}\n')
    # cancel-all-timers marker used by (4,7): disarm every timer slot
    out.append('}\n')
    out.append('\nvoid %s_SetAct(StageBack *back, u8 act)\n{\n' % back)
    out.append(f'\t(({back}*)back)->act = act;\n}}\n')
    for w in sorted(set(warnings)):
        print(f"  warning: merged event target unresolved: '{w}'", file=sys.stderr)
    return out


def _merged_emit_actions(back, actions, varmap, aid_of):
    # Actions are fully normalized before emission (see _ev_norm_ops), so
    # this is a plain bounded loop with no registration inside.
    out = [f'\nstatic void Stars_Action(Back_Stars *this, int id)\n{{\n']
    out.append('\tswitch (id)\n\t{\n')
    for idx, ops in enumerate(actions):
        out.append(f'\tcase {idx}:\n\t{{\n')
        out.extend(_ev_emit_ops(ops, varmap, aid_of, lambda o: None, '\t\t', []))
        out.append('\t\tbreak;\n\t}\n')
    out.append('\tdefault:\n\t\tbreak;\n\t}\n}\n')
    return out


def _merged_static_info(it, dst_max_w):
    """(src_list, dw, dh) draw geometry for a merged static."""
    src = it.get('src')
    if src and len(src) >= 4:
        sw, sh = src[2], src[3]
        return [src[0], src[1], src[2], src[3]], sw, sh
    art = it.get('art')
    if art and len(art) >= 2:
        try:
            hxs = it.get('hx_scale', [1.0, 1.0])
            hsx = float(hxs[0])
        except (TypeError, ValueError, IndexError):
            hsx = 1.0
        content = it.get('content') or {}
        try:
            cw, ch = int(content['w']), int(content['h'])
            cx, cy = int(content.get('x', 0)), int(content.get('y', 0))
        except (TypeError, ValueError, KeyError):
            cw = ch = 0
            cx = cy = 0
        if cw > 0 and ch > 0:
            # Transparency cut: draw the content, not the padding.
            dw, dh = round(cw * 0.25 * hsx), round(ch * 0.25 * hsx)
        else:
            dw, dh = round(art[0] * 0.25 * hsx), round(art[1] * 0.25 * hsx)
        dw, dh = _cap_dst(dw, dh, dst_max_w)
        return [cx, cy, cw or dw, ch or dh] if cw > 0 and ch > 0 else [0, 0, dw, dh], dw, dh
    size = it.get('size')
    if size and len(size) >= 2:
        return [0, 0, size[0], size[1]], size[0], size[1]
    return [0, 0, 256, 256], 256, 256


def _merged_draw_member(back, stage_name, kind, payload, st, dst_max_w, hud=False):
    out = []
    if kind == 's':
        it = payload
        fb = it['_fld']
        act = _merged_act_num(it.get('act'))
        if act:
            out.append(f'\tif (this->act == {act})\n\t{{\n')
            ind = '\t\t'
        else:
            out.append('\t{\n')
            ind = '\t\t'
        if hud:
            out.append(f'{ind}if (!this->hud_visible) {{}} else\n{ind}{{\n')
            indh = ind + '\t'
            opexpr = (f'(u8)((int)(this->op_{fb} >> FIXED_SHIFT) * '
                      f'(int)(this->hud_alpha >> FIXED_SHIFT) / 255)')
        else:
            indh = ind
            opexpr = f'(u8)(this->op_{fb} >> FIXED_SHIFT)'
        out.append(f'{indh}u8 _o = {opexpr};\n')
        out.append(f'{indh}if (this->vis_{fb} && _o > 0)\n{indh}{{\n')
        src, _dw, _dh = _merged_static_info(it, dst_max_w)
        out.append(f'{indh}\tRECT _src = {{{src[0]}, {src[1]}, {src[2]}, {src[3]}}};\n')
        par = it.get('scroll', [1, 1])
        for pl in _par_lines(par, indh + '\t'):
            key = 0 if 'fx' in pl else 1
            if st['cur'][key] != pl:
                out.append(pl + '\n')
                st['cur'][key] = pl
        posx = f'this->x_{fb}' + (' + this->hud_ox' if hud else '') + (' - fx' if float(par[0]) != 0 else '')
        posy = f'this->y_{fb}' + (' + this->hud_oy' if hud else '') + (' - fy' if len(par) > 1 and float(par[1]) != 0 else '')
        out.append(f'{indh}\tRECT_FIXED _dst = {{{posx},\n')
        out.append(f'{indh}\t\t{posy},\n')
        out.append(f'{indh}\t\t{_fxd(_dw)},\n{indh}\t\t{_fxd(_dh)}\n{indh}\t}};\n')
        bl = it.get('blend') if isinstance(it.get('blend'), dict) else {}
        mode = bl.get('mode', 0)
        flip = it.get('flip_x', False)
        tex = f'this->tex_{_field_base(it)}'
        if mode:
            out.append(f'{indh}\tStage_BlendTexColOpacity(&{tex}, &_src, &_dst, stage.camera.bzoom, stage.camera.angle, 255, 255, 255, {mode}, _o);\n')
        elif flip:
            out.append(f'{indh}\tif (_o >= 255)\n')
            out.append(f'{indh}\t\tStage_DrawTex_FlipX(&{tex}, &_src, &_dst, stage.camera.bzoom, stage.camera.angle);\n')
            out.append(f'{indh}\telse\n')
            out.append(f'{indh}\t\tStage_DrawTexAll(&{tex}, &_src, &_dst, stage.camera.bzoom, stage.camera.angle, 0, 255, 255, 255, _o, 1, 0, 0);\n')
        else:
            out.append(f'{indh}\tif (_o >= 255)\n')
            out.append(f'{indh}\t\tStage_DrawTex(&{tex}, &_src, &_dst, stage.camera.bzoom, stage.camera.angle);\n')
            out.append(f'{indh}\telse\n')
            out.append(f'{indh}\t\tStage_DrawTexOpacity(&{tex}, &_src, &_dst, stage.camera.bzoom, stage.camera.angle, _o);\n')
        out.append(f'{indh}}}\n')
        if hud:
            out.append(f'{ind}}}\n')
        out.append('\t}\n' if act else '}\n')
    else:
        a, ins, _op0 = payload
        aid = _sanitize(a.get('name', 'actor'))
        sym = _cap(a.get('sym', aid))
        fnbase = a.get('fnbase', f'{_cap(stage_name)}_{aid}')
        atable = a.get('animatable', f'{aid}_animatable')
        sfx, _anim = _inst_state(a, ins)
        act = _merged_act_num(a.get('act'))
        ii = 0
        try:
            ii = (a.get('instances') or []).index(ins)
        except ValueError:
            pass
        if act:
            out.append(f'\tif (this->act == {act})\n\t{{\n')
            ind = '\t\t'
        else:
            out.append('\t{\n')
            ind = '\t\t'
        out.append(f'{ind}if (this->{aid}_ivis{ii})\n{ind}{{\n')
        if hud:
            out.append(f'{ind}if (!this->hud_visible) {{}} else\n{ind}{{\n')
            indh = ind + '\t'
            opexpr = (f'(u8)((int)(this->{aid}_iop{ii} >> FIXED_SHIFT) * '
                      f'(int)(this->hud_alpha >> FIXED_SHIFT) / 255)')
        else:
            indh = ind
            opexpr = f'(u8)(this->{aid}_iop{ii} >> FIXED_SHIFT)'
        out.append(f'{indh}\tu8 _o = {opexpr};\n')
        out.append(f'{indh}\tif (_o > 0)\n{indh}\t{{\n')
        if (aid, sfx) not in st['done']:
            out.append(f'{indh}\t\tAnimatable_Animate(&this->{atable}{sfx}, (void*)this, {fnbase}_SetFrame{sfx});\n')
            st['done'].add((aid, sfx))
        par = ins.get('par', a.get('scroll', [1, 1]))
        for pl in _par_lines(par, indh + '\t\t'):
            key = 0 if 'fx' in pl else 1
            if st['cur'][key] != pl:
                out.append(pl + '\n')
                st['cur'][key] = pl
        posx = f'this->{aid}_ix{ii}' + (' + this->hud_ox' if hud else '') + (' - fx' if float(par[0]) != 0 else '')
        posy = f'this->{aid}_iy{ii}' + (' + this->hud_oy' if hud else '') + (' - fy' if len(par) > 1 and float(par[1]) != 0 else '')
        out.append(f'{indh}\t\t{fnbase}_Draw{sfx}(this, {posx}, {posy}, _o, {ii});\n')
        out.append(f'{indh}\t}}\n{indh}}}\n')
        if hud:
            out.append(f'{ind}}}\n')
        out.append('\t}\n' if act else '}\n')
    return out


def _merged_draw_icons(back):
    out = ['\n\t//Additional icons (hud1 art, bump-synced)\n']
    for i, rr in enumerate(STARS_ICON_RECTS):
        hw, hh = rr[2] // 2, rr[3] // 2
        out.append(f'\tif (this->icon_vis[{i}])\n\t{{\n')
        out.append(f'\t\tRECT _isrc{i} = {{{rr[0]}, {rr[1]}, {rr[2]}, {rr[3]}}};\n')
        out.append(f'\t\tRECT_FIXED _idst{i} = {{this->icon_x[{i}] - FIXED_DEC({hw},1),\n')
        out.append(f'\t\t\tthis->icon_y[{i}] - FIXED_DEC({hh},1),\n')
        out.append(f'\t\t\tFIXED_DEC({rr[2]},1),\n\t\t\tFIXED_DEC({rr[3]},1)}};\n')
        out.append(f'\t\tStage_DrawTex(&stage.tex_hud1, &_isrc{i}, &_idst{i}, FIXED_MUL(stage.bump, stage.sbump), stage.camera.hudangle);\n\t}}\n')
    return out


def _merged_emit_beat(back, aid_of, reg):
    """Stars_Beat: onBeatHit port (every 4th beat). Values in PSX px."""
    varmap = {}
    for aid, a in aid_of.items():
        for i, v in enumerate(a.get('hx_vars') or []):
            varmap.setdefault(v, ('ai', aid, min(i, len(a.get('instances') or [{}]) - 1)))
    out = [f'\nstatic void Stars_Beat(Back_Stars *this, s64 beat)\n{{\n']
    out.append('\t//fuckyoupysch dance() calls target engine characters (see stars.hx)\n')
    out.append('\tif ((beat & 3) != 0)\n\t\treturn;\n')
    out.append('\tboolean musthit = 1;\n')
    out.append('\tif (stage.cur_section != NULL)\n')
    out.append('\t\tmusthit = (stage.cur_section->flag & SECTION_FLAG_OPPFOCUS) == 0;\n')
    out.append('\tif (musthit)\n')
    out.extend(_ev_emit_ops(_ev_norm_ops([('tw', 'act3UltraPupils', 'x', -17.5, 1.5, 'quadinout')], reg),
                            varmap, aid_of, lambda o: None, '\t\t', []))
    out.append('\telse\n')
    out.extend(_ev_emit_ops(_ev_norm_ops([('tw', 'act3UltraPupils', 'x', -22.0, 1.5, 'quadinout')], reg),
                            varmap, aid_of, lambda o: None, '\t\t', []))
    for _var in ('act3UltraHead1', 'act3UltraHead2', 'act3UltraPupils'):
        _base = None
        _entry = varmap.get(_var)
        if _entry is not None and _entry[0] == 'ai':
            try:
                _base = float(aid_of[_entry[1]].get('instances', [{}])[_entry[2]].get('y', 0))
            except (TypeError, ValueError, IndexError, KeyError):
                _base = None
        if _base is None:
            out.append(f'\t// beat bounce for {_var}: unresolved\n')
            continue
        out.extend(_ev_emit_ops(_ev_norm_ops(
            [('tw', _var, 'y', round(_base + 3.0, 4), 0.1, 'quadout', 'then', [
                ('tw', _var, 'y', round(_base, 4), 0.4, 'quadinout')])], reg),
            varmap, aid_of, lambda o: None, '\t', []))
    out.append('\tif (beat <= 810)\n\t{\n')
    out.append('\t\tif (beat != 808)\n')
    out.extend(_ev_emit_ops([('play', 'body_act3', 'idle')], varmap, aid_of,
                            lambda o: None, '\t\t\t', []))
    out.append('\t}\n\telse\n\t{\n')
    out.append('\t\tif (beat <= 872)\n')
    out.append('\t\t\tstage.camera.zoom += FIXED_DEC(5,1000);\n')
    out.extend(_ev_emit_ops([('play', 'body_act3', 'idle-alt')], varmap, aid_of,
                            lambda o: None, '\t\t\t', []))
    out.append('\t}\n}\n')
    return out


def _merged_draw_overlays(back):
    out = [f'\n\t//Overlays (fullscreen covers + flash)\n']
    out.append('\tif (this->blackbar_a >= 128)\n\t{\n')
    out.append('\t\tRECT _br = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};\n')
    out.append('\t\tGfx_BlendRect(&_br, 0, 0, 0, 1);\n\t}\n')
    out.append('\tif (this->whiteflash_a >= 128)\n\t{\n')
    out.append('\t\tRECT _wr = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};\n')
    out.append('\t\tGfx_BlendRect(&_wr, this->whiteflash_r, this->whiteflash_g, this->whiteflash_b, 1);\n\t}\n')
    out.append('\tif (this->flash_a >= 128)\n\t{\n')
    out.append('\t\tRECT _fr = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};\n')
    out.append('\t\tGfx_BlendRect(&_fr, this->flash_r, this->flash_g, this->flash_b, 1);\n\t}\n')
    return out


def generate_merged_stars(stage_name, items, actors, output_dir, extra=None, meta=None,
                          dst_max_w=STAGE_DST_MAX_W):
    """Single Back_* for every act with runtime state plus the Triggers
    Universal table (STARS_EVENTS) and tween/timer machinery.

    statics get vis/op/x/y state; actors get per-instance x/y/op/vis plus
    per-actor sx/sy/angle state; overlays (blackBar/whiteFlash/flash),
    HUD master state and a Tween/Timer pool are pumped from DrawBG.
    Call Back_Stars_Event(back, v1, v2) from the EVENTS_FLAG_TRIGGER path.
    """
    meta = meta or {}
    back = 'Back_' + _cap(stage_name)
    upper = re.sub(r'\W', '_', stage_name).upper() or 'STAGE'
    arc_upper = re.sub(r'_ACT\d+$', '', upper) or upper
    def_arc = f'\\\\{arc_upper}\\\\BACK.ARC;1'

    statics = [it for it in items if not it.get('frames')]
    # unique runtime field bases (two items may share one TIM)
    seen_f = set()
    for it in statics:
        base = _field_base(it)
        fb, k = base, 2
        while fb in seen_f:
            fb = f'{base}_{k}'
            k += 1
        seen_f.add(fb)
        it['_fld'] = fb
    for a in actors:
        a['_states'] = _actor_states(a)

    # var -> target resolution (statics by hx_var or hx-only name)
    varmap = {}
    for it in statics:
        if it.get('hx_var'):
            varmap.setdefault(it['hx_var'], ('st', it['_fld']))
        if it.get('hx_only') and it.get('name'):
            varmap.setdefault(it['name'], ('st', it['_fld']))
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        insts = a.get('instances') or [{}]
        for i, v in enumerate(a.get('hx_vars') or []):
            varmap.setdefault(v, ('ai', aid, min(i, len(insts) - 1)))
    fld_of = {}
    for it in statics:
        fld_of[it['_fld']] = it
    aid_of = {}
    for a in actors:
        aid_of[_sanitize(a.get('name', 'actor'))] = a

    # ---- lazy action registry with memoization (each chained op list
    # registered once; emission never registers) ----
    actions = []
    _memo = {}

    def _reg(child):
        key = repr(child)
        if key in _memo:
            return _memo[key]
        _id = len(actions)
        _memo[key] = _id
        actions.append(None)  # reserve: nested children get higher ids
        actions[_id] = _norm_one(child)
        return _id

    def _norm_one(ops):
        return _ev_norm_ops(ops, _reg)

    norm_events = [(key, _ev_norm_ops(ops, _reg)) for key, ops in STARS_EVENTS]

    def _act_id(ops):
        return _reg(list(ops) if isinstance(ops, list) else [])

    L = []
    L.append(MPL)
    L.append(f'\n#include "{stage_name}.h"\n\n')
    L.append('#include "../archive.h"\n#include "../mem.h"\n#include "../stage.h"\n')
    L.append('#include "../animation.h"\n#include "../tween.h"\n#include "../character_mapping.h"\n#include "../str.h"\n\n')
    L.append('//Placeholder character used when a swap target (e.g. omega, gx)\n')
    L.append('//has no character files yet. Change to any roster name.\n')
    L.append('#define STARS_FALLBACK_CHAR "bf"\n\n')
    L.append('//Merged stars background: every act in one file.\n')
    L.append('//Eases are approximated to the engine Eases enum (expo/circ/sine -> quad).\n')
    L.append('//Engine-owned objects (characters, UI, cameras beyond tx/ty/zoom) are noted\n')
    L.append('//as comments at their trigger sites. Hookup: call Back_Stars_Event(back,\n')
    L.append('//v1, v2) from the EVENTS_FLAG_TRIGGER chart-event path (see events.c).\n\n')

    chars = (extra or {}).get('characters', {})
    if chars or (extra or {}).get('defaultZoom') is not None:
        L.append('//Stage reference from stars.json (FNF px, not engine code)\n')
        for key in ('boyfriend', 'opponent', 'girlfriend'):
            if key in chars:
                L.append(f'//  {key}: [{chars[key][0]:g}, {chars[key][1]:g}]\n')
        for key in ('defaultZoom', 'isPixelStage', 'directory', 'hide_girlfriend'):
            if key in (extra or {}):
                L.append(f'//  {key}: {(extra or {})[key]}\n')
        L.append('\n')
    for note in (meta.get('char_notes') or []):
        L.append(f"//  character cameo {note.get('var')} = '{note.get('character')}' "
                 f"at [{note.get('x', 0):g}, {note.get('y', 0):g}] (engine-owned)\n")
    if meta.get('char_notes'):
        L.append('\n')

    acts_present = sorted(set(
        [it.get('act') for it in statics if it.get('act')] +
        [a.get('act') for a in actors if a.get('act')]))
    if acts_present:
        L.append('enum\n{\n' + ",\n".join(
            f'\t{upper}_Act_{str(a).upper()}' for a in acts_present)
            + f',\n\t{upper}_Act_Max\n}};\n\n')

    # texture loads: (field base, TIM base, ARC) deduped, first-seen order
    triplets, seen_t = [], set()
    for it in statics:
        tbase = _sheet_base(it.get('image', 'back0'))
        fbase = _field_base(it)
        arc = _item_arc(it, arc_upper, def_arc)
        it['_tbase'], it['_arc'] = tbase, arc
        if fbase not in seen_t:
            seen_t.add(fbase)
            triplets.append((fbase, tbase, arc))

    # struct
    L.append(f'//{back} background structure\ntypedef struct\n{{\n')
    L.append('\t//Stage background base structure\n\tStageBack back;\n')
    L.append('\t//Current act (1-4)\n\tu8 act;\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        nptr = max(len(a.get('tims', [])), 1)
        arcvar = f'arc_{aid}'
        L.append(f'\t\n\tIO_Data {arcvar}, {arcvar}_ptr[{nptr}];\n')
    L.append('\t\n\t//Textures\n')
    for (fbase, tbase, _arc) in triplets:
        L.append(f'\tGfx_Tex tex_{fbase}; //{tbase}.tim\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        L.append(f'\tGfx_Tex tex_{aid}; //animated {aid}\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        sym = _cap(a.get('sym', aid))
        atable = a.get('animatable', f'{aid}_animatable')
        L.append(f'\t\n\t//{sym} state\n')
        for sfx, _anim in a['_states']:
            L.append(f'\tu8 {aid}_frame{sfx}, {aid}_tex_id{sfx};\n')
            L.append(f'\tAnimatable {atable}{sfx};\n')
        nins = max(1, len(a.get('instances') or []))
        for i in range(nins):
            L.append(f'\tfixed_t {aid}_ix{i}, {aid}_iy{i};\n')
            L.append(f'\tfixed_t {aid}_iop{i};\n')
            L.append(f'\tu8 {aid}_ivis{i};\n')
        L.append(f'\tfixed_t {aid}_sx, {aid}_sy;\n')
        L.append(f'\tfixed_t {aid}_angle;\n')
    for it in statics:
        fb = it['_fld']
        L.append(f'\tu8 vis_{fb};\n')
        L.append(f'\tfixed_t op_{fb};\n')
        L.append(f'\tfixed_t x_{fb}, y_{fb};\n')
    L.append('\tu8 hud_visible;\n')
    L.append('\tfixed_t hud_alpha;\n')
    L.append('\tfixed_t hud_ox, hud_oy;\n')
    names = ['ACT4_0', 'ACT4_1', 'LG', 'W4R', 'Y0SH']
    L.append('\n\t//Additional icon slots (hud1 art, bump-synced)\n')
    L.append(f'\tu8 icon_vis[{len(names)}];\n')
    L.append(f'\tfixed_t icon_x[{len(names)}], icon_y[{len(names)}];\n')
    L.append('\ts64 beat_last;\n')
    L.append('\tfixed_t blackbar_a;\n')
    L.append('\tfixed_t whiteflash_a;\n')
    L.append('\tu8 whiteflash_r, whiteflash_g, whiteflash_b;\n')
    L.append('\tfixed_t flash_a;\n')
    L.append('\tu8 flash_r, flash_g, flash_b;\n')
    L.append(f'\tTween ev_tw[{STARS_TW_MAX}];\n')
    L.append(f'\ts8 ev_then[{STARS_TW_MAX}];\n')
    L.append(f'\tu8 ev_done[{STARS_TW_MAX}];\n')
    L.append(f'\tfixed_t ev_tm[{STARS_TM_MAX}];\n')
    L.append(f'\tu8 ev_tmon[{STARS_TM_MAX}];\n')
    L.append(f'\ts8 ev_tmid[{STARS_TM_MAX}];\n')
    L.append(f'}} {back};\n')

    # tween/timer helpers
    L.append('\nstatic void Stars_Tween(Back_Stars *this, fixed_t *ptr, fixed_t to, fixed_t dur, Eases ease, int then_id)\n{\n')
    L.append(f'\tint i, slot = -1;\n\tfor (i = 0; i < {STARS_TW_MAX}; i++) {{\n')
    L.append('\t\tif (this->ev_tw[i].value_pointer == NULL || this->ev_tw[i].elapsed_time >= this->ev_tw[i].duration) { slot = i; break; }\n\t}\n')
    L.append('\tif (slot < 0) slot = 0;\n')
    L.append('\tTween_InitWithVariable(&this->ev_tw[slot], ptr, to, dur, ease, 0);\n')
    L.append('\tthis->ev_then[slot] = (s8)then_id;\n\tthis->ev_done[slot] = 0;\n}\n')
    L.append('\nstatic void Stars_TweenRel(Back_Stars *this, fixed_t *ptr, fixed_t delta, fixed_t dur, Eases ease, int then_id)\n{\n')
    L.append('\tStars_Tween(this, ptr, *ptr + delta, dur, ease, then_id);\n}\n')
    L.append('\nstatic void Stars_Timer(Back_Stars *this, fixed_t dur, int action_id)\n{\n')
    L.append(f'\tint i;\n\tfor (i = 0; i < {STARS_TM_MAX}; i++) {{\n')
    L.append('\t\tif (!this->ev_tmon[i]) { this->ev_tm[i] = dur; this->ev_tmid[i] = (s8)action_id; this->ev_tmon[i] = 1; break; }\n\t}\n}\n')
    L.append('\nstatic void Stars_Pump(Back_Stars *this);\n')
    L.append('\nstatic void Stars_Action(Back_Stars *this, int id);\n')
    L.append('\nstatic void Stars_Beat(Back_Stars *this, s64 beat);\n')
    L.append('\n//Additional icon rects in hud1 (x, y, w, h). Set yours here.\n')
    L.append(f'#define STARS_ICON_MAX {len(STARS_ICON_RECTS)}\n')
    L.append('static const u16 stars_icon_rects[STARS_ICON_MAX][4] = {\n')
    _icon_names = ['ACT4_0', 'ACT4_1', 'LG', 'W4R', 'Y0SH']
    for _ri, _rr in enumerate(STARS_ICON_RECTS):
        _todo = '' if _ri < 2 else ' // TODO: set rect'
        L.append(f'\t{{{_rr[0]}, {_rr[1]}, {_rr[2]}, {_rr[3]}}},\t// {_icon_names[_ri]}{_todo}\n')
    L.append('};\n')

    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        sym = _cap(a.get('sym', aid))
        fnbase = a.get('fnbase', f'{_cap(stage_name)}_{_cap(sym)}')
        atable = a.get('animatable', f'{aid}_animatable')
        flip = 'FlipX' if a.get('flip_x') else ''
        L.append(f'\n//{sym} animation and rects\n')
        L.append(f'static const CharFrame {aid}_frame[] = {{\n')
        for f in a.get('frames', []):
            s = f.get('src', [0, 0, 0, 0])
            o = f.get('off', [0, 0])
            ox = o[0] if len(o) > 0 else 0
            oy = o[1] if len(o) > 1 else 0
            L.append(f'\t{{{f.get("tex", 0)}, {{  {s[0]},  {s[1]},  {s[2]},  {s[3]}}}, '
                     f'{{ {ox},  {oy}}}}},\n')
        L.append('};\n')
        L.append(f'\nstatic const Animation {aid}_anim[] = {{\n')
        for an in a.get('animations', [{"speed": 1, "seq": [0]}]):
            seq = ', '.join(str(x) for x in an.get('seq', [0]))
            L.append(f'\t{{{an.get("speed", 1)}, (const u8[]) {{{seq}}}}},\n')
        L.append('};\n')
        use_off = any(f.get('off', [0, 0]) != [0, 0] for f in a.get('frames', []))
        for sfx, _anim in a['_states']:
            L.append(f'\nvoid {fnbase}_SetFrame{sfx}(void *user, u8 frame)\n{{\n')
            L.append(f'\t{back} *this = ({back}*)user;\n\t\n')
            L.append('\t//Check if this is a new frame\n\tif (frame != this->'
                     f'{aid}_frame{sfx})\n\t{{\n')
            L.append('\t\t//Check if new art shall be loaded\n\t\tconst CharFrame *cframe = '
                     f'&{aid}_frame[this->{aid}_frame{sfx} = frame];\n')
            L.append(f'\t\tif (cframe->tex != this->{aid}_tex_id{sfx})\n')
            L.append(f'\t\t\tGfx_LoadTex(&this->tex_{aid}, this->arc_{aid}_ptr'
                     f'[this->{aid}_tex_id{sfx} = cframe->tex], 0);\n\t}}\n}}\n')
            L.append(f'\nvoid {fnbase}_Draw{sfx}({back} *this, fixed_t x, fixed_t y, u8 op, int ii)\n{{\n')
            L.append('\t//Draw character\n\tconst CharFrame *cframe = '
                     f'&{aid}_frame[this->{aid}_frame{sfx}];\n\t\n')
            L.append('\tfixed_t ox = x - ((fixed_t)cframe->off[0] << FIXED_SHIFT);\n'
                     if use_off else '\tfixed_t ox = x;\n')
            L.append('\tfixed_t oy = y - ((fixed_t)cframe->off[1] << FIXED_SHIFT);\n'
                     if use_off else '\tfixed_t oy = y;\n')
            L.append('\n\tRECT src = {cframe->src[0], cframe->src[1], cframe->src[2], cframe->src[3]};\n')
            L.append(f'\tint _dw = FIXED_MUL(FIXED_DEC(src.w,1), this->{aid}_sx) >> FIXED_SHIFT;\n')
            L.append(f'\tint _dh = FIXED_MUL(FIXED_DEC(src.h,1), this->{aid}_sy) >> FIXED_SHIFT;\n')
            L.append(f'\tint _ow = _dw, _oh = _dh;\n')
            L.append(f'\tif (_dw > {dst_max_w}) {{ _dh = _dh * {dst_max_w} / _dw; _dw = {dst_max_w}; }}\n')
            L.append('\tox += (((fixed_t)(_ow - _dw) / 2) << FIXED_SHIFT);\n')
            L.append('\toy += (((fixed_t)(_oh - _dh) / 2) << FIXED_SHIFT);\n')
            L.append('\tRECT_FIXED dst = {ox, oy, _dw << FIXED_SHIFT, _dh << FIXED_SHIFT};\n')
            L.append(f'\tu8 _a = (u8)this->{aid}_angle;\n')
            L.append(f'\tif (_a)\n')
            L.append(f'\t\tStage_DrawTexRotate(&this->tex_{aid}, &src, &dst, _a, dst.w >> 1, dst.h >> 1, stage.camera.bzoom, stage.camera.angle);\n')
            L.append(f'\telse if (op >= 255)\n')
            if flip:
                L.append(f'\t\tStage_DrawTex_FlipX(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle);\n')
            else:
                L.append(f'\t\tStage_DrawTex(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle);\n')
            L.append(f'\telse\n')
            if flip:
                L.append(f'\t\tStage_DrawTexAll(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle, 0, 255, 255, 255, op, 1, 0, 0);\n')
            else:
                L.append(f'\t\tStage_DrawTexOpacity(&this->tex_{aid}, &src, &dst, stage.camera.bzoom, stage.camera.angle, op);\n')
            L.append('}\n')

    # per-layer draws (act-gated) + pump + overlays
    by_layer = {'bg': [], 'md': [], 'fg': [], 'hud': []}
    for it in statics:
        by_layer.get(str(it.get('layer', 'bg')).lower(), by_layer['bg']).append(('s', it))
    for a in actors:
        insts = a.get('instances') or [{}]
        for ii, ins in enumerate(insts):
            by_layer.get(str(ins.get('layer', a.get('layer', 'bg'))).lower(),
                         by_layer['bg']).append(('a', (a, ins, ii)))
    for layer, fn in LAYER_FNS.items():
        members = by_layer[layer]
        if layer == 'bg' or members:
            L.append(f'\nvoid {back}_{fn}(StageBack *back)\n{{\n')
            L.append(f'\t{back} *this = ({back}*)back;\n\t\n\tfixed_t fx, fy;\n\t\n')
            if layer == 'bg':
                L.append('\tStars_Pump(this);\n\t\n')
            st = {'done': set(), 'cur': [None, None]}
            for kind, payload in members:
                L.extend(_merged_draw_member(back, stage_name, kind, payload, st, dst_max_w,
                                             hud=(layer == 'hud')))
            if layer == 'hud':
                L.extend(_merged_draw_icons(back))
                L.extend(_merged_draw_overlays(back))
            L.append('}\n')
        else:
            L.append(f'\nvoid {back}_{fn}(StageBack *back)\n{{\n')
            L.append(f'\t(void)back;\n}}\n')

    # Event + pump bodies (all actions registered during normalization above)
    L.append(''.join(_merged_emit_pump(back)))
    L.append(''.join(_merged_emit_event(back, norm_events, varmap, aid_of)))
    L.append(''.join(_merged_emit_beat(back, aid_of, _reg)))
    L.append(''.join(_merged_emit_actions(back, actions, varmap, aid_of)))

    # Free
    L.append(f'\nvoid {back}_Free(StageBack *back)\n{{\n')
    L.append(f'\t{back} *this = ({back}*)back;\n\t\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        L.append(f'\t//Free {aid} archive\n\tMem_Free(this->arc_{aid});\n\t\n')
    for _arc in sorted(set(it['_arc'] for it in statics)):
        L.append(f'\t//Free static arc {_arc}\n')
    L.append('\t//Free structure\n\tMem_Free(this);\n}\n')

    # New
    L.append(f'\nStageBack *{back}_New(void)\n{{\n')
    L.append(f'\t//Allocate background structure\n\t{back} *this = ({back}*)Mem_Alloc(sizeof({back}));\n')
    L.append('\tif (this == NULL)\n\t\treturn NULL;\n\t\n')
    L.append(f'\tthis->act = 1;\n')
    # load static arcs grouped by path
    groups, gorder = {}, []
    for (fbase, tbase, arc) in triplets:
        if arc not in groups:
            groups[arc] = []
            gorder.append(arc)
        groups[arc].append((fbase, tbase))
    for gi, arc in enumerate(gorder):
        var = 'arc_back' if gi == 0 else f'arc_back{gi + 1}'
        L.append(f'\tIO_Data {var} = IO_Read("{arc}");\n')
        for (fbase, tbase) in groups[arc]:
            L.append(f'\tGfx_LoadTex(&this->tex_{fbase}, Archive_Find({var}, "{tbase}.tim"), 0);\n')
        L.append(f'\tMem_Free({var});\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        atable = a.get('animatable', f'{aid}_animatable')
        arc = a.get('arc') or def_arc
        L.append(f'\t\n\t//Load {aid} textures\n')
        L.append(f'\tthis->arc_{aid} = IO_Read("{arc}");\n')
        for ti, tim in enumerate(a.get('tims', [f'{aid}0.tim'])):
            L.append(f'\tthis->arc_{aid}_ptr[{ti}] = Archive_Find(this->arc_{aid}, "{tim}");\n')
    # init runtime state
    for it in statics:
        fb = it['_fld']
        pos = it.get('position', [0, 0])
        try:
            _hxs = it.get('hx_scale', [1.0, 1.0])
            _hsx = float(_hxs[0])
        except (TypeError, ValueError, IndexError):
            _hsx = 1.0
        # Transparency cut: shift the draw origin by the trimmed origin
        # so content pixels land identically (mirrors the dst sizing).
        _cut = it.get('content') or {}
        try:
            _ccx, _ccy = int(_cut.get('x', 0)), int(_cut.get('y', 0))
            _ccw = int(_cut.get('w', 0))
        except (TypeError, ValueError, AttributeError):
            _ccx = _ccy = _ccw = 0
        try:
            _mpx = float(pos[0] if len(pos) > 0 else 0)
            _mpy = float(pos[1] if len(pos) > 1 else 0)
        except (TypeError, ValueError, IndexError):
            _mpx = _mpy = 0.0
        if _ccw > 0:
            _mpx += _ccx * 0.25 * _hsx
            _mpy += _ccy * 0.25 * _hsx
        try:
            op0 = int(round(float((it.get('blend') or {}).get('opacity', 255))))
        except (TypeError, ValueError):
            op0 = 255
        L.append(f'\tthis->vis_{fb} = {1 if it.get("visible", True) else 0};\n')
        L.append(f'\tthis->op_{fb} = FIXED_DEC({op0},1);\n')
        L.append(f'\tthis->x_{fb} = {_fxd(_mpx)};\n')
        L.append(f'\tthis->y_{fb} = {_fxd(_mpy)};\n')
    for a in actors:
        aid = _sanitize(a.get('name', 'actor'))
        atable = a.get('animatable', f'{aid}_animatable')
        try:
            _asx, _asy = float((a.get('scale') or [1, 1])[0]), float((a.get('scale') or [1, 1])[1])
        except (TypeError, ValueError, IndexError):
            _asx = _asy = 1.0
        L.append(f'\tthis->{aid}_sx = {_fxd(_asx)};\n')
        L.append(f'\tthis->{aid}_sy = {_fxd(_asy)};\n')
        L.append(f'\tthis->{aid}_angle = 0;\n')
        insts = a.get('instances') or [{}]
        for ii, ins in enumerate(insts):
            try:
                iop = int(round(float((ins.get('blend') or {}).get('opacity', 255))))
            except (TypeError, ValueError):
                iop = 255
            L.append(f'\tthis->{aid}_ix{ii} = {_fxd(_num(ins.get("x", 0)))};\n')
            L.append(f'\tthis->{aid}_iy{ii} = {_fxd(_num(ins.get("y", 0)))};\n')
            L.append(f'\tthis->{aid}_iop{ii} = FIXED_DEC({iop},1);\n')
            L.append(f'\tthis->{aid}_ivis{ii} = {1 if ins.get("visible", True) else 0};\n')
        for sfx, anim in a['_states']:
            L.append(f'\tAnimatable_Init(&this->{atable}{sfx}, {aid}_anim);\n')
            L.append(f'\tAnimatable_SetAnim(&this->{atable}{sfx}, {anim});\n')
        for sfx, _anim in a['_states']:
            L.append(f'\tthis->{aid}_frame{sfx} = this->{aid}_tex_id{sfx} = 0xFF;\n')
    L.append('\tthis->hud_visible = 0;\n')
    L.append('\tthis->hud_alpha = FIXED_DEC(255,1);\n')
    L.append('\tthis->hud_ox = 0;\n')
    L.append('\tthis->hud_oy = 0;\n')
    for _ii, _ip in enumerate(STARS_ICON_POS):
        L.append(f'\tthis->icon_vis[{_ii}] = 0;\n')
        L.append(f'\tthis->icon_x[{_ii}] = {_fxd(_ip[0])};\n')
        L.append(f'\tthis->icon_y[{_ii}] = {_fxd(_ip[1])};\n')
    L.append('\tthis->beat_last = -1;\n')
    L.append('\tthis->blackbar_a = FIXED_DEC(255,1);\n')
    L.append('\tthis->whiteflash_a = 0;\n')
    L.append('\tthis->whiteflash_r = 255;\n')
    L.append('\tthis->whiteflash_g = 255;\n')
    L.append('\tthis->whiteflash_b = 255;\n')
    L.append('\tthis->flash_a = 0;\n')
    L.append('\tthis->flash_r = 255;\n')
    L.append('\tthis->flash_g = 255;\n')
    L.append('\tthis->flash_b = 255;\n')
    for i in range(STARS_TW_MAX):
        L.append(f'\tthis->ev_tw[{i}].value_pointer = NULL;\n')
        L.append(f'\tthis->ev_tw[{i}].elapsed_time = 0;\n')
        L.append(f'\tthis->ev_tw[{i}].duration = FIXED_DEC(1,1);\n')
        L.append(f'\tthis->ev_then[{i}] = -1;\n')
        L.append(f'\tthis->ev_done[{i}] = 0;\n')
    for i in range(STARS_TM_MAX):
        L.append(f'\tthis->ev_tm[{i}] = 0;\n')
        L.append(f'\tthis->ev_tmon[{i}] = 0;\n')
        L.append(f'\tthis->ev_tmid[{i}] = -1;\n')
    L.append('\tthis->back.draw_bg = %s_DrawBG;\n' % back)
    L.append('\tthis->back.draw_md = %s_DrawMD;\n' % back)
    L.append('\tthis->back.draw_fg = %s_DrawFG;\n' % back)
    L.append('\tthis->back.draw_hud = %s_DrawHUD;\n' % back)
    L.append('\tthis->back.free = %s_Free;\n' % back)
    L.append('\t\n\treturn (StageBack*)this;\n}\n')

    os.makedirs(output_dir, exist_ok=True)
    c_path = os.path.join(output_dir, f'{stage_name}.c')
    h_path = os.path.join(output_dir, f'{stage_name}.h')
    with open(c_path, 'w', encoding='utf-8') as f:
        f.write(''.join(L))
    with open(h_path, 'w', encoding='utf-8') as f:
        f.write(MPL + f'\n#ifndef PSXF_GUARD_{upper}_H\n#define PSXF_GUARD_{upper}_H\n\n'
                f'#include "../stage.h"\n\n//{_cap(stage_name)} functions\n'
                f'StageBack *{back}_New();\n'
                f'void {back}_SetAct(StageBack *back, u8 act);\n'
                f'void {back}_Event(StageBack *back, int v1, int v2);\n\n#endif\n')
    return c_path, h_path


def _ev_fields(t, varmap, aid_of):
    """Resolve an event target to {field: (lvalue, kind)}.

    kinds: 'bool' (0/1), 'fixed' (FIXED_DEC value), 'u8' (plain int).
    """
    if t == 'blackBar':
        return {'op': ('this->blackbar_a', 'fixed')}
    if t == 'whiteFlash':
        return {'op': ('this->whiteflash_a', 'fixed'),
                'r': ('this->whiteflash_r', 'u8'),
                'g': ('this->whiteflash_g', 'u8'),
                'b': ('this->whiteflash_b', 'u8')}
    if t == 'flash':
        return {'op': ('this->flash_a', 'fixed'),
                'r': ('this->flash_r', 'u8'),
                'g': ('this->flash_g', 'u8'),
                'b': ('this->flash_b', 'u8')}
    if t == 'camhud':
        return {'vis': ('this->hud_visible', 'bool')}
    if t == 'camhud_alpha':
        return {'op': ('this->hud_alpha', 'fixed')}
    if t == 'camhud_oy':
        return {'op': ('this->hud_oy', 'fixed')}
    if t == 'camfollow':
        return {'x': ('stage.camera.tx', 'fixed'),
                'y': ('stage.camera.ty', 'fixed')}
    if t == 'camgame':
        return {'zoom': ('stage.camera.zoom', 'fixed')}
    entry = varmap.get(t)
    if entry is None:
        return None
    if entry[0] == 'st':
        fb = entry[1]
        return {'vis': (f'this->vis_{fb}', 'bool'),
                'op': (f'this->op_{fb}', 'fixed'),
                'x': (f'this->x_{fb}', 'fixed'),
                'y': (f'this->y_{fb}', 'fixed')}
    if entry[0] == 'ai':
        _kind, aid, idx = entry
        return {'vis': (f'this->{aid}_ivis{idx}', 'bool'),
                'op': (f'this->{aid}_iop{idx}', 'fixed'),
                'x': (f'this->{aid}_ix{idx}', 'fixed'),
                'y': (f'this->{aid}_iy{idx}', 'fixed'),
                'sx': (f'this->{aid}_sx', 'fixed'),
                'sy': (f'this->{aid}_sy', 'fixed'),
                'angle': (f'this->{aid}_angle', 'fixed')}
    return None


def _ev_set_line(lval, kind, value):
    if kind == 'bool':
        return f'{lval} = {1 if value else 0};'
    if kind == 'u8':
        try:
            return f'{lval} = {int(value)};'
        except (TypeError, ValueError):
            return f'{lval} = {value};'
    return f'{lval} = {_fxd(value)};'


def _ev_rel_line(lval, kind, delta):
    if kind == 'bool':
        return f'{lval} = {1 if delta else 0};'
    if kind == 'u8':
        return f'{lval} += {int(delta)};'
    return f'{lval} += {_fxd(delta)};'


def _ev_ease(name):
    return EASE_MAP.get(str(name or '').lower(), 'EASING_QUAD_IN_OUT')


def _ev_play_lines(aid, anim, aid_of, ind):
    a = aid_of.get(aid)
    if a is None:
        return [f'{ind}// play {anim} on unknown actor {aid}\n']
    idx = (a.get('anim_names') or {}).get(anim)
    if idx is None:
        avail = ', '.join(sorted((a.get('anim_names') or {}).keys())) or 'none'
        return [f'{ind}// play {anim} on {aid}: no such animation (have: {avail})\n']
    atable = a.get('animatable', f'{aid}_animatable')
    states = a.get('_states') or [('', 0)]
    sfx = ''
    for _sfx, _ai in states:
        if _ai == idx:
            sfx = _sfx
            break
    return [f'{ind}Animatable_SetAnim(&this->{atable}{sfx}, {idx});\n']


def main():
    ap = argparse.ArgumentParser(description='Generate C stage files from stage assets.')
    ap.add_argument('folder_path', help='folder containing stage assets (json, hx, hxs, lua, manifest)')
    ap.add_argument('stage_name', nargs='?', default=None,
                    help='name for generated files (defaults to folder name)')
    ap.add_argument('--format', choices=['legacy', 'omni'], default='omni',
                    help='output format (default: omni)')
    ap.add_argument('--out', default=None, help='output directory (default: <folder>/../generated)')
    ap.add_argument('--pos-scale', type=float, default=0.1,
                    help='FNF px -> PSX px factor for hx positions (default: 0.1)')
    ap.add_argument('--animate', default='*',
                    help="comma-separated alias prefixes folded into animated actors; "
                         "'*' (default) folds every <name><number> sequence")
    ap.add_argument('--split-acts', dest='split_acts', action=argparse.BooleanOptionalAction,
                    default=None,
                    help='one Back_* file per act, each loading only its own ARC '
                         '(default: auto-split when items carry acts)')
    ap.add_argument('--dst-max-w', type=int, default=STAGE_DST_MAX_W,
                    help='max stage draw width in px; height scales to the width '
                         '(default: 640, 0 = uncapped)')
    ap.add_argument('--merged', action='store_true',
                    help='also emit a merged single-file stage (stars.c/h) with '
                         'runtime state plus the Triggers Universal event table')
    args = ap.parse_args()

    folder_path = args.folder_path
    stage_name = args.stage_name or os.path.basename(os.path.normpath(folder_path))

    if not os.path.isdir(folder_path):
        print(f"Error: {folder_path} is not a valid directory", file=sys.stderr)
        sys.exit(1)

    # Collect stage files: manifest = elements, hx = placements,
    # stars.json (boyfriend key) = character/stage reference
    print(f"Parsing stage assets from: {folder_path}")
    manifest_items, hx_items, lua_items, json_items = [], [], [], []
    placements, stars_meta = {}, {}
    char_notes = []
    for fn in sorted(os.listdir(folder_path)):
        fp = os.path.join(folder_path, fn)
        if not os.path.isfile(fp):
            continue
        low = fn.lower()
        try:
            if low.endswith('.json'):
                data = parse_json_file(fp)
                if isinstance(data, dict) and 'boyfriend' in data:
                    stars_meta = parse_stars_json(fp)
                    print(f"  stars.json: characters {sorted(stars_meta.get('characters', {}))}")
                elif isinstance(data, dict) and 'items' in data:
                    json_items.extend(data['items'])
                elif isinstance(data, list):
                    json_items.extend(data)
            elif low.endswith('.lua'):
                lua_items.extend(parse_lua_file(fp).get('items', []))
            elif low.endswith('.hx'):
                with open(fp, 'r', encoding='utf-8') as f:
                    hx_content = f.read()
                placements.update(parse_hx_placements(hx_content))
                _d, hx_new = parse_hx_file(fp)
                hx_items.extend(hx_new)
            elif low.endswith(('.txt', '.manifest')):
                manifest_items.extend(parse_manifest_file(fp).get('items', []))
        except Exception as e:
            print(f"  warning: could not parse {fn}: {e}", file=sys.stderr)

    if manifest_items:
        print(f"Found {len(manifest_items)} manifest elements, "
              f"{len(placements)} hx placements")
        # source art dims per item (dst = 0.25 x art x hx); cached by art basename
        png_cache = {}
        content_cache = {}
        srcdir = os.path.join(folder_path, 'source')
        for it in manifest_items:
            base = os.path.splitext(os.path.basename(
                str(it.get('source') or '')))[0].lower()
            if base not in png_cache:
                found = None
                if os.path.isdir(srcdir):
                    for root, _dirs, files in os.walk(srcdir):
                        for fn in files:
                            if fn.lower().endswith('.png') and \
                                    os.path.splitext(fn)[0].lower() == base:
                                found = os.path.join(root, fn)
                                break
                        if found:
                            break
                png_cache[base] = _png_size(found) if found else None
                content_cache[base] = _content_bbox(found)
            it['art'] = png_cache[base]
            if content_cache[base]:
                it['content'] = content_cache[base]
        nart = sum(1 for it in manifest_items if it.get('art'))
        ncut = sum(1 for it in manifest_items if it.get('content'))
        print(f"Resolved source art for {nart}/{len(manifest_items)} elements"
              + (f" ({ncut} with transparency cut)" if ncut else ""))
        if placements:
            matched, total = merge_hx_positions(manifest_items, placements,
                                                args.pos_scale)
            print(f"Merged hx positions/scales into {matched}/{total} elements")
            # placements whose dst scale matches no manifest element are lost
            src_bases = set(os.path.splitext(os.path.basename(
                str(it.get('source') or '')))[0].lower()
                for it in manifest_items)
            for var, p in placements.items():
                if p['scale'] != [1.0, 1.0]:
                    base = os.path.splitext(os.path.basename(p['image']))[0].lower()
                    if base not in src_bases:
                        print(f"  note: placement {var} has scale {p['scale']} but no "
                              f"manifest element uses image '{base}' (scale not applied anywhere)")
        xml_index = parse_source_xmls(os.path.join(folder_path, 'source'))
        if xml_index:
            ndefs = sum(len(v['defs']) for v in xml_index.values())
            nopng = sorted(k for k, v in xml_index.items() if not v['png'])
            print(f"Source atlases: {len(xml_index)} XML ({ndefs} frames)"
                  + (f"; no PNG for: {', '.join(nopng)}" if nopng else ""))
        prefixes = tuple(p.strip() for p in args.animate.split(',') if p.strip())
        actors, rest, warnings = group_stat_actors(manifest_items, placements,
                                                   args.pos_scale, prefixes,
                                                   xml_index, args.dst_max_w)
        if actors:
            print(f"Folded frame sequences into {len(actors)} animated actor(s): "
                  + ", ".join(f"{a['name']} ({a.get('act') or 'noact'}, "
                              f"{len(a['frames'])} frames, "
                              f"{len(a['animations'])} anims)" for a in actors))
        for w in warnings[:15]:
            print(f"  warning: {w}", file=sys.stderr)
        if len(warnings) > 15:
            print(f"  ... and {len(warnings) - 15} more warnings", file=sys.stderr)
        # actors.json sidecar: {aid: [{x, y, par, layer, anim, blend?}]}
        # replaces the auto instances of that actor (full control over
        # simultaneous instances and which animation each one plays)
        sidecar = os.path.join(folder_path, 'actors.json')
        if os.path.isfile(sidecar):
            try:
                with open(sidecar, 'r', encoding='utf-8') as f:
                    overrides = json.load(f)
                n = 0
                for a in actors:
                    if a['name'] in overrides and isinstance(overrides[a['name']], list):
                        a['instances'] = overrides[a['name']]
                        n += 1
                print(f"actors.json: overrode instances of {n} actor(s)")
            except Exception as e:
                print(f"  warning: could not parse actors.json: {e}", file=sys.stderr)
        # hx placements with no manifest element (intro actor, lgbf pipes,
        # voiceline...): build items/actors straight from source art+XML
        used_vars = set()
        for it in manifest_items:
            if it.get('hx_var'):
                used_vars.add(it['hx_var'])
        for a in actors:
            for v in a.get('hx_vars') or []:
                used_vars.add(v)
        hx_items2, hx_actors, char_notes, missing_tims = hx_direct_items(
            placements, used_vars, folder_path, xml_index,
            args.pos_scale, args.dst_max_w)
        if hx_items2:
            print(f"Added {len(hx_items2)} hx-only static(s): "
                  + ", ".join(it['name'] for it in hx_items2))
        if hx_actors:
            print(f"Added {len(hx_actors)} hx-only actor(s): "
                  + ", ".join(f"{a['name']} ({len(a['frames'])} frames, "
                              f"{len(a['animations'])} anims)" for a in hx_actors))
            actors.extend(hx_actors)
        if missing_tims:
            print(f"  warning: {len(missing_tims)} TIM(s) referenced but not packed "
                  f"(pack 1:1 from source art): {', '.join(sorted(set(missing_tims)))}",
                  file=sys.stderr)
        for note in char_notes:
            print(f"  note: character cameo {note['var']} = '{note['character']}' "
                  f"at [{note['x']:g}, {note['y']:g}] (engine-owned, not emitted)")
        items = rest + actors + hx_items2 + lua_items + json_items
    else:
        if HAVE_LEGACY:
            items = parse_all_stages(folder_path).get('items', [])
        else:
            items = hx_items + lua_items + json_items
    print(f"Found {len(items)} stage items")

    output_dir = args.out or os.path.join(os.path.dirname(os.path.abspath(folder_path)), "generated")
    os.makedirs(output_dir, exist_ok=True)

    print(f"\nGenerating {args.format} C/H files for stage: {stage_name}")
    if args.format == 'omni':
        for c_path, h_path in generate_omni_split(stage_name, items, output_dir,
                                                  stars_meta or None,
                                                  args.split_acts,
                                                  args.dst_max_w):
            print(f"Generated source file: {c_path}")
            print(f"Generated header file: {h_path}")
        if args.merged:
            actors_only = [it for it in items if it.get('frames')]
            print(f"\nGenerating merged C/H files for stage: {stage_name}")
            c_path, h_path = generate_merged_stars(
                stage_name, items, actors_only, output_dir,
                stars_meta or None,
                {'char_notes': char_notes,
                 'placements': placements},
                args.dst_max_w)
            print(f"Generated merged source file: {c_path}")
            print(f"Generated merged header file: {h_path}")
    else:
        if not HAVE_LEGACY:
            print("Error: legacy generator (generate_stage_ch) not found; use --format omni",
                  file=sys.stderr)
            sys.exit(1)
        header_path = StageFileGenerator.generate_header_file(stage_name, output_dir)
        source_path = StageFileGenerator.generate_source_file(
            stage_name,
            items,
            output_dir
        )

        print(f"Generated header file: {header_path}")
        print(f"Generated source file: {source_path}")


if __name__ == '__main__':
    main()