#!/usr/bin/env python3
"""
Gerbang STT lokal/gratis sebelum Gemini API.
Membaca file WAV 16 kHz mono dari ESP32-S3, mentranskripsikan via speech_recognition (id-ID),
lalu mencetak 1 baris JSON ke stdout: {"ok": true, "transcript": "..."}
"""
import json
import sys
import speech_recognition as sr


def main():
    if len(sys.argv) < 2:
        print(json.dumps({"ok": False, "error": "wav_path_missing"}))
        return

    wav_path = sys.argv[1]
    recognizer = sr.Recognizer()
    try:
        with sr.AudioFile(wav_path) as source:
            audio = recognizer.record(source)
        text = recognizer.recognize_google(audio, language="id-ID")
        print(json.dumps({"ok": True, "transcript": text}, ensure_ascii=False))
    except sr.UnknownValueError:
        print(json.dumps({"ok": True, "transcript": ""}))
    except Exception as exc:
        print(json.dumps({"ok": False, "error": str(exc)[:160]}))


if __name__ == "__main__":
    main()
