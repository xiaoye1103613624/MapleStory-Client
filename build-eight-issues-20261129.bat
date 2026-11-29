@echo off
rem 2026-11-29 eight-issues batch: pickup/chat/npc/lamp. Fully isolated OutDir+IntDir.
rem /p:IntDir overrides the vcxproj hardcoded $(PlatformTarget)\obj-$(Configuration)\
rem so a concurrent session's Rebuild cannot steal our .obj files.
set "MSBUILD=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
set "OUT=E:\project\MapleStory-Client\build-eight-issues-20261129"
set "OBJ=E:\project\MapleStory-Client\build-eight-issues-20261129-obj\\"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%OBJ%" mkdir "%OBJ%"
"%MSBUILD%" "%~dp0MapleStory.sln" /t:Rebuild /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v142 /p:OutDir=%OUT%\\ /p:IntDir=%OBJ% /p:BaseIntermediateOutputPath=%OBJ% /p:IntermediateOutputPath=%OBJ% /m:1 /nologo /v:minimal /flp:logfile="%~dp0build_eight_issues_20261129.log" 2>&1
echo EXITCODE=%ERRORLEVEL%
