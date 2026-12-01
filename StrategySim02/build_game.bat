@echo off
rem 실제 게임(FinalExam02) 빌드: 교수님 소스 전부 + 우리 player4.c 를 그대로 컴파일해서 game02.exe 를 만든다.
rem  - 교수님 파일은 수정하지 않는다. main.c 만 obj\main_game.c 복사본에 --delay <ms> 옵션을 추가해서 쓴다. (patch_main.ps1)
setlocal
cd /d "%~dp0"
call "%~dp0..\StrategySim\vsenv.bat" || exit /b 1
if not exist obj mkdir obj
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0patch_main.ps1" || exit /b 1
set CORE=..\FinalExam02
if "%OUT%"=="" set OUT=game02.exe
cl /nologo /O2 /W3 /sdl /utf-8 /std:c17 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG /I%CORE% /Foobj\ /Fe:%OUT% obj\main_game.c ^
  %CORE%\diagnostics.c %CORE%\display.c %CORE%\feature_tests.c %CORE%\game.c %CORE%\input.c %CORE%\player_names.c %CORE%\ranking.c %CORE%\runner.c %CORE%\snapshot.c %CORE%\tests.c ^
  %CORE%\player0.c %CORE%\player1.c %CORE%\player2.c %CORE%\player3.c %CORE%\player4.c %CORE%\player5.c
