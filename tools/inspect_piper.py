#!/usr/bin/env python3
"""Inspect Piper ONNX + config for vtts backend integration."""
import json
import sys

def main():
    if len(sys.argv) < 2:
        print("Usage: inspect_piper.py model.onnx [config.json]")
        return 1

    model_path = sys.argv[1]
    cfg_path = sys.argv[2] if len(sys.argv) > 2 else None

    try:
        import onnx
    except ImportError:
        print("pip install onnx  # optional for full graph dump")
        onnx = None

    try:
        import onnxruntime as ort
    except ImportError:
        print("ERROR: need onnxruntime – pip install onnxruntime")
        return 1

    sess = ort.InferenceSession(model_path, providers=["CPUExecutionProvider"])
    print("=== Inputs ===")
    for i in sess.get_inputs():
        print(f"  {i.name}: type={i.type} shape={i.shape}")
    print("=== Outputs ===")
    for o in sess.get_outputs():
        print(f"  {o.name}: type={o.type} shape={o.shape}")

    if cfg_path:
        with open(cfg_path, "r", encoding="utf-8") as f:
            cfg = json.load(f)
        print("=== Config ===")
        audio = cfg.get("audio", {})
        print(f"  sample_rate: {audio.get('sample_rate')}")
        print(f"  num_speakers: {cfg.get('num_speakers')}")
        print(f"  phoneme_type: {cfg.get('phoneme_type')}")
        id_map = cfg.get("phoneme_id_map") or cfg.get("phoneme_id_map".replace("_", ""))
        if not id_map and "phoneme_id_map" in cfg:
            id_map = cfg["phoneme_id_map"]
        # Piper uses phoneme_id_map
        id_map = cfg.get("phoneme_id_map", {})
        print(f"  phoneme_id_map entries: {len(id_map)}")
        for k in ("^", "$", "_", "a", "t", "T1", "sil"):
            if k in id_map:
                print(f"    '{k}' -> {id_map[k]}")
        print(f"  inference noise_scale: {cfg.get('inference', {}).get('noise_scale')}")
        print(f"  inference length_scale: {cfg.get('inference', {}).get('length_scale')}")

    print("\nDone. Copy tensor names/shapes into vtts_backend_onnx.c")
    return 0

if __name__ == "__main__":
    sys.exit(main())
