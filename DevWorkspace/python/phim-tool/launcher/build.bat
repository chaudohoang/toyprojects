@echo off
rem Build PhimTool.exe (launcher for lay_link_tap_ui.pyw) next to the .pyw.
rem Needs only csc from .NET Framework 4 (ships with Windows), plus Python to draw the icon.
cd /d "%~dp0"
if not exist ..\phim.ico python make_icon.py || exit /b 1
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize /target:winexe /win32icon:..\phim.ico /r:System.Windows.Forms.dll /out:..\PhimTool.exe PhimTool.cs || exit /b 1
echo OK: %~dp0..\PhimTool.exe
