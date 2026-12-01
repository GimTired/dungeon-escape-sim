# FinalExam02 실제 게임 실행기: 지도를 고르고 화면 갱신 간격(ms)을 골라서 진짜 게임을 화면으로 돌린다.
# 내 코드 = FinalExam02\player4.c, 상대 = 교수님 폴더의 player0,1,2,3,5.c (실제 게임과 동일)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Build-Game([bool]$Quiet) {
    Remove-Item .\game02.exe -ErrorAction SilentlyContinue
    $out = cmd /c ".\build_game.bat 2>&1"
    $ok = Test-Path .\game02.exe
    if (!$Quiet -or !$ok) { $out | ForEach-Object { Write-Host $_ } }
    if (!$ok) { Write-Host '[오류] game02.exe 빌드에 실패했습니다. 위의 빌드 메시지를 확인하세요.' -ForegroundColor Red }
    return $ok
}
# 소스 중 하나라도 game02.exe 보다 새로우면 자동으로 다시 빌드한다.
$sources = @(Get-ChildItem .\build_game.bat, .\patch_main.ps1, ..\FinalExam02\*.c, ..\FinalExam02\*.h)
$newest = ($sources | Measure-Object LastWriteTime -Maximum).Maximum
if (!(Test-Path .\game02.exe) -or $newest -gt (Get-Item .\game02.exe).LastWriteTime) {
    Write-Host '빌드 중...'
    if (!(Build-Game $true)) { Read-Host '엔터를 누르면 종료'; exit 1 }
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

while ($true) {
    Write-Host ''
    Write-Host '===== Dungeon Escape 실제 게임 실행02 (내 코드 = FinalExam02\player4.c) ====='
    Write-Host ("  지도: {0}   화면 갱신 간격: {1}ms" -f $map, $delay)
    Write-Host '  1. 게임 시작'
    Write-Host '  m. 지도 바꾸기'
    Write-Host '  t. 턴 간격(틱) 바꾸기'
    Write-Host '  b. player4.c 고친 뒤 다시 빌드'
    Write-Host '  0. 종료'
    $c = Read-Host '번호 또는 글자'
    if ($c -eq '0') { break }
    if ($c -eq 'b') { if (Build-Game $false) { Write-Host '빌드 성공: game02.exe' -ForegroundColor Green }; continue }
    if ($c -eq 'm') {
        for ($i = 0; $i -lt $maps.Count; $i++) { Write-Host ("  {0}. {1}" -f ($i + 1), $maps[$i][1]) }
        $m = Read-Host '지도 번호'; $mi = 0
        if ([int]::TryParse($m, [ref]$mi) -and $mi -ge 1 -and $mi -le $maps.Count) { $map = $maps[$mi - 1][0] } else { Write-Host '잘못된 번호' }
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
        # --auto: 's' 키 대기 없이 바로 시작. 매 턴 상대 AI 계산이 약 1초 걸리면 그 시간이 간격에 포함된다.
        & .\game02.exe --auto --map $map --delay $delay
        Read-Host '엔터를 누르면 메뉴로 돌아갑니다' | Out-Null
        continue
    }
    Write-Host '잘못된 입력'
}
