# 교수님 main.c 는 건드리지 않고, obj\main_game.c 라는 복사본에만 아래 기능을 추가한다.
#  1) --delay <ms> : 화면 갱신 간격(원본은 500ms 고정, --fast 만 있음)
#  2) 게임 중 Q 또는 ESC : 게임을 중단하고 로비(메뉴)로 돌아간다
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force obj | Out-Null
$src = Get-Content -Raw -Encoding UTF8 '..\FinalExam02\main.c'
function Patch([string]$old, [string]$new) {
    if (!$script:src.Contains($old)) { Write-Host ("[오류] main.c 에서 패치할 위치를 못 찾았습니다: " + $old) -ForegroundColor Red; exit 1 }
    $script:src = $script:src.Replace($old, $new)
}
Patch '#include <windows.h>' ("#include <windows.h>`r`n#include <conio.h>")
Patch 'else if (strcmp(argv[i], "--auto") == 0) automatic = 1;' ('else if (strcmp(argv[i], "--auto") == 0) automatic = 1;' + "`r`n        else if (strcmp(argv[i], `"--delay`") == 0 && i + 1 < argc) delay = atoi(argv[++i]);")
Patch '        game_begin_turn(&game);' ("        if (_kbhit()) { int key_ = _getch(); if (key_ == 'q' || key_ == 'Q' || key_ == 27) { puts(`"`\n로비로 돌아갑니다...`"); goto done; } }`r`n        game_begin_turn(&game);")
Patch 'if (wait) Sleep((DWORD)wait);' 'while (wait) { unsigned int slice_ = wait > 50 ? 50 : wait; if (_kbhit()) break; Sleep((DWORD)slice_); wait -= slice_; }'
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'obj\main_game.c'), $src, (New-Object Text.UTF8Encoding($true)))
