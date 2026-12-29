@echo off
setlocal
set "DIR=%APPDATA%\StemDrop"
py -3.11 --version >nul 2>&1 || (
  winget install -e --id Python.Python.3.11
  echo Python instalado. Cierra esta ventana y vuelve a ejecutar instalar.bat
  pause & exit /b
)
py -3.11 -m venv "%DIR%\venv" || goto error
set "PY=%DIR%\venv\Scripts\python.exe"
"%PY%" -m pip install --upgrade pip
where nvidia-smi >nul 2>&1
if %errorlevel%==0 (
  "%PY%" -m pip install torch torchvision --index-url https://download.pytorch.org/whl/cu128 || goto error
  "%PY%" -m pip install "audio-separator[gpu]" librosa static-ffmpeg || goto error
) else (
  "%PY%" -m pip install "audio-separator[cpu]" librosa static-ffmpeg || goto error
)
copy /y "%~dp0engine.py" "%DIR%\engine.py" || goto error
echo Motor instalado. La primera cancion descarga los modelos.
pause & exit /b
:error
echo Ha fallado la instalacion. Copia el error de arriba.
pause
