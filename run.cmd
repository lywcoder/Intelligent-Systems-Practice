@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "oldCP="
for /f "tokens=2 delims=:" %%C in ('chcp') do for %%N in (%%C) do set "oldCP=%%N"
chcp 65001 >nul
set "status=0"

:menu
echo(
echo   智能系统综合实践    C++17
echo   -----------------------------------------------------------
echo   题目                   网页演示             C++ 控制台
echo   18  二项堆             [1] 堆操作           [5] 固定样例
echo   19  全国交通咨询       [8] Dijkstra 推演    [2] 路线查询
echo                          [9] 交通网络
echo   21  图书管理           [7] B+ 树            [3] 借还与索引
echo   26  英汉词典           [6] 红黑树与词典     [4] 固定样例
echo   -----------------------------------------------------------
echo   [B] 编译四题    [T] 运行测试（图书、词典）
echo   [R] 阅读总说明  [D] 打开规范与验收目录      [0] 退出
echo(
rem choice 返回按键在列表中的位置。先保存它，避免后面的命令改变返回值。
choice /C 123456789BTRD0 /N /M "  直接按键选择 "
set "item=%errorlevel%"
if "%item%"=="14" goto done
if "%item%"=="0" goto done
if "%item%"=="255" goto inputError

if "%item%"=="1"  call :openPage "heap\index.html"
if "%item%"=="2"  call :runLab traffic
if "%item%"=="3"  call :runLab books
if "%item%"=="4"  call :runLab dict
if "%item%"=="5"  call :runLab heap
if "%item%"=="6"  call :openPage "dict\index.html"
if "%item%"=="7"  call :openPage "books\index.html"
if "%item%"=="8"  call :openPage "traffic\Dijkstra.html"
if "%item%"=="9"  call :openPage "traffic\index.html"
if "%item%"=="10" call :build
if "%item%"=="11" call :tests
if "%item%"=="12" start "" notepad.exe "README.md"
if "%item%"=="13" start "" "%CD%\docs"
goto menu

:openPage
rem 网页独立运行。第一个空字符串是 start 的窗口标题，第二个参数才是文件名。
if not exist "%~1" (
    echo   找不到 %~1，请检查项目文件是否完整。
    exit /b 1
)
start "" "%~1"
if errorlevel 1 echo   无法打开 %~1，请检查默认浏览器。
exit /b

:runLab
rem 只编译当前题，其他题的编译错误不会挡住本次演示。
call :build --target %1
if errorlevel 1 exit /b 1
set "app=build\%1.exe"
if not exist "%app%" set "app=build\Release\%1.exe"
if not exist "%app%" (
    echo   编译完成但未找到 %1.exe，请检查构建目录和生成器。
    exit /b 1
)
echo(
"%app%"
if errorlevel 1 echo   %1 运行异常，请检查上方提示。
exit /b

:build
rem 首次配置使用 MinGW。已有缓存时沿用原来的生成器。
where cmake.exe >nul 2>&1
if errorlevel 1 (
    echo   找不到 cmake。请检查 PATH，或直接选择网页演示。
    exit /b 1
)
if not exist "build\CMakeCache.txt" (
    cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 (
        echo   配置失败。请检查 g++ 和 mingw32-make，或按 R 查看构建说明。
        exit /b 1
    )
)
rem 没有额外参数时编译四题，有 --target 时只编译指定的目标。
cmake --build build --config Release --parallel 4 %*
if errorlevel 1 (
    echo   编译失败，已停止本次操作。请先处理上面的第一条错误。
    exit /b 1
)
exit /b 0

:tests
call :build --target books dict
if errorlevel 1 exit /b 1
ctest --test-dir build -C Release --output-on-failure --no-tests=error
if errorlevel 1 (
    echo   测试未通过。若没有测试，请在根目录执行 cmake -S . -B build -DBUILD_TESTING=ON
    exit /b 1
)
echo   图书和词典测试通过。其余操作请按 D 查看 plan.md。
exit /b 0

:inputError
echo   无法读取按键，请在 Windows 终端运行 run.cmd。
set "status=1"

:done
if defined oldCP chcp %oldCP% >nul
popd
endlocal & exit /b %status%
