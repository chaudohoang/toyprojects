@echo off
setlocal
set PATH=C:\Users\pablo\OneDrive - INACAP\Documentos\Rooms\Yu-Gi-Oh Recompilacion\Yu-Gi-Oh-Forbidden-Memories-Recompiled-master\tmp\pc\tools\llvm-mingw\llvm-mingw-20260922-ucrt-x86_64\bin;%PATH%
python "%~dp0..\..\sdk\tools\build_mod.py" "%~dp0."
if %errorlevel% equ 0 (
    echo.
    echo ===================================================
    echo  COMPILACION EXITOSA: duelist-avatars.o generado!
    echo ===================================================
) else (
    echo.
    echo [ERROR] Hubo un problema al compilar el mod.
)
if "%1"=="" pause
