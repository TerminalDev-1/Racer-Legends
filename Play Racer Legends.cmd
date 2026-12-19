@echo off
cd /d "%~dp0"
if not exist node_modules\vite\bin\vite.js call npm.cmd ci
if not exist node_modules\node-llama-cpp\package.json call npm.cmd ci
if not exist "%LOCALAPPDATA%\HandDrive\whisper\Scripts\python.exe" call "Voice setup.cmd"
if not exist node_modules\kokoro-js\package.json call npm.cmd ci
if not exist data\models\kokoro\onnx-community\Kokoro-82M-v1.0-ONNX\onnx\model.onnx call npm.cmd run voice
if not exist data\models\LFM3-1.7B-QAD-Q4_0.gguf echo Ara is in direct command mode. Run npm run model to install LFM3.
node node_modules\vite\bin\vite.js --host 127.0.0.1 --port 5182 --open
if errorlevel 1 pause
