@echo off
rem finds Node.js (or the ImperfectLab desktop app's built-in runtime) and runs the Turlin Engine installer on this folder's port
setlocal
set "HERE=%~dp0"
set "PORT=%~1"
if "%PORT%"=="" set "PORT=%HERE%.."
set "NODE="
where node >nul 2>nul && set "NODE=node"
if not defined NODE for /d %%D in ("%LOCALAPPDATA%\Programs\*imperfect*") do for %%E in ("%%D\*.exe") do if not defined NODE (set "NODE=%%E" & set "ELECTRON_RUN_AS_NODE=1")
if not defined NODE (
  echo Node.js was not found. It is needed once, to build Turlin Engine on this PC from your own copy of the game.
  choice /m "Install Node.js LTS now with winget"
  if errorlevel 2 exit /b 1
  winget install -e --id OpenJS.NodeJS.LTS --accept-package-agreements --accept-source-agreements
  set "PATH=%PATH%;%ProgramFiles%\nodejs"
  set "NODE=node"
)
"%NODE%" "%HERE%turlin_install.js" "%PORT%" %2 %3 %4
endlocal
