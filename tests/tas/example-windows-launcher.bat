@echo off

rem [Plugins] Changed start: the new name of the DLL.
rem [Plugins] Original: %~dp0Injector.exe "D:\Games\SteamLibrary\steamapps\common\Half-Life\hl.exe" %* > nul
%~dp0Injector.exe -dllname BunnymodXT-Plugin.dll "D:\Games\SteamLibrary\steamapps\common\Half-Life\hl.exe" %* > nul
rem [Plugins] Changed end.

:loop
tasklist | find "hl.exe" > nul
if not errorlevel 1 (
    timeout /T 1 > nul
    goto loop
)
