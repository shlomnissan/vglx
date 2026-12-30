@echo off
setlocal

set "BUILD_DIR=%~1"
if not defined BUILD_DIR set "BUILD_DIR=build"

echo Generating Doxygen documentation
cmake -S . -B "%BUILD_DIR%" -D VGLX_BUILD_DOCS=ON || exit /b 1
cmake --build "%BUILD_DIR%" --target doxygen || exit /b 1

python -X utf8 -m tools.doxy_press.main "%BUILD_DIR%\docs\xml" docs
exit /b %errorlevel%
