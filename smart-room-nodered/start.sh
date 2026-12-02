#!/bin/bash
# Memuat .env lalu menjalankan Node-RED (Linux / macOS / Raspberry Pi / Git Bash)
cd "$(dirname "$0")"
[ -f .env ] || { echo "File .env belum ada. Jalankan: cp .env.example .env  lalu isi API key." ; exit 1; }
set -a; . ./.env; set +a
exec node-red "$(pwd)/flows.json"
