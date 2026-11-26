@echo off
rem 2026-11-26 装备继承（传承卷轴 2538000）隔离 obj 构建
rem 依赖 UIElement::Type 新增 INHERITANCE → EnumMap 尺寸变化 → 整工程 Rebuild（独立 OBJ 目录天然全量）
set "MSBUILD=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
set "OUT=E:\project\MapleStory-Client\build-inherit-20261126"
set "OBJ=E:\project\MapleStory-Client\build-inherit-20261126-obj\\"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%OBJ%" mkdir "%OBJ%"
"%MSBUILD%" "%~dp0MapleStory.sln" /t:Rebuild /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v142 /p:OutDir=%OUT%\\ /p:BaseIntermediateOutputPath=%OBJ% /p:IntermediateOutputPath=%OBJ% /m:1 /nologo /v:minimal /flp:logfile="%~dp0build_inherit_20261126.log" 2>&1
echo EXITCODE=%ERRORLEVEL%
