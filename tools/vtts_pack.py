#!/usr/bin/env python3
"""vtts-pack: Đóng gói .onnx + .onnx.json -> .vtts (không chứa JSON khi chạy trên thiết bị)."""
import argparse
import json
import struct
import sys
import zlib
from pathlib import Path

MAGIC = b"VTTS"
FORMAT_VER = 1
HEADER_SIZE = 128
# <4sHHIIiIfff24s4xQIIIIQQII16x -> 128 bytes
HEADER_FMT = "<4sHHIIiIfff24s4xQIIIIQQII16x"
VOICE_FMT = "<24sBB2xi16s"   # 48 bytes
PHMAP_FMT = "<8sBB2x2i"      # 20 bytes

BACKEND_ORT = 1
BACKEND_TINY = 2

FLAG_PAD_BETWEEN = 1 << 0
FLAG_ADD_BOS_EOS = 1 << 1


def fnv1a_64(data: bytes) -> int:
    h = 0xCBF29CE484222325
    for b in data:
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def align_up(v: int, a: int) -> int:
    return (v + a - 1) & ~(a - 1)


def cmd_pack(args) -> int:
    onnx_bytes = Path(args.onnx).read_bytes()
    cfg = json.loads(Path(args.json).read_text(encoding="utf-8"))

    sample_rate = int(cfg.get("audio", {}).get("sample_rate", 22050))
    num_speakers = int(cfg.get("num_speakers", 1))
    inf = cfg.get("inference", {})
    noise_scale = float(inf.get("noise_scale", 0.5))
    length_scale = float(inf.get("length_scale", 1.0))
    noise_w = float(inf.get("noise_w", 0.333))

    ptype = str(cfg.get("phoneme_type", "espeak"))
    if ptype == "espeak":
        voice = cfg.get("espeak", {}).get("voice", "vi")
        phoneme_type_str = f"espeak:{voice}"
    else:
        phoneme_type_str = ptype

    id_map = cfg.get("phoneme_id_map", {})
    if not id_map:
        print("ERROR: phoneme_id_map rỗng trong JSON", file=sys.stderr)
        return 1

    # Bảng giọng: mặc định từ speaker_id_map (nếu có) hoặc "default" -> 0
    voices = []
    if args.voices:
        vlist = json.loads(Path(args.voices).read_text(encoding="utf-8"))
        for v in vlist:
            voices.append((
                v["id"],
                int(v.get("gender", 0)),
                int(v.get("dialect", 0)),
                int(v.get("speaker_idx", 0)),
                v.get("desc", "")
            ))
    elif cfg.get("speaker_id_map"):
        for name, idx in cfg["speaker_id_map"].items():
            voices.append((name, 0, 0, int(idx), name[:15]))
    else:
        voices.append(("default", 0, 0, 0, Path(args.onnx).stem[:15]))

    voices_blob = bytearray()
    for vid, gender, dialect, spk_idx, desc in voices:
        voices_blob += struct.pack(
            VOICE_FMT,
            vid.encode("utf-8")[:23],
            gender & 0xFF,
            dialect & 0xFF,
            spk_idx,
            desc.encode("utf-8")[:15],
        )

    # Bảng phoneme_id_map (sắp xếp theo symbol để hash tất định)
    sorted_items = sorted(id_map.items(), key=lambda kv: kv[0].encode("utf-8"))
    ph_hash_buf = bytearray()
    phmap_blob = bytearray()
    for sym, ids in sorted_items:
        sym_b = sym.encode("utf-8")
        if len(sym_b) > 7 or len(ids) == 0 or len(ids) > 2:
            print(f"ERROR: symbol không hợp lệ cho bảng cố định: {sym!r} -> {ids}", file=sys.stderr)
            return 1
        ph_hash_buf += sym_b + b"\x00"
        id0 = int(ids[0])
        id1 = int(ids[1]) if len(ids) > 1 else 0
        phmap_blob += struct.pack(PHMAP_FMT, sym_b, len(sym_b), len(ids), id0, id1)

    phoneme_hash = fnv1a_64(bytes(ph_hash_buf))

    voices_offset = HEADER_SIZE
    phmap_offset = align_up(voices_offset + len(voices_blob), 8)
    weights_offset = align_up(phmap_offset + len(phmap_blob), 64)

    payload = bytearray()
    payload += voices_blob
    payload += b"\x00" * (phmap_offset - (voices_offset + len(voices_blob)))
    payload += phmap_blob
    payload += b"\x00" * (weights_offset - (phmap_offset + len(phmap_blob)))
    payload += onnx_bytes

    payload_crc32 = zlib.crc32(payload) & 0xFFFFFFFF
    flags = FLAG_PAD_BETWEEN | FLAG_ADD_BOS_EOS
    backend_id = BACKEND_ORT if args.backend == "ort" else BACKEND_TINY

    hdr_wo_crc = struct.pack(
        HEADER_FMT,
        MAGIC, FORMAT_VER, HEADER_SIZE,
        backend_id, flags, sample_rate, num_speakers,
        noise_scale, length_scale, noise_w,
        phoneme_type_str.encode("utf-8")[:23],
        phoneme_hash,
        voices_offset, len(voices),
        phmap_offset, len(sorted_items),
        weights_offset, len(onnx_bytes),
        payload_crc32, 0
    )
    header_crc32 = zlib.crc32(hdr_wo_crc[:108]) & 0xFFFFFFFF
    hdr = struct.pack(
        HEADER_FMT,
        MAGIC, FORMAT_VER, HEADER_SIZE,
        backend_id, flags, sample_rate, num_speakers,
        noise_scale, length_scale, noise_w,
        phoneme_type_str.encode("utf-8")[:23],
        phoneme_hash,
        voices_offset, len(voices),
        phmap_offset, len(sorted_items),
        weights_offset, len(onnx_bytes),
        payload_crc32, header_crc32
    )

    out_path = Path(args.out)
    out_path.write_bytes(hdr + payload)
    print(f"Packed {out_path} ({len(hdr) + len(payload)} bytes), voices={len(voices)}, phonemes={len(sorted_items)}, hash=0x{phoneme_hash:016x}")
    return 0


def cmd_info(path_str: str) -> int:
    data = Path(path_str).read_bytes()
    if len(data) < HEADER_SIZE:
        print("ERROR: File nhỏ hơn kích thước header .vtts", file=sys.stderr)
        return 1

    fields = struct.unpack(HEADER_FMT, data[:HEADER_SIZE])
    (magic, ver, hsz, backend_id, flags, sr, nspk,
     ns, ls, nw, ptype_b, phash,
     v_off, v_cnt, p_off, p_cnt, w_off, w_sz,
     p_crc, h_crc) = fields

    calc_hcrc = zlib.crc32(data[:108]) & 0xFFFFFFFF
    calc_pcrc = zlib.crc32(data[HEADER_SIZE:]) & 0xFFFFFFFF
    ptype = ptype_b.split(b"\x00", 1)[0].decode("utf-8", errors="replace")

    print(f"Magic         : {magic!r} (format v{ver}, header {hsz}B)")
    print(f"Backend       : {'ORT' if backend_id == 1 else 'TINY' if backend_id == 2 else backend_id}")
    print(f"Sample rate   : {sr} Hz")
    print(f"Num speakers  : {nspk}")
    print(f"Scales        : noise={ns:.3f}, length={ls:.3f}, noise_w={nw:.3f}")
    print(f"Flags         : pad_between={(flags & 1)}, bos_eos={((flags >> 1) & 1)}")
    print(f"Phoneme type  : {ptype} (entries={p_cnt}, hash=0x{phash:016x})")
    print(f"Weights       : offset={w_off}, size={w_sz} bytes")
    print(f"Header CRC32  : 0x{h_crc:08x} ({'OK' if h_crc == calc_hcrc else 'MISMATCH'})")
    print(f"Payload CRC32 : 0x{p_crc:08x} ({'OK' if p_crc == calc_pcrc else 'MISMATCH'})")
    print(f"Voices ({v_cnt}):")
    v_sz = struct.calcsize(VOICE_FMT)
    for i in range(v_cnt):
        off = v_off + i * v_sz
        vid_b, gender, dialect, spk_idx, desc_b = struct.unpack(VOICE_FMT, data[off:off + v_sz])
        vid = vid_b.split(b"\x00", 1)[0].decode("utf-8", errors="replace")
        desc = desc_b.split(b"\x00", 1)[0].decode("utf-8", errors="replace")
        print(f"  - id='{vid}' speaker_idx={spk_idx} gender={gender} dialect={dialect} desc='{desc}'")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="VTTS package builder & inspector")
    ap.add_argument("--info", metavar="MODEL.vtts", help="In thông tin gói .vtts")
    sub = ap.add_subparsers(dest="cmd")

    p_pack = sub.add_parser("pack", help="Đóng gói .onnx + .json -> .vtts")
    p_pack.add_argument("onnx", help="Đường dẫn file .onnx")
    p_pack.add_argument("json", help="Đường dẫn file .onnx.json")
    p_pack.add_argument("-o", "--out", required=True, help="File .vtts đầu ra")
    p_pack.add_argument("--voices", help="JSON danh sách giọng tùy chọn")
    p_pack.add_argument("--backend", choices=["ort", "tiny"], default="ort")

    args = ap.parse_args()
    if args.info:
        return cmd_info(args.info)
    if args.cmd == "pack":
        return cmd_pack(args)
    ap.print_help()
    return 1


if __name__ == "__main__":
    sys.exit(main())
