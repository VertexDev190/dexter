@echo off
setlocal
set ZIG=C:\Users\sami\tools\zig-x86_64-windows-0.17.1\zig.exe
cd /d %~dp0
if not exist dist mkdir dist
echo [1/4] dexter.dll
"%ZIG%" cc -shared -O2 -Wall -Wextra -finput-charset=UTF-8 -o dist\dexter.dll src\dexter.c -lm -lgdi32 -luser32 || exit /b 1
echo [2/4] unit tests
"%ZIG%" cc -O2 -Wall -Wextra -finput-charset=UTF-8 -o dist\test_logic.exe tests\test_logic.c -lm || exit /b 1
dist\test_logic.exe || exit /b 1
"%ZIG%" cc -O2 -Wall -Wextra -mavx2 -o dist\test_scr_stub.exe tests\test_scr_stub.c || exit /b 1
dist\test_scr_stub.exe || exit /b 1
"%ZIG%" cc -O2 -Wall -Wextra -o dist\test_text_stub.exe tests\test_text_stub.c || exit /b 1
dist\test_text_stub.exe || exit /b 1
"%ZIG%" cc -O2 -Wall -Wextra -finput-charset=UTF-8 -Wno-unused-function -o dist\test_phone.exe tests\test_phone.c -lm -lgdi32 -luser32 || exit /b 1
dist\test_phone.exe || exit /b 1
set VISE_SRC=third_party_src\vise\src\letilav0-VISE-33a1366
if exist "%VISE_SRC%\core\include\vise\game_ui.hpp" (
    "%ZIG%" cc -O2 -Wall -Wextra -I "%VISE_SRC%\core\include" -I "%VISE_SRC%\sdk\include" -o dist\test_vise_abi.exe tests\test_vise_abi.c || exit /b 1
    dist\test_vise_abi.exe || exit /b 1
) else echo VISE source is not here: table layout test skipped
echo [3/4] smoke host
"%ZIG%" cc -O2 -Wall -Wextra -finput-charset=UTF-8 -municode -o dist\smoke_host.exe tools\smoke_host.c || exit /b 1
echo [4/4] menu and phone previews
"%ZIG%" cc -O2 -Wall -Wextra -finput-charset=UTF-8 -municode -Wno-unused-function -o dist\menu_preview.exe tools\menu_preview.c -lm -lgdi32 -luser32 || exit /b 1
"%ZIG%" cc -O2 -Wall -Wextra -finput-charset=UTF-8 -municode -Wno-unused-function -o dist\phone_preview.exe tools\phone_preview.c -lm -lgdi32 -luser32 || exit /b 1
echo OK
