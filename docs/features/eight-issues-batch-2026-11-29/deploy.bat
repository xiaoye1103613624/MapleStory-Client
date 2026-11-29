@echo off
rem Deploy eight-issues-20261129 build to live. Run ONLY after the concurrent
rem build session has fully exited. Verify SHA before and after.
set "SRC=E:\project\MapleStory-Client\build-eight-issues-20261129\MapleStory.exe"
set "LIVE=E:\MXD\BeiDou-Client-xy\MapleStory.exe"
set "BAK=E:\MXD\BeiDou-Client-xy\_backup_eightissues_20261129"
echo EXPECTED_SRC_SHA=c86016380037712f904225e41ff42063cf6702959648776cc48410955102b3d3
certutil -hashfile "%SRC%" SHA256
echo --- LIVE SHA BEFORE (expect 8f5d08f8... or whatever current) ---
certutil -hashfile "%LIVE%" SHA256
echo.
echo CLOSE all MapleStory.exe / launcher before continuing, then press any key...
pause >nul
if not exist "%BAK%" mkdir "%BAK%"
copy /Y "%LIVE%" "%BAK%\MapleStory.exe.before-eightissues"
copy /Y "%SRC%" "%LIVE%"
echo --- LIVE SHA AFTER (must equal EXPECTED_SRC_SHA) ---
certutil -hashfile "%LIVE%" SHA256
echo DONE. Re-check this SHA after launching the login (it may roll back).
