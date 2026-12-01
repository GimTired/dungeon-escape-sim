@echo off
rem FinalExam02 시뮬레이터 빌드(Windows, Visual Studio). 교수님 코어(game.c, snapshot.c 대신 snapshot_sim.c, player_names.c)를 그대로 링크한다.
rem  - ours = FinalExam02\player4.c, 상대 = FinalExam02\player0,1,2,3,5.c (각 조 제출본, 수정 없이 링크)
rem  - Windows 에서는 교수님 display.c 를 그대로 링크해서 --watch 로 실제 게임 화면을 볼 수 있다. (Linux/Makefile 은 빈 화면 함수 linux\display_stub.c)
setlocal
cd /d "%~dp0"
call "%~dp0..\StrategySim\vsenv.bat" || exit /b 1
if not exist obj mkdir obj
set CORE=..\FinalExam02
if "%OUT%"=="" set OUT=sim02.exe
cl /nologo /O2 /W3 /sdl /utf-8 /std:c17 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG /I%CORE% %* /Foobj\ /Fe:%OUT% sim.c opponents.c sim_io.c snapshot_sim.c ^
  %CORE%\game.c %CORE%\display.c %CORE%\player_names.c ^
  %CORE%\player0.c %CORE%\player1.c %CORE%\player2.c %CORE%\player3.c %CORE%\player4.c %CORE%\player5.c
