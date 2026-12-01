# 교수님 main.c 는 건드리지 않고, obj\main_game.c 라는 복사본에만 아래 기능을 추가한다.
#  1) --delay <ms> : 화면 갱신 간격(원본은 500ms 고정, --fast 만 있음)
#  3) --seats a,b,c,d,e,f : 플레이어 i 의 시작 자리를 맵의 P<a> 자리 등으로 바꾼다 (0~5 순열)
#  2) 게임 중 Q 또는 ESC : 게임을 중단하고 로비(메뉴)로 돌아간다
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force obj | Out-Null
$src = Get-Content -Raw -Encoding UTF8 '..\FinalExam02\main.c'
function Patch([string]$old, [string]$new) {
    if (!$script:src.Contains($old)) { Write-Host ("[오류] main.c 에서 패치할 위치를 못 찾았습니다: " + $old) -ForegroundColor Red; exit 1 }
    $script:src = $script:src.Replace($old, $new)
}
Patch '#include <windows.h>' ("#include <windows.h>`r`n#include <conio.h>`r`nstatic const char *seats_arg_ = NULL;")
Patch 'else if (strcmp(argv[i], "--auto") == 0) automatic = 1;' ('else if (strcmp(argv[i], "--auto") == 0) automatic = 1;' + "`r`n        else if (strcmp(argv[i], `"--delay`") == 0 && i + 1 < argc) delay = atoi(argv[++i]);`r`n        else if (strcmp(argv[i], `"--seats`") == 0 && i + 1 < argc) seats_arg_ = argv[++i];")
Patch '        game_begin_turn(&game);' ("        if (_kbhit()) { int key_ = _getch(); if (key_ == 'q' || key_ == 'Q' || key_ == 27) { puts(`"`\n로비로 돌아갑니다...`"); goto done; } }`r`n        game_begin_turn(&game);")
Patch 'if (wait) Sleep((DWORD)wait);' 'while (wait) { unsigned int slice_ = wait > 50 ? 50 : wait; if (_kbhit()) break; Sleep((DWORD)slice_); wait -= slice_; }'
$seatCode = 'if (seats_arg_) { Position sp_[PLAYER_COUNT]; int perm_[PLAYER_COUNT], used_[PLAYER_COUNT] = {0}, n_ = 0, bad_ = 0; const char *q_ = seats_arg_; while (*q_ && n_ < PLAYER_COUNT) { if (*q_ >= ''0'' && *q_ < ''0'' + PLAYER_COUNT) { int v_ = *q_ - ''0''; if (used_[v_]) bad_ = 1; used_[v_] = 1; perm_[n_++] = v_; } ++q_; } if (n_ != PLAYER_COUNT || bad_) { fputs("--seats 는 0~5 를 한 번씩 6개 (예: 0,1,2,3,4,5)\n", stderr); return 1; } for (i = 0; i < PLAYER_COUNT; ++i) sp_[i] = game.players[i].spawn; for (i = 0; i < PLAYER_COUNT; ++i) game.players[i].pos = game.players[i].spawn = sp_[perm_[i]]; }'
Patch '    snprintf(run_dir, sizeof(run_dir), "%s\\run-%lu-%llu"' ("    " + $seatCode + "`r`n    snprintf(run_dir, sizeof(run_dir), `"%s\\run-%lu-%llu`"")
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'obj\main_game.c'), $src, (New-Object Text.UTF8Encoding($true)))
