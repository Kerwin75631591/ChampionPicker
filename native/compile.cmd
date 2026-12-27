@echo off
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
rc /nologo /fo ..\out\picker.res app.rc || exit /b 1
cl /nologo /std:c++20 /utf-8 /DUNICODE /D_UNICODE /EHsc /O2 /MT /I..\verify\wv\build\native\include app.cpp /Fo..\out\picker.obj /Fe..\release-v5\ChampionPicker.exe /link ..\out\picker.res ..\verify\wv\build\native\x64\WebView2LoaderStatic.lib user32.lib gdi32.lib ole32.lib windowsapp.lib shlwapi.lib version.lib shell32.lib advapi32.lib /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF
