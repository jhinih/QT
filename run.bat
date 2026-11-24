@echo off
chcp 65001 >nul
rem ============================================================
rem  One-click launcher for the portable build.
rem  Double-click this file to start HospitalClinicSys.exe.
rem  Default account: admin / 123456
rem ============================================================
cd /d "%~dp0build"
if not exist "HospitalClinicSys.exe" (
    echo [ERROR] build\HospitalClinicSys.exe not found.
    echo Please open CMakeLists.txt in Qt Creator and build the project first.
    pause
    exit /b 1
)
start "" "HospitalClinicSys.exe"
echo HospitalClinicSys started. Login: admin / 123456
timeout /t 2 >nul
