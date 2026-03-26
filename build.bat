@echo off
REM RTKLIB Bridge DLL 编译脚本 (Windows)
REM 支持 MSVC 和 MinGW-w64 编译器

setlocal EnableDelayedExpansion

echo ============================================
echo RTKLIB Bridge DLL 编译脚本
echo ============================================

REM 检测编译器
where cl >nul 2>&1
if %ERRORLEVEL% == 0 (
    echo 检测到 MSVC 编译器
    set COMPILER=MSVC
    goto :build_msvc
)

where gcc >nul 2>&1
if %ERRORLEVEL% == 0 (
    echo 检测到 GCC 编译器
    set COMPILER=GCC
    goto :build_gcc
)

echo 错误：未找到编译器！
echo 请安装 Visual Studio 或 MinGW-w64
exit /b 1

REM ==================== MSVC 编译 ====================
:build_msvc

echo.
echo 使用 MSVC 编译...

REM 创建构建目录
if not exist build_msvc mkdir build_msvc
cd build_msvc

REM 生成 CMake 项目
cmake -G "Visual Studio 17 2022" -A x64 ..
if %ERRORLEVEL% neq 0 (
    echo CMake 配置失败！
    exit /b 1
)

REM 编译
cmake --build . --config Release
if %ERRORLEVEL% neq 0 (
    echo 编译失败！
    exit /b 1
)

echo.
echo 编译成功！
echo 输出文件: %cd%\Release\rtklib_bridge.dll
echo.

REM 复制到项目目录
copy /Y Release\rtklib_bridge.dll ..\..\ >nul

cd ..
goto :end

REM ==================== GCC 编译 ====================
:build_gcc

echo.
echo 使用 GCC 编译...

REM 创建构建目录
if not exist build_gcc mkdir build_gcc
cd build_gcc

REM 生成 CMake 项目
cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ..
if %ERRORLEVEL% neq 0 (
    echo CMake 配置失败！
    exit /b 1
)

REM 编译
mingw32-make -j%NUMBER_OF_PROCESSORS%
if %ERRORLEVEL% neq 0 (
    echo 编译失败！
    exit /b 1
)

echo.
echo 编译成功！
echo 输出文件: %cd%\rtklib_bridge.dll
echo.

REM 复制到项目目录
copy /Y rtklib_bridge.dll ..\..\ >nul

cd ..
goto :end

REM ==================== 结束 ====================
:end

echo ============================================
echo 编译完成！
echo ============================================

endlocal
