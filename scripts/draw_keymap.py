#!/usr/bin/env python3
"""Draw config/corneish_zen.keymap as one SVG per layer (img/keymap/*.svg).

Run from the repo root after changing the keymap:

    python3 scripts/draw_keymap.py

Only the Python standard library is needed. The parser understands the
subset of devicetree this keymap uses (layers, combos, hold-taps,
conditional layers); it is not a general ZMK keymap parser.

Transparent keys are drawn with what they fall through to, in grey, given
the layers that are active when you are on that layer (e.g. COMMANDS is
reached by holding NUMBERS + SYMBOL, so its transparent keys show those).
"""

import html
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KEYMAP = os.path.join(ROOT, "config", "corneish_zen.keymap")
OUT_DIR = os.path.join(ROOT, "img", "keymap")

# --- keycode labels (macOS symbols) -------------------------------------

KEYS = {
    **{f"N{i}": str(i) for i in range(10)},
    "TAB": "Tab", "BSPC": "⌫", "ESC": "Esc", "RET": "Enter", "SPACE": "Space",
    "SEMI": ";", "SQT": "'", "COMMA": ",", "DOT": ".", "FSLH": "/",
    "LSHFT": "⇧", "RSHFT": "⇧", "LALT": "⌥", "RALT": "⌥", "LGUI": "⌘",
    "RGUI": "⌘", "LCTRL": "⌃", "RCTRL": "⌃",
    "LEFT": "←", "RIGHT": "→", "UP": "↑", "DOWN": "↓",
    "EXCL": "!", "AT": "@", "HASH": "#", "DLLR": "$", "PRCNT": "%",
    "CARET": "^", "AMPS": "&", "KP_MULTIPLY": "*", "STAR": "*", "ASTRK": "*",
    "LPAR": "(", "RPAR": ")", "LT": "<", "GT": ">", "MINUS": "-",
    "EQUAL": "=", "LBKT": "[", "RBKT": "]", "BSLH": "\\", "GRAVE": "`",
    "UNDERSCORE": "_", "PLUS": "+", "LBRC": "{", "RBRC": "}", "PIPE": "|",
    "TILDE": "~",
    "K_MUTE": "Mute", "K_PREV": "⏮ Prev", "K_NEXT": "⏭ Next",
    "K_VOL_DN": "Vol −", "K_VOL_UP": "Vol +",
}
MOD_FUNCS = {"LC": "⌃", "RC": "⌃", "LA": "⌥", "RA": "⌥", "LS": "⇧", "RS": "⇧",
             "LG": "⌘", "RG": "⌘"}
MOD_ORDER = "⌃⌥⇧⌘"


def key_label(code):
    """'LG(LS(Z))' -> '⇧⌘Z'."""
    mods = ""
    while True:
        m = re.fullmatch(r"(L[CASG]|R[CASG])\((.*)\)", code)
        if not m:
            break
        mods += MOD_FUNCS[m.group(1)]
        code = m.group(2)
    mods = "".join(sorted(set(mods), key=MOD_ORDER.index))
    base = KEYS.get(code, code)
    return mods + base


# --- parsing -------------------------------------------------------------

def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def parse(text):
    text = strip_comments(text)
    defines = dict(re.findall(r"#define\s+(\w+)\s+(\d+)", text))

    behaviors = {}
    for label, body in re.findall(r"(\w+)\s*:\s*\w+\s*{(.*?)};", text, flags=re.S):
        compat = re.search(r'compatible\s*=\s*"([^"]+)"', body)
        name = re.search(r'display-name\s*=\s*"([^"]+)"', body)
        behaviors[label] = {
            "compatible": compat.group(1) if compat else "",
            "name": name.group(1) if name else label,
            "body": body,
        }

    keymap = text[text.index("zmk,keymap"):]
    layers = []
    for name, bindings in re.findall(
            r'display-name\s*=\s*"([^"]+)"\s*;\s*bindings\s*=\s*<(.*?)>\s*;', keymap,
            flags=re.S):
        tokens = [b.split() for b in bindings.split("&")[1:]]
        layers.append({"name": name, "bindings": tokens})

    combos = []
    if "zmk,combos" in text:
        block = text[text.index("zmk,combos"):]
        for name, body in re.findall(r"(combo_\w+)\s*{(.*?)};", block, flags=re.S):
            pos = [int(p) for p in re.search(r"key-positions\s*=\s*<([^>]*)>", body)
                   .group(1).split()]
            binding = re.search(r"bindings\s*=\s*<&([^>]*)>", body).group(1).split()
            timeout = re.search(r"timeout-ms\s*=\s*<(\d+)>", body)
            idle = re.search(r"require-prior-idle-ms\s*=\s*<(\d+)>", body)
            combos.append({"name": name, "positions": pos, "binding": binding,
                           "timeout": timeout and timeout.group(1),
                           "idle": idle and idle.group(1)})

    tri = re.search(r"if-layers\s*=\s*<([^>]*)>\s*;\s*then-layer\s*=\s*<([^>]*)>", text)
    conditional = None
    if tri:
        ifs = [int(defines.get(t, t)) for t in tri.group(1).split()]
        conditional = (ifs, int(defines.get(tri.group(2).strip(), tri.group(2))))
    return defines, behaviors, layers, combos, conditional


# --- binding -> (main label, small label, kind) --------------------------

def describe(tokens, behaviors, layers, defines):
    head, args = tokens[0], tokens[1:]

    def layer_name(arg):
        idx = int(defines.get(arg, arg))
        return layers[idx]["name"] if idx < len(layers) else arg

    if head == "kp":
        return key_label(args[0]), None, "key"
    if head == "trans":
        return None, None, "trans"
    if head == "none":
        return "", None, "none"
    if head == "mo":
        return layer_name(args[0]), "hold", "layer"
    if head == "tog":
        return layer_name(args[0]), "toggle", "layer"
    if head == "to":
        return layer_name(args[0]), "go to", "layer"
    if head == "bt":
        if args[0] == "BT_SEL":
            return f"BT {args[1]}", "profile", "bt"
        return {"BT_CLR": "BT Clear", "BT_CLR_ALL": "BT Clear all", "BT_NXT": "BT Next",
                "BT_PRV": "BT Prev"}.get(args[0], args[0]), None, "bt"
    if head == "bootloader":
        return "Boot loader", None, "system"
    if head == "studio_unlock":
        return "Studio unlock", None, "system"
    b = behaviors.get(head)
    if b and b["compatible"] == "zmk,behavior-hold-tap" and len(args) == 2:
        return key_label(args[1]), "hold " + key_label(args[0]), "holdtap"
    if b:
        return b["name"], None, "special"
    return head, " ".join(args), "special"


def effective(layer_idx, pos, layers, stack):
    """Follow transparent keys down the active layer stack."""
    for idx in stack:
        tokens = layers[idx]["bindings"][pos]
        if tokens[0] != "trans":
            return idx, tokens
    return None, ["none"]


# --- geometry ------------------------------------------------------------

U = 64          # key pitch
K = 58          # key size
PAD = 24
STAGGER_L = [0.30, 0.30, 0.10, 0.0, 0.10, 0.20]
STAGGER_R = list(reversed(STAGGER_L))
GAP = 1.4       # gap between halves, in keys


def key_xy(pos):
    if pos < 36:
        row, col = divmod(pos, 12)
        if col < 6:
            x, y = col, row + STAGGER_L[col]
        else:
            x, y = col + GAP, row + STAGGER_R[col - 6]
    else:
        t = pos - 36
        x = (3 + t) if t < 3 else (6 + GAP + (t - 3))
        y = 3.45 + (0.12 if t in (2, 3) else 0)
    return PAD + x * U, PAD + 34 + y * U


COLORS = {
    "key": ("#ffffff", "#24292f"),
    "holdtap": ("#eef6ff", "#0a3069"),
    "layer": ("#dafbe1", "#116329"),
    "bt": ("#ddf4ff", "#0550ae"),
    "system": ("#fff1e5", "#953800"),
    "special": ("#fbefff", "#6639ba"),
    "none": ("#f3f4f6", "#8c959f"),
}


def esc(s):
    return html.escape(s, quote=True)


def text_lines(label, size):
    """Split long labels over two lines."""
    if len(label) * size * 0.6 <= K - 6 or " " not in label:
        return [label]
    words = label.split(" ")
    mid = (len(words) + 1) // 2
    return [" ".join(words[:mid]), " ".join(words[mid:])]


def draw_layer(idx, layers, behaviors, defines, combos, stack, held, title, subtitle):
    width = int(PAD * 2 + (12 + GAP) * U - (U - K))
    height = int(PAD + 34 + 4.6 * U + 10)
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
           f'viewBox="0 0 {width} {height}" font-family="-apple-system, Segoe UI, Helvetica, '
           f'Arial, sans-serif">',
           f'<rect width="{width}" height="{height}" rx="14" fill="#ffffff"/>',
           f'<text x="{PAD}" y="{PAD + 10}" font-size="18" font-weight="700" '
           f'fill="#24292f">{esc(title)}</text>',
           f'<text x="{PAD + len(title) * 14 + 14}" y="{PAD + 10}" font-size="13" '
           f'fill="#57606a">{esc(subtitle)}</text>']

    for pos in range(len(layers[idx]["bindings"])):
        src, tokens = effective(idx, pos, layers, stack)
        label, small, kind = describe(tokens, behaviors, layers, defines)
        fallthrough = src is not None and src != idx
        x, y = key_xy(pos)
        fill, ink = COLORS[kind]
        stroke, sw = "#d0d7de", 1
        if pos in held:
            fill, ink, stroke, sw = "#1f883d", "#ffffff", "#1a7f37", 2
        elif fallthrough:
            fill, ink = "#fafbfc", "#8c959f"
        out.append(f'<rect x="{x}" y="{y}" width="{K}" height="{K}" rx="8" fill="{fill}" '
                   f'stroke="{stroke}" stroke-width="{sw}"/>')
        if pos in held:
            small = "held"
        if label:
            size = 15 if len(label) <= 3 else 12 if len(label) <= 6 else 10.5
            lines = text_lines(label, size)
            cy = y + K / 2 - (6 if small else 0) - (len(lines) - 1) * size * 0.55
            for i, line in enumerate(lines):
                out.append(f'<text x="{x + K / 2}" y="{cy + i * size * 1.1 + size * 0.35}" '
                           f'font-size="{size}" text-anchor="middle" fill="{ink}" '
                           f'font-weight="600">{esc(line)}</text>')
        if small:
            out.append(f'<text x="{x + K / 2}" y="{y + K - 7}" font-size="9" '
                       f'text-anchor="middle" fill="{ink}" opacity="0.85">{esc(small)}</text>')

    for combo in combos:
        a, b = combo["positions"]
        (x1, y1), (x2, y2) = key_xy(a), key_xy(b)
        cx, cy = (x1 + x2) / 2 + K / 2, (y1 + y2) / 2 + K - 4
        label = describe(combo["binding"], behaviors, layers, defines)[0]
        w = max(30, len(label) * 7 + 12)
        out.append(f'<rect x="{cx - w / 2}" y="{cy - 9}" width="{w}" height="18" rx="9" '
                   f'fill="#fb8500" stroke="#ffffff" stroke-width="1.5"/>')
        out.append(f'<text x="{cx}" y="{cy + 4}" font-size="11" font-weight="700" '
                   f'text-anchor="middle" fill="#ffffff">{esc(label)}</text>')

    out.append("</svg>")
    return "\n".join(out) + "\n"


def main():
    with open(KEYMAP, encoding="utf-8") as f:
        defines, behaviors, layers, combos, conditional = parse(f.read())

    # Which layers are active on each layer, and which thumb keys hold it.
    holders = {}
    for li, layer in enumerate(layers):
        for pos, tokens in enumerate(layer["bindings"]):
            if tokens[0] == "mo":
                holders.setdefault(int(defines.get(tokens[1], tokens[1])), set()).add(pos)

    os.makedirs(OUT_DIR, exist_ok=True)
    for li, layer in enumerate(layers):
        stack = [li]
        held = set()
        subtitle = "base layer"
        if conditional and li == conditional[1]:
            stack += sorted(conditional[0], reverse=True)
            for src in conditional[0]:
                held |= holders.get(src, set())
            subtitle = "hold " + " + ".join(layers[s]["name"] for s in conditional[0])
        elif li in holders:
            held = holders[li]
            subtitle = "while holding the green key"
        elif li != 0:
            subtitle = "toggled layer"
        if li != 0:
            stack.append(0)
        layer_combos = combos if li == 0 else []
        svg = draw_layer(li, layers, behaviors, defines, layer_combos, stack, held,
                         layer["name"], subtitle)
        path = os.path.join(OUT_DIR, f"{layer['name'].lower()}.svg")
        with open(path, "w", encoding="utf-8") as f:
            f.write(svg)
        print("wrote", os.path.relpath(path, ROOT))


if __name__ == "__main__":
    sys.exit(main())
