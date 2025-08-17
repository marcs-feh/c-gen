@echo off

setlocal

set cc=clang
set cflags=-std=c11 -fno-strict-aliasing -fwrapv -O0 -g
set wflags=-Wall -Wextra -Werror=return-type -D_CRT_SECURE_NO_WARNINGS

echo [Code generation]
%cc% %cflags% %wflags% generate.c -o generate.exe
if %ERRORLEVEL% NEQ 0 GOTO ERROR

generate.exe
if %ERRORLEVEL% NEQ 0 GOTO ERROR

rem --------------------------------------------
:SUCCESS
exit /b 0

:ERROR
exit /b 1
