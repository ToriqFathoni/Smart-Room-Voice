#!/usr/bin/env python3
"""Membuat WAV uji (16 kHz, 16-bit, mono, nada 440 Hz, 3 detik) untuk menguji POST /api/voice tanpa mikrofon.
Format ini SAMA dengan yang harus dikirim ESP32 (header 44 byte + PCM).
Pakai:  python make_test_wav.py            -> tes.wav
Kalau Gemini asli yang dipakai, rekam suara sungguhan (mis. HP, convert ke WAV 16 kHz mono) supaya STT bermakna.
"""
import math, struct, wave, sys
out = sys.argv[1] if len(sys.argv) > 1 else "tes.wav"
rate, secs = 16000, 3
with wave.open(out, "wb") as f:
    f.setnchannels(1); f.setsampwidth(2); f.setframerate(rate)
    f.writeframes(b"".join(struct.pack("<h", int(12000 * math.sin(2 * math.pi * 440 * i / rate))) for i in range(rate * secs)))
print("Dibuat", out)
