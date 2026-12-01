@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"
echo ===== Dungeon Escape 시뮬레이션 실행02 (FinalExam02, 내 코드 = FinalExam02\player4.c) =====
echo.
echo 먼저 최신 player4.c 로 다시 빌드합니다...
if exist sim02.exe del sim02.exe
call build.bat
if not exist sim02.exe (
    echo.
    echo [오류] 빌드에 실패했습니다. 위의 메시지를 확인하세요.
    pause
    exit /b 1
)
echo 빌드 성공.
:menu
echo.
echo   1. 빠른 확인 (3판, 약 10분)
echo   2. 보통 (12판, 약 30분) - 코드 고친 뒤 평균 순위 비교용
echo   3. 판 수와 시드를 직접 입력
echo   0. 종료
set /p C=번호:
if "%C%"=="0" exit /b 0
set GAMES=
set SEED=4400
if "%C%"=="1" set GAMES=3
if "%C%"=="2" set GAMES=12
if "%C%"=="3" (
    set /p GAMES=판 수:
    set /p SEED=시드(기본 4400):
)
if "%GAMES%"=="" goto menu
echo.
echo 실행 중... (한 판에 2~3분 걸립니다. 끝나면 결과표가 나옵니다)
sim02.exe --games %GAMES% --seed %SEED% --teams ours,p0,p1,p2,p3,p5 --map ..\FinalExam02\dungeonmap.dat
echo.
echo 표의 "평균순위"가 낮을수록 좋습니다. (ours = 밥풀릭스)
goto menu
