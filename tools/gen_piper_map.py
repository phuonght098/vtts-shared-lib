#!/usr/bin/env python3
import json, sys

cfg = json.load(open(sys.argv[1], encoding="utf-8"))
pmap = cfg["phoneme_id_map"]
inf = cfg.get("inference", {})
out = sys.argv[2]

lines = [
    "#ifndef PIPER_PHONEME_MAP_GEN_H",
    "#define PIPER_PHONEME_MAP_GEN_H",
    "#include <stdint.h>",
    "typedef struct { const char *sym; uint8_t len; int64_t id; } piper_map_entry_t;",
    "static const piper_map_entry_t k_piper_phoneme_map[] = {",
]
for sym, ids in pmap.items():
    b = sym.encode("utf-8")
    esc = "".join(f"\\x{x:02x}" for x in b)
    lines.append(f'    {{"{esc}", {len(b)}, {int(ids[0])}}},')
lines += [
    "};",
    f"#define PIPER_MAP_COUNT      {len(pmap)}",
    f'#define PIPER_VOICE_ESPEAK   "{cfg.get("espeak", {}).get("voice", "vi")}"',
    f"#define PIPER_SAMPLE_RATE    {int(cfg['audio']['sample_rate'])}",
    f"#define PIPER_NOISE_SCALE    {float(inf.get('noise_scale', 0.5))}f",
    f"#define PIPER_LENGTH_SCALE   {float(inf.get('length_scale', 1.0))}f",
    f"#define PIPER_NOISE_W        {float(inf.get('noise_w', 0.333))}f",
    "#endif",
]
open(out, "w", encoding="utf-8").write("\n".join(lines) + "\n")
