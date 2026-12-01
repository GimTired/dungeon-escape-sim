# StrategySim02 — FinalExam02 시뮬레이터

교수님 FinalExam02 의 실제 플레이어 코드(player0,1,2,3,5.c)와 우리 `player4.c`(밥풀릭스)를
한 판에 붙여서 돌리는 시뮬레이터입니다. `../FinalExam02/` 의 파일을 그대로 링크합니다.

- 교수님 코드 출처: Hanneoul/DigitalContentsProgramming2, 커밋 10fbff4 (FinalExam02)
- 교수님 파일은 수정하지 않습니다. (player1.c 의 선언 순서 문제는 빌드할 때 복사본에만 sed 로 보정)

## 가장 쉬운 실행 (Windows)

`시뮬레이션실행02.bat` 더블클릭 → 지도 선택, 턴 간격(ms, 기본 2000) 선택 → 교수님 실제 게임이 화면으로 돌아갑니다.
(player4.c 를 고치면 다음 실행 때 자동으로 다시 빌드. 교수님 파일은 수정하지 않고, main.c 복사본에만 --delay 옵션을 추가해서 씁니다.)

아래 sim02(여러 판 돌려 승률 보는 시뮬레이터)는 메뉴와 별개로 직접 실행할 수 있습니다.

## 빌드

Linux:

    make -C StrategySim02        # ./sim02 생성

Windows (미검증): `StrategySim02\build.bat`  (Visual Studio 필요, sim02.exe 생성)

## 실행

    ./sim02 --games 12 --seed 4400 --teams ours,p0,p1,p2,p3,p5 --map ../FinalExam02/dungeonmap.dat

- `ours` = FinalExam02/player4.c, `p0..p5` = 교수님 플레이어
- 상대 코드(P5 등)의 계산이 무거워서 한 판에 2~3분 걸립니다. `--games` 는 작게 시작하세요.
- 시드 4400 은 튜닝용, 7700 은 검증용으로 썼습니다.

## 구성

- `sim.c` : 시뮬레이터 본체 (게임 규칙 + 충전 규칙 + 키 드롭 규칙 검사)
- `opponents.c` : 보조 가상 상대 전략
- `sim_io.c` : 파일/메모리 파일(`mem:`) 처리 대체 (플레이어의 memory 파일 지원)
- `snapshot_sim.c` : FinalExam02/snapshot.c 를 시뮬용으로 단순화한 복사본.
  교수님 snapshot.c 가 바뀌면 다시 복사해서 snapshot_write 를 직접 쓰기로 바꿔야 합니다.
- `linux/` : gcc 용 호환 shim (windows.h, MSVC secure CRT 등)
