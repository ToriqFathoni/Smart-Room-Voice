# Memuat .env lalu menjalankan Node-RED (Windows PowerShell)
$envFile = Join-Path $PSScriptRoot ".env"
if (-not (Test-Path $envFile)) {
    Write-Host "File .env belum ada. Jalankan: Copy-Item .env.example .env  lalu isi API key." -ForegroundColor Red
    exit 1
}
Get-Content $envFile | ForEach-Object {
    if ($_ -match '^\s*([^#=\s][^=]*)=(.*)$') {
        [Environment]::SetEnvironmentVariable($matches[1].Trim(), $matches[2].Trim().Trim('"'), "Process")
    }
}
node-red (Join-Path $PSScriptRoot "flows.json")
