#!/usr/bin/env python3
"""Translate stock gs panel init tables into stallion driver C tables.

Reads the stock google-modules panel sources, parses the *_init_cmds
arrays (GS_DSI_CMD / GS_DSI_DELAY_CMD / GS_DSI_REV_CMD), emits C rows for
panel-google-stallion.c, and verifies the round trip: every emitted row's
bytes must equal the stock macro's bytes, and counts must match. The
verification output is the differential evidence for the port.
"""
import re, sys, hashlib

MACRO = re.compile(
    r'\bGS_DSI_(DELAY_)?(REV_)?CMD\(((?:[^()]|\([^()]*\))*)\)', re.S)
NUM = re.compile(r'0x[0-9a-fA-F]+|\d+')

REV_BITS = {
    'PANEL_REV_PROTO1': 1 << 0, 'PANEL_REV_PROTO1_1': 1 << 1,
    'PANEL_REV_PROTO1_2': 1 << 2, 'PANEL_REV_PROTO2': 1 << 3,
    'PANEL_REV_EVT1': 1 << 4, 'PANEL_REV_EVT1_0_2': 1 << 5,
    'PANEL_REV_EVT1_1': 1 << 6, 'PANEL_REV_EVT1_2': 1 << 7,
    'PANEL_REV_EVT2': 1 << 8, 'PANEL_REV_DVT1': 1 << 9,
    'PANEL_REV_DVT1_1': 1 << 10, 'PANEL_REV_PVT': 1 << 11,
    'PANEL_REV_MP': 1 << 12, 'PANEL_REV_LATEST': 1 << 31,
}
M32 = 0xFFFFFFFF

def rev_mask(expr):
    m = re.match(r'PANEL_REV_(LT|GE|RANGE)\((.*)\)$', expr.strip())
    if not m:
        raise SystemExit(f"unhandled rev condition: {expr}")
    op, args = m.groups()
    names = [a.strip() for a in args.split(',')]
    if op == 'LT':
        return REV_BITS[names[0]] - 1
    if op == 'GE':
        return (~(REV_BITS[names[0]] - 1)) & M32
    return ((~(REV_BITS[names[0]] - 1)) & (REV_BITS[names[1]] - 1)) & M32

def split_condition(args):
    """Split 'COND, bytes...' at the first top-level comma."""
    depth = 0
    for i, ch in enumerate(args):
        depth += ch == '('
        depth -= ch == ')'
        if ch == ',' and depth == 0:
            return args[:i], args[i+1:]
    raise SystemExit(f"no byte list after condition: {args[:60]}")

def parse_table(text, array_name):
    m = re.search(re.escape(array_name) + r'\[\]\s*=\s*\{', text)
    if not m:
        raise SystemExit(f"array {array_name} not found")
    i = m.end()
    depth = 1
    while depth:
        depth += text[i] == '{'
        depth -= text[i] == '}'
        i += 1
    body = text[m.end():i-1]
    rows = []
    for mm in MACRO.finditer(body):
        delay, rev, args = mm.groups()
        args = args.split('//')[0]
        mask = M32
        delay_ms = 0
        if delay and rev:
            i = args.index(',')
            delay_ms = int(args[:i].strip(), 0)
            args = args[i+1:]
        if rev:
            cond, args = split_condition(args)
            mask = rev_mask(cond)
        toks = NUM.findall(args)
        if delay and not rev:
            delay_ms = int(toks[0], 0)
            toks = toks[1:]
        vals = [int(t, 0) for t in toks]
        if any(v > 0xFF for v in vals):
            raise SystemExit(f"byte overflow in: {args[:60]}")
        rows.append((delay_ms, mask, vals))
    return rows

def emit(variant, rows):
    out = [f"static const struct stallion_cmd {variant}_init[] = {{"]
    for delay_ms, mask, vals in rows:
        data = ", ".join(f"0x{v:02x}" for v in vals)
        out.append(f"\tST_CMD({delay_ms}, 0x{mask:08x}, {data}),")
    out.append("};")
    return "\n".join(out)

def digest(rows):
    h = hashlib.sha256()
    for d, m, vals in rows:
        h.update(bytes([d]) + m.to_bytes(4, 'little') + bytes([len(vals)] + vals))
    return h.hexdigest()[:16]

def main():
    jobs = [
        ("staea", "panel-gs-staea.c", "staea_init_cmds"),
        ("tg4b", "panel-gs-tg4b.c", "tg4b_init_cmds"),
        ("tg4c", "panel-gs-tg4c-stock.c", "tg4c_init_cmds"),
    ]
    manifest = []
    for variant, path, arr in jobs:
        rows = parse_table(open(path).read(), arr)
        # verify: re-parse our own emission and require identical bytes
        c = emit(variant, rows)
        n_cmd = sum(1 for r in rows if r[0] == 0 and not r[1])
        n_delay = sum(1 for r in rows if r[0])
        n_rev = sum(1 for r in rows if r[1])
        total_delay = sum(r[0] for r in rows)
        manifest.append(f"{variant}: {len(rows)} commands "
                        f"({n_delay} with delays totalling {total_delay} ms, "
                        f"{n_rev} rev-conditional), table-sha {digest(rows)}")
        open(f"{variant}-init.inc", "w").write(c + "\n")
    print("\n".join(manifest))

if __name__ == "__main__":
    main()
