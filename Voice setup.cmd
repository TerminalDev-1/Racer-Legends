@echo off
setlocal
cd /d "%~dp0"
set "VENV=%LOCALAPPDATA%\HandDrive\whisper"
if not exist "%VENV%\Scripts\python.exe" python -m venv "%VENV%" || exit /b 1
"%VENV%\Scripts\python.exe" -m pip install -r requirements-voice.txt || exit /b 1
set HF_HUB_DISABLE_XET=1
"%VENV%\Scripts\python.exe" -c "from faster_whisper.utils import download_model; download_model('base.en')"
