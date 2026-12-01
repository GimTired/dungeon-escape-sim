# FinalExam02 실제 게임 실행기: 지도를 고르고 화면 갱신 간격(ms)을 골라서 진짜 게임을 화면으로 돌린다.
# 내 코드 = FinalExam02\player4.c, 상대 = 교수님 폴더의 player0,1,2,3,5.c (실제 게임과 동일)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
# 빌드 찌꺼기 정리: obj 폴더, game02.exe, 게임이 남긴 run-* 폴더를 지운다.
function Clean-Build {
    Get-Process game02 -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 300
    Remove-Item .\obj -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item .\game02.exe, .\game02.pdb, .\game02.ilk -Force -ErrorAction SilentlyContinue
    Get-ChildItem -Directory -Filter 'run-*' -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path .\game02.exe) { Write-Host '[오류] game02.exe 를 지우지 못했습니다. 실행 중인 게임 창을 모두 닫고 다시 시도하세요.' -ForegroundColor Red; return $false }
    return $true
}
function Build-Game([bool]$Quiet) {
    if (!(Clean-Build)) { return $false }   # 매번 깨끗하게 처음부터 빌드한다 (이전 빌드가 남아 생기는 오류 방지)
    $out = cmd /c ".\build_game.bat 2>&1"
    $ok = Test-Path .\game02.exe
    if (!$Quiet -or !$ok) { $out | ForEach-Object { Write-Host $_ } }
    if (!$ok) { Write-Host '[오류] game02.exe 빌드에 실패했습니다. 위의 메시지(player4.c 의 error 줄)를 확인하세요.' -ForegroundColor Red }
    return $ok
}
# 소스 중 하나라도 game02.exe 보다 새로우면 자동으로 다시 빌드한다.
$sources = @(Get-ChildItem .\build_game.bat, .\patch_main.ps1, ..\FinalExam02\*.c, ..\FinalExam02\*.h)
$newest = ($sources | Measure-Object LastWriteTime -Maximum).Maximum
if (!(Test-Path .\game02.exe) -or $newest -gt (Get-Item .\game02.exe).LastWriteTime) {
    Write-Host '빌드 중...'
    if (!(Build-Game $true)) { Write-Host 'player4.c 를 고친 뒤 b 를 눌러 다시 빌드하세요.' -ForegroundColor Yellow }
}

$maps = @(
    @('../FinalExam02/dungeonmap.dat',      'dungeonmap.dat (본 맵 17x17)'),
    @('../FinalExam02/dungeonmap_13x13.dat','dungeonmap_13x13.dat (13x13)'),
    @('../FinalExam02/Dungeon00.dat',       'Dungeon00 (21x21)'),
    @('maps/Dungeon01_fixed.dat',           'Dungeon01 (21x21, 원본은 BOM/탭 때문에 못 읽어서 고친 복사본)'),
    @('../FinalExam02/Dungeon02.dat',       'Dungeon02 (17x17)')
)
$map = $maps[0][0]
$delay = 2000
$seats = @(0,1,2,3,4,5)   # 플레이어 i 가 맵의 P<seats[i]> 자리에서 시작 (기본: 맵에 적힌 그대로)

while ($true) {
    Write-Host ''
    Write-Host '===== Dungeon Escape 실제 게임 실행02 (내 코드 = FinalExam02\player4.c) ====='
    Write-Host ("  지도: {0}   화면 갱신 간격: {1}ms" -f $map, $delay)
    Write-Host ("  자리: P0~P5 = 맵 자리 {0}   (우리 P4 = 맵 자리 {1})" -f ($seats -join ','), $seats[4])
    Write-Host '  1. 게임 시작'
    Write-Host '  m. 지도 바꾸기'
    Write-Host '  p. 플레이어 시작 자리 조정'
    Write-Host '  t. 턴 간격(틱) 바꾸기'
    Write-Host '  b. player4.c 고친 뒤 다시 빌드 (빌드 정리 후 처음부터)'
    Write-Host '  c. 빌드 정리만 (obj, game02.exe, run-* 폴더 삭제)'
    Write-Host '  0. 종료'
    $c = Read-Host '번호 또는 글자'
    if ($c -eq '0') { break }
    if ($c -eq 'b') { if (Build-Game $false) { Write-Host '빌드 성공: game02.exe' -ForegroundColor Green }; continue }
    if ($c -eq 'c') { if (Clean-Build) { Write-Host '정리 완료.' -ForegroundColor Green }; continue }
    if ($c -eq 'm') {
        for ($i = 0; $i -lt $maps.Count; $i++) { Write-Host ("  {0}. {1}" -f ($i + 1), $maps[$i][1]) }
        $m = Read-Host '지도 번호'; $mi = 0
        if ([int]::TryParse($m, [ref]$mi) -and $mi -ge 1 -and $mi -le $maps.Count) { $map = $maps[$mi - 1][0] } else { Write-Host '잘못된 번호' }
        continue
    }
    if ($c -eq 'p') {
        Write-Host '  1. 맵 기본 자리 (P0~P5 그대로)'
        Write-Host '  2. 우리(P4) 자리만 고르기 (그 자리 주인과 서로 바꿈)'
        Write-Host '  3. 전체 랜덤으로 섞기'
        Write-Host '  4. 직접 지정 (예: 0,1,2,3,4,5 - 플레이어 P0~P5 가 맵의 몇 번 자리에서 시작할지)'
        $m = Read-Host '번호'
        if ($m -eq '1') { $seats = @(0,1,2,3,4,5) }
        elseif ($m -eq '2') {
            $x = Read-Host 'P4 가 설 맵 자리 번호 (0~5)'
            if ($x -match '^[0-5]$') {
                $want = [int]$x; $cur = $seats[4]
                $idx = [Array]::IndexOf($seats, $want)
                $seats[$idx] = $cur; $seats[4] = $want
            } else { Write-Host '잘못된 입력' }
        }
        elseif ($m -eq '3') { $seats = @(0..5 | Get-Random -Count 6) }
        elseif ($m -eq '4') {
            $x = Read-Host '6개를 쉼표로 (0~5 를 한 번씩)'
            $p = @($x -split '[,\s]+' | Where-Object { $_ -match '^[0-5]$' } | ForEach-Object { [int]$_ })
            if ($p.Count -eq 6 -and (($p | Sort-Object -Unique).Count -eq 6)) { $seats = $p } else { Write-Host '잘못된 입력 (0~5 를 한 번씩 6개)' }
        }
        else { Write-Host '잘못된 번호' }
        continue
    }
    if ($c -eq 't') {
        Write-Host '  1. 500ms   2. 1000ms   3. 2000ms(기본)   4. 직접 입력(ms)   5. 최대한 빠르게(0ms)'
        $m = Read-Host '번호'
        if ($m -eq '1') { $delay = 500 } elseif ($m -eq '2') { $delay = 1000 } elseif ($m -eq '3') { $delay = 2000 } elseif ($m -eq '5') { $delay = 0 }
        elseif ($m -eq '4') { $x = Read-Host '몇 ms?'; if ($x -match '^\d+$') { $delay = [int]$x } else { Write-Host '잘못된 입력' } }
        else { Write-Host '잘못된 번호' }
        continue
    }
    if ($c -eq '1') {
        if (!(Test-Path .\game02.exe)) { Write-Host '[오류] game02.exe 가 없습니다. b 를 눌러 빌드하고 에러 메시지를 확인하세요.' -ForegroundColor Red; continue }
        # --auto: 's' 키 대기 없이 바로 시작. 매 턴 상대 AI 계산이 약 1초 걸리면 그 시간이 간격에 포함된다.
        Write-Host '게임 중 Q 또는 ESC 를 누르면 중단하고 로비(메뉴)로 돌아갑니다.'
        Start-Sleep -Seconds 1
        & .\game02.exe --auto --map $map --delay $delay --seats ($seats -join ',')
        Read-Host '엔터를 누르면 로비로 돌아갑니다' | Out-Null
        continue
    }
    Write-Host '잘못된 입력'
}
