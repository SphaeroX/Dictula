# Wrapper: ruft idf.py mit der lokalen ESP-IDF-Installation auf.
# Aufruf (aus firmware/): ..\tools\scripts\idf.ps1 build | flash -p COM5 | monitor ...
# Pfade per Umgebungsvariable überschreibbar: DICTULA_IDF_PATH, DICTULA_IDF_PYTHON_DIR.
$idf = if ($env:DICTULA_IDF_PATH) { $env:DICTULA_IDF_PATH } else { "$env:USERPROFILE\esp\esp-idf-v6.1.1" }
$py = if ($env:DICTULA_IDF_PYTHON_DIR) { $env:DICTULA_IDF_PYTHON_DIR } else { "$env:APPDATA\uv\python\cpython-3.12-windows-x86_64-none" }
$env:PATH = "$py;$env:PATH"
. "$idf\export.ps1" *> $null
# Direkt den venv-Python nutzen; die idf.py-Funktion aus export.ps1 griff im Skript-Scope auf einen fremden python zurück.
& "$env:IDF_PYTHON_ENV_PATH\Scripts\python.exe" "$env:IDF_PATH\tools\idf.py" @args
exit $LASTEXITCODE
