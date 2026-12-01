# 교수님 main.c 는 건드리지 않고, obj\main_game.c 라는 복사본에만 아래 기능을 추가한다.
#  1) --delay <ms> : 화면 갱신 간격(원본은 500ms 고정, --fast 만 있음)
#  3) --seed <n> --noise <퍼센트> : P4(우리)를 뺀 상대가 매 턴 확률적으로 엉뚱한 명령을 내서 같은 맵/자리여도 판마다 양상이 달라진다 (같은 seed = 같은 판)
#  2) 게임 중 Q 또는 ESC : 게임을 중단하고 로비(메뉴)로 돌아간다
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force obj | Out-Null
$src = Get-Content -Raw -Encoding UTF8 '..\FinalExam02\main.c'
function Patch([string]$old, [string]$new) {
    if (!$script:src.Contains($old)) { Write-Host ("[오류] main.c 에서 패치할 위치를 못 찾았습니다: " + $old) -ForegroundColor Red; exit 1 }
    $script:src = $script:src.Replace($old, $new)
}
Patch '#include <windows.h>' ("#include <windows.h>`r`n#include <conio.h>`r`nstatic unsigned long long noise_rng_ = 88172645463325252ULL;`r`nstatic int noise_pct_ = 0;`r`nstatic unsigned int noise_next_(void) { noise_rng_ ^= noise_rng_ << 13; noise_rng_ ^= noise_rng_ >> 7; noise_rng_ ^= noise_rng_ << 17; return (unsigned int)(noise_rng_ >> 11); }")
Patch 'else if (strcmp(argv[i], "--auto") == 0) automatic = 1;' ('else if (strcmp(argv[i], "--auto") == 0) automatic = 1;' + "`r`n        else if (strcmp(argv[i], `"--delay`") == 0 && i + 1 < argc) delay = atoi(argv[++i]);`r`n        else if (strcmp(argv[i], `"--noise`") == 0 && i + 1 < argc) noise_pct_ = atoi(argv[++i]);`r`n        else if (strcmp(argv[i], `"--seed`") == 0 && i + 1 < argc) noise_rng_ = 88172645463325252ULL ^ ((unsigned long long)_strtoui64(argv[++i], NULL, 10) * 2654435761ULL + 1ULL);")
Patch '        game_begin_turn(&game);' ("        if (_kbhit()) { int key_ = _getch(); if (key_ == 'q' || key_ == 'Q' || key_ == 27) { puts(`"`\n로비로 돌아갑니다...`"); goto done; } }`r`n        game_begin_turn(&game);")
Patch 'if (wait) Sleep((DWORD)wait);' 'while (wait) { unsigned int slice_ = wait > 50 ? 50 : wait; if (_kbhit()) break; Sleep((DWORD)slice_); wait -= slice_; }'
Patch 'game_resolve(&game, commands);' ("for (i = 0; i < PLAYER_COUNT; ++i) if (i != 4 && noise_pct_ > 0 && game.players[i].hp > 0 && !game.players[i].rank && (int)(noise_next_() % 100) < noise_pct_) commands[i] = (Command)(noise_next_() % 16);`r`n        game_resolve(&game, commands);")
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'obj\main_game.c'), $src, (New-Object Text.UTF8Encoding($true)))
