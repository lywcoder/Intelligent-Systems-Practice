@echo off
setlocal
pushd "%~dp0" || exit /b 1

:menu
echo.
echo   Data Structures Lab  /  C++17
echo   1. Binomial heap     (HTML)
echo   2. Traffic planner
echo   3. B+ tree library (console)
echo   4. Red-black tree and dictionary (console)
echo   5. Binomial heap     (console)
echo   6. Red-black tree and dictionary (HTML)
echo   7. B+ tree (HTML)
echo   T. Run all tests
echo   0. Exit
choice /C 1234567T0 /N /M "Select [1-7, T, 0]: "
if errorlevel 9 goto done
if not errorlevel 2 goto html
set "selection=%errorlevel%"
if "%selection%"=="6" goto dicthtml
if "%selection%"=="7" goto bookshtml
if not exist "build\CMakeCache.txt" (
    cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 goto failed
)
cmake --build build --parallel 4
if errorlevel 1 goto failed
if "%selection%"=="8" goto tests
if "%selection%"=="5" goto heap
if "%selection%"=="4" goto dict
if "%selection%"=="3" goto books
if "%selection%"=="2" goto traffic
goto done

:html
start "" "heap\index.html"
goto menu
:dicthtml
start "" "dict\index.html"
goto menu
:bookshtml
start "" "books\index.html"
goto menu
:traffic
"build\traffic.exe"
goto menu
:books
"build\books.exe"
goto menu
:dict
"build\dict.exe"
goto menu
:heap
"build\heap.exe"
goto menu
:tests
ctest --test-dir build --output-on-failure
goto menu

:failed
echo Build failed. Check CMake, g++ and mingw32-make in PATH.
pause
popd
exit /b 1
:done
popd
endlocal
