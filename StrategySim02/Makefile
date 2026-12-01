# Linux(gcc) 빌드: make -C StrategySim02   →  ./sim02
# Windows 는 build.bat 을 쓴다. 교수님 원본(FinalExam02)은 건드리지 않고 obj/ 안에 변환된 사본만 만든다.
CC     = gcc
CORE   = ../FinalExam02
OBJ    = obj
CFLAGS = -O2 -w -include linux/compat.h -Ilinux -I$(CORE)

PLAYERS = $(OBJ)/player0.o $(OBJ)/player1.o $(OBJ)/player2.o $(OBJ)/player3.o $(OBJ)/player4.o $(OBJ)/player5.o

sim02: $(OBJ)/sim.o $(OBJ)/opponents.o $(OBJ)/sim_io.o $(OBJ)/game.o $(OBJ)/snapshot_sim.o $(OBJ)/stubs.o $(OBJ)/display_stub.o $(OBJ)/player_names.o $(PLAYERS)
	$(CC) -o $@ $^ -lm

$(OBJ):
	mkdir -p $(OBJ)

$(OBJ)/%.o: %.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJ)/%.o: linux/%.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJ)/game.o: $(CORE)/game.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJ)/player_names.o: $(CORE)/player_names.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJ)/snapshot_sim.o: snapshot_sim.c | $(OBJ)
	sed -e 's/(unsigned int)sizeof(magic), //' -e 's/fscanf_s(/fscanf(/g' -e 's/sscanf_s(/sscanf(/g' snapshot_sim.c > $(OBJ)/snapshot_sim_linux.c
	$(CC) $(CFLAGS) -c $(OBJ)/snapshot_sim_linux.c -o $@
# 플레이어 코드(원본은 그대로): player1 은 함수를 선언 전에 부르는데 gcc 는 이를 오류로 보므로 사본에 앞선 선언만 끼워 넣는다
$(OBJ)/player1.o: $(CORE)/player1.c | $(OBJ)
	sed '0,/#include "player_api.h"/s//#include "player_api.h"\nstatic int p1_active(const Snapshot* s, int i);/' $< > $(OBJ)/player1_linux.c
	$(CC) $(CFLAGS) -c $(OBJ)/player1_linux.c -o $@
$(OBJ)/player%.o: $(CORE)/player%.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ) sim02
