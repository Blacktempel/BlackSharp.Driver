@ECHO OFF
SETLOCAL

PUSHD "%~dp0" || EXIT /B 1

CALL :RemoveDirectory ".\TestResults"
CALL :RemoveDirectory ".\x64"

FOR /D %%D IN (
    ".\BlackSharp.*"
    ".\Tools\BlackSharp.Tools.*"
    ".\UnitTests\BlackSharp.*"
) DO (
    CALL :RemoveDirectory "%%~fD\bin"
    CALL :RemoveDirectory "%%~fD\obj"
    CALL :RemoveDirectory "%%~fD\TestResults"
)

POPD
ENDLOCAL
EXIT /B 0

:RemoveDirectory
IF EXIST "%~1" RMDIR /S /Q "%~1"
EXIT /B 0
