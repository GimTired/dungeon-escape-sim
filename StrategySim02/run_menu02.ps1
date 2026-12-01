# FinalExam02 시뮬레이션 메뉴: 지도 선택 -> 여러 판 돌려서 승률/평균순위를 텍스트로 보여준다. (자리는 매 판 랜덤)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Build-Sim([bool]$Quiet) {
    Remove-Item .\sim02.exe -ErrorAction SilentlyContinue
    $out = cmd /c ".\build.bat 2>&1"
    $ok = Test-Path .\sim02.exe
    if (!$Quiet -or !$ok) { $out | ForEach-Object { Write-Host $_ } }
    if (!$ok) { Write-Host '[오류] sim02.exe 빌드에 실패했습니다. 위의 빌드 메시지를 확인하세요.' -ForegroundColor Red }
    return $ok
}
# 소스(.c/.bat, FinalExam02의 .c/.h) 중 하나라도 sim02.exe 보다 새로우면 자동으로 다시 빌드한다.
$sources = @(Get-ChildItem .\*.c, .\*.bat, ..\FinalExam02\*.c, ..\FinalExam02\*.h)
$newest = ($sources | Measure-Object LastWriteTime -Maximum).Maximum
if (!(Test-Path .\sim02.exe) -or $newest -gt (Get-Item .\sim02.exe).LastWriteTime) {
    Write-Host '빌드 중...'
    if (!(Build-Sim $true)) { Read-Host '엔터를 누르면 종료'; exit 1 }
}

$maps = @(
    @('../FinalExam02/dungeonmap.dat',     'FinalExam02 본 맵 (dungeonmap.dat)'),
    @('../FinalExam02/dungeonmap_13x13.dat','13x13 맵'),
    @('../FinalExam02/Dungeon00.dat',      'Dungeon00'),
    @('maps/Dungeon01_fixed.dat',          'Dungeon01 (원본은 BOM/탭 때문에 못 읽어서 고친 복사본)'),
    @('../FinalExam02/Dungeon02.dat',      'Dungeon02')
)
$map = $maps[0][0]
$scen = @(
    @('e2-teams', '교수님 실제 제출본 5개 (P0,P1,P2,P3,P5) - 실제 상대'),
    @('e2-mixed', 'P0,P1 + 부상자 사냥/출구 지킴/돌진 가상 상대')
)
$scenName = $scen[0][0]
$maxTurns = 1000   # 판당 최대 턴(틱). 이 턴까지 못 나간 사람은 6위로 센다(실제 게임은 1000턴)

while ($true) {
    Write-Host ''
    Write-Host ("===== Dungeon Escape 시뮬레이션 02 (내 코드 = FinalExam02\player4.c, 자리는 매 판 랜덤) =====")
    Write-Host ("  지도: {0}   상대: {1}   판당 최대 턴: {2}" -f $map, $scenName, $maxTurns)
    Write-Host '  1. 승률 보기 - 12판 (약 30분)'
    Write-Host '  2. 승률 보기 - 3판 (약 10분, 빠른 확인)'
    Write-Host '  3. 승률 보기 - 판 수 직접 입력'
    Write-Host '  g. 실제 게임 화면으로 한 판 보기 (턴 간격 선택, 기본 2000ms)'
    Write-Host '  m. 지도 바꾸기'
    Write-Host '  t. 판당 최대 턴(틱) 바꾸기'
    Write-Host '  s. 상대 바꾸기 (실제 제출본 / 가상 혼합)'
    Write-Host '  b. player4.c 고친 뒤 다시 빌드'
    Write-Host '  0. 종료'
    $c = Read-Host '번호 또는 글자'
    if ($c -eq '0') { break }
    if ($c -eq 'b') { if (Build-Sim $false) { Write-Host '빌드 성공: sim02.exe' -ForegroundColor Green }; continue }
    if ($c -eq 'm') {
        for ($i = 0; $i -lt $maps.Count; $i++) { Write-Host ("  {0}. {1}" -f ($i + 1), $maps[$i][1]) }
        $m = Read-Host '지도 번호'; $mi = 0
        if ([int]::TryParse($m, [ref]$mi) -and $mi -ge 1 -and $mi -le $maps.Count) { $map = $maps[$mi - 1][0] } else { Write-Host '잘못된 번호' }
        continue
    }
    if ($c -eq 'g') {
        Write-Host '  턴 간격: 1. 500ms   2. 1000ms   3. 2000ms(실제 게임, 기본)   4. 직접 입력(ms)'
        $m = Read-Host '번호 (엔터=3)'
        $ms = 2000
        if ($m -eq '1') { $ms = 500 } elseif ($m -eq '2') { $ms = 1000 }
        elseif ($m -eq '4') { $x = Read-Host '몇 ms?'; if ($x -match '^\d+$') { $ms = [int]$x } }
        $s = Read-Host 'seed 번호 (엔터=랜덤, 같은 번호면 같은 판을 다시 봄)'
        $seed = if ($s -match '^\d+$') { [int]$s } else { Get-Random -Minimum 1 -Maximum 1000000 }
        & .\sim02.exe --map $map --games 1 --seed $seed --scenario $scenName --max-turns $maxTurns --watch $ms
        Write-Host ("seed {0} (이 번호로 같은 판을 다시 볼 수 있음)" -f $seed)
        Read-Host '엔터를 누르면 메뉴로 돌아갑니다' | Out-Null
        continue
    }
    if ($c -eq 't') {
        Write-Host '  1. 200턴   2. 500턴   3. 1000턴(실제 게임)   4. 직접 입력'
        $m = Read-Host '번호'
        if ($m -eq '1') { $maxTurns = 200 } elseif ($m -eq '2') { $maxTurns = 500 } elseif ($m -eq '3') { $maxTurns = 1000 }
        elseif ($m -eq '4') { $x = Read-Host '몇 턴?'; if ($x -match '^\d+$' -and [int]$x -ge 1) { $maxTurns = [int]$x } else { Write-Host '잘못된 입력' } }
        else { Write-Host '잘못된 번호' }
        continue
    }
    if ($c -eq 's') {
        for ($i = 0; $i -lt $scen.Count; $i++) { Write-Host ("  {0}. {1}" -f ($i + 1), $scen[$i][1]) }
        $m = Read-Host '번호'; $mi = 0
        if ([int]::TryParse($m, [ref]$mi) -and $mi -ge 1 -and $mi -le $scen.Count) { $scenName = $scen[$mi - 1][0] } else { Write-Host '잘못된 번호' }
        continue
    }
    $g = 0
    if ($c -eq '1') { $g = 12 } elseif ($c -eq '2') { $g = 3 }
    elseif ($c -eq '3') { $x = Read-Host '몇 판?'; if ($x -match '^\d+$') { $g = [int]$x } }
    if ($g -lt 1) { Write-Host '잘못된 입력'; continue }
    $s = Read-Host 'seed 번호 (엔터=랜덤, 같은 번호면 같은 판을 다시 돌림)'
    $seed = if ($s -match '^\d+$') { [int]$s } else { Get-Random -Minimum 1 -Maximum 1000000 }
    Write-Host ("실행 중... (seed {0}, 한 판에 2~3분)" -f $seed)
    cmd /c ".\sim02.exe --map $map --games $g --seed $seed --scenario $scenName --max-turns $maxTurns"
    Write-Host '표의 1위%/3위내%/평균순위를 보세요. 평균순위가 낮을수록 좋습니다.'
}
