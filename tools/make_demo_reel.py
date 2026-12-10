#!/usr/bin/env python3
"""Genera un carrete de ejemplo (WAV float estéreo 48 kHz con 4 empalmes marcados)
y el patch de ejemplo patches/Ferro Basic.vcv con ese carrete dentro.
Uso: python3 tools/make_demo_reel.py <salida.wav> [patch.vcv]"""
import json, math, os, random, struct, subprocess, sys, tempfile, shutil

SR = 48000
random.seed(7)

def pluck(f, dur, bright=1.0):
    n = int(dur * SR); out = [0.0] * n; lp = 0.0
    for i in range(n):
        t = i / SR
        ph = (f * t) % 1.0
        saw = 2 * ph - 1
        env = math.exp(-t * 6)
        a = 1 - math.exp(-2 * math.pi * (200 + 5000 * env * bright) / SR)
        lp += a * (saw - lp)
        out[i] = lp * env
    return out

def mixin(buf, x, at, g=1.0, pan=0.0):
    for i, v in enumerate(x):
        j = at + i
        if j >= len(buf[0]): break
        buf[0][j] += v * g * min(1, 1 - pan)
        buf[1][j] += v * g * min(1, 1 + pan)

def splice_arp(sec):
    b = [[0.0] * int(sec * SR) for _ in range(2)]
    notes = [0, 3, 7, 10, 12, 10, 7, 3]
    for k in range(int(sec * 4)):
        f = 220 * 2 ** (notes[k % 8] / 12)
        mixin(b, pluck(f, 0.5), int(k * SR / 4), 0.5, (-0.5 if k % 2 else 0.5))
    return b

def splice_pad(sec):
    n = int(sec * SR); b = [[0.0] * n, [0.0] * n]
    fs = [110, 130.8, 164.8, 196]
    for i in range(n):
        t = i / n
        env = math.sin(math.pi * t) ** 0.5
        for k, f in enumerate(fs):
            v = math.sin(2 * math.pi * f * i / SR + 2 * math.sin(2 * math.pi * 0.3 * i / SR + k))
            b[0][i] += 0.12 * env * v * (1.0 if k % 2 else 0.6)
            b[1][i] += 0.12 * env * v * (0.6 if k % 2 else 1.0)
    return b

def splice_drums(sec):
    n = int(sec * SR); b = [[0.0] * n, [0.0] * n]
    step = SR // 4
    for s in range(int(sec * 4)):
        at = s * step
        if s % 4 == 0 or s % 8 == 6:
            kick = [math.sin(2 * math.pi * (50 + 120 * math.exp(-i / 1500)) * i / SR) * math.exp(-i / 6000) for i in range(9000)]
            mixin(b, kick, at, 0.9)
        if s % 4 == 2:
            sn = [(random.random() * 2 - 1) * math.exp(-i / 2500) for i in range(8000)]
            mixin(b, sn, at, 0.45)
        hat = [(random.random() * 2 - 1) * math.exp(-i / 500) for i in range(2500)]
        mixin(b, hat, at + step // 2, 0.2, 0.4)
    return b

def splice_bells(sec):
    n = int(sec * SR); b = [[0.0] * n, [0.0] * n]
    mel = [12, 7, 15, 10, 19, 17]
    for k, m in enumerate(mel):
        f = 440 * 2 ** ((m - 12) / 12)
        x = [(math.sin(2 * math.pi * f * i / SR) + 0.5 * math.sin(2 * math.pi * f * 2.76 * i / SR) * math.exp(-i / 4000))
             * math.exp(-i / 18000) * 0.35 for i in range(int(1.4 * SR))]
        mixin(b, x, int(k * sec / len(mel) * SR), 1.0, (k % 3 - 1) * 0.6)
    return b

def write_wav(path, L, R, cues):
    n = len(L)
    data = b"".join(struct.pack("<ff", max(-1, min(1, l)), max(-1, min(1, r))) for l, r in zip(L, R))
    cue = struct.pack("<I", len(cues)) + b"".join(struct.pack("<II4sIII", i + 1, c, b"data", 0, 0, c) for i, c in enumerate(cues))
    fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
    body = b"WAVE" + b"fmt " + struct.pack("<I", 16) + fmt + b"cue " + struct.pack("<I", len(cue)) + cue + b"data" + struct.pack("<I", len(data)) + data
    open(path, "wb").write(b"RIFF" + struct.pack("<I", len(body)) + body)

def main():
    parts = [splice_arp(4.0), splice_pad(4.0), splice_drums(4.0), splice_bells(4.0)]
    L, R, cues = [], [], []
    for p in parts:
        if L: cues.append(len(L))
        L += p[0]; R += p[1]
    write_wav(sys.argv[1], L, R, cues)
    print("escrito", sys.argv[1])
    if len(sys.argv) > 2:
        patch = {
            "version": "2.6.6", "zoom": 1.0, "gridOffset": [0, 0],
            "modules": [
                {"id": 1, "plugin": "MetchaFerro", "model": "MetchaFerro", "version": "2.0.0",
                 "params": [{"value": v, "id": i} for i, v in enumerate([1.0, 0.5, 0.0, 0.0, 0.0, 0.2, 0, 0, 0, 0, 0, 0])],
                 "rightModuleId": 2, "data": {"splice": 0}, "pos": [0, 0]},
                {"id": 2, "plugin": "Core", "model": "AudioInterface2", "version": "2.6.6", "params": [{"value": 1.0, "id": 0}],
                 "leftModuleId": 1, "data": {"audio": {"driver": 6, "deviceName": "Discrete 4 USB Audio Driver Playback 1/2 (Discrete 4)",
                 "sampleRate": 48000.0, "blockSize": 256, "inputOffset": 0, "outputOffset": 0}, "dcFilter": True}, "pos": [20, 0]},
            ],
            "cables": [
                {"id": 1, "outputModuleId": 1, "outputId": 2, "inputModuleId": 2, "inputId": 0, "color": "#ff8a1e"},
                {"id": 2, "outputModuleId": 1, "outputId": 3, "inputModuleId": 2, "inputId": 1, "color": "#5ff2e6"},
            ],
        }
        d = tempfile.mkdtemp()
        json.dump(patch, open(os.path.join(d, "patch.json"), "w"), indent=1)
        os.makedirs(os.path.join(d, "modules", "1"))
        shutil.copy(sys.argv[1], os.path.join(d, "modules", "1", "reel.wav"))
        tar = subprocess.run(["tar", "-cf", "-", "-C", d, "patch.json", "modules"], capture_output=True, check=True).stdout
        out = subprocess.run(["zstd", "-q", "-19", "-c"], input=tar, capture_output=True, check=True).stdout
        open(sys.argv[2], "wb").write(out)
        print("escrito", sys.argv[2])

main()
