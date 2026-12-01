# 교수님 main.c 는 건드리지 않고, obj\main_game.c 라는 복사본에만 "--delay <ms>" 옵션을 추가한다.
# (원본 main.c 는 화면 갱신 간격이 500ms 고정이고 --fast 만 있다.)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force obj | Out-Null
$src = Get-Content -Raw -Encoding UTF8 '..\FinalExam02\main.c'
$old = 'else if (strcmp(argv[i], "--auto") == 0) automatic = 1;'
if (!$src.Contains($old)) { Write-Host '[오류] main.c 에서 패치할 위치를 못 찾았습니다.' -ForegroundColor Red; exit 1 }
$new = $old + "`r`n        else if (strcmp(argv[i], `"--delay`") == 0 && i + 1 < argc) delay = atoi(argv[++i]);"
$src = $src.Replace($old, $new)
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'obj\main_game.c'), $src, (New-Object Text.UTF8Encoding($true)))
