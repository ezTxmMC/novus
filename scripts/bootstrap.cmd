@echo off
rem Builds build\novusc.exe from the checked-in C snapshot (needs gcc or clang on PATH).
setlocal
set "ROOT=%~dp0.."
if not defined NOVUS_OUT set "NOVUS_OUT=%ROOT%\build"
if not defined NOVUS_CC set "NOVUS_CC=gcc"
if not exist "%NOVUS_OUT%" mkdir "%NOVUS_OUT%"

echo stage0: %NOVUS_CC% bootstrap\novusc.c -^> %NOVUS_OUT%\novusc0.exe
%NOVUS_CC% -O1 -ffp-contract=off "%ROOT%\bootstrap\novusc.c" -o "%NOVUS_OUT%\novusc0.exe" -lm -lws2_32 || exit /b 1
echo stage1: compiling compiler\main.nv with the snapshot
set "NOVUS_CFLAGS=-O1"
"%NOVUS_OUT%\novusc0.exe" build "%ROOT%\compiler\main.nv" -o "%NOVUS_OUT%\novusc1.exe" > nul || exit /b 1
set "NOVUS_CFLAGS="
echo stage2: compiling compiler\main.nv with stage1
"%NOVUS_OUT%\novusc1.exe" build "%ROOT%\compiler\main.nv" -o "%NOVUS_OUT%\novusc.exe" > nul || exit /b 1
del /q "%NOVUS_OUT%\novusc0.exe" "%NOVUS_OUT%\novusc1.exe" 2>nul
for /f "delims=" %%v in ('"%NOVUS_OUT%\novusc.exe" version') do echo ok: %NOVUS_OUT%\novusc.exe (%%v)
