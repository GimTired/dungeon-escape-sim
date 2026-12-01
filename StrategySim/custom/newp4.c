#include "player_api.h"
#include <limits.h>

#define INF_VAL 1000000
#define TACTICAL_MAGIC 0x50345441U /* "P4TA" */
#define HISTORY_MAX 8

typedef struct TacticalMemory {
    unsigned int magic;
    int turn;
    Position prev_positions[PLAYER_COUNT];
    Position move_history[HISTORY_MAX]; /* [0]이 가장 최근 위치 */
    int history_len;
    int last_command;
} TacticalMemory;

typedef struct EnemyIntel {
    int id;
    int active;             /* hp > 0 && rank == 0 */
    int can_act_next;       /* rest == 0 여부 */
    int has_key;
    int hp;
    Position cur_pos;
    Position prev_pos;
    Position pred_pos;      /* 지형 및 목표를 반영한 다음 턴 유력 위치 */
    int dist_to_key;
    int dist_to_exit;
} EnemyIntel;

static const int DX[4] = { 0, 0, -1, 1 };
static const int DY[4] = { -1, 1, 0, 0 };

/* =========================================================================
 * 1. 기본 유틸리티 및 맵 안전 검사 함수
 * ========================================================================= */
static int abs_int(int v) {
    return (v < 0) ? -v : v;
}

static int min_int(int a, int b) {
    return (a < b) ? a : b;
}

static int max_int(int a, int b) {
    return (a > b) ? a : b;
}

static int manhattan_dist(Position a, Position b) {
    return abs_int(a.x - b.x) + abs_int(a.y - b.y);
}

static int get_map_size(const Snapshot *s) {
    if (s->size > 0 && s->size <= MAP_MAX) {
        return s->size;
    }
    return MAP_MAX;
}

static int is_in_bounds(const Snapshot *s, int x, int y) {
    int n = get_map_size(s);
    return (x >= 0 && x < n && y >= 0 && y < n);
}

static int is_passable(const Snapshot *s, int x, int y, int allow_exit) {
    char tile;
    if (!is_in_bounds(s, x, y)) {
        return 0;
    }
    tile = s->terrain[y][x];
    if (tile == '#') {
        return 0;
    }
    if (tile == 'E' && !allow_exit) {
        return 0;
    }
    return 1;
}

static int is_occupied(const Snapshot *s, int x, int y, int ignore_player) {
    int i;
    for (i = 0; i < PLAYER_COUNT; i++) {
        if (i == ignore_player) {
            continue;
        }
        if (s->players[i].hp > 0 && s->players[i].rank == 0) {
            if (s->players[i].pos.x == x && s->players[i].pos.y == y) {
                return 1;
            }
        }
    }
    return 0;
}

/* 특정 칸 주변의 열린 통로(탈출구) 개수 계산 (막다른 골목 판별용) */
static int count_open_neighbors(const Snapshot *s, int x, int y, int allow_exit) {
    int d;
    int cnt = 0;
    for (d = 0; d < 4; d++) {
        int nx = x + DX[d];
        int ny = y + DY[d];
        if (is_passable(s, nx, ny, allow_exit) && !is_occupied(s, nx, ny, s->self)) {
            cnt++;
        }
    }
    return cnt;
}

/* =========================================================================
 * 2. 턴 간 상태 영속화 (파일 입출력 및 무결성 검증)
 * ========================================================================= */
static void make_memory_filepath(const char *state_path, char *out_buf, size_t buf_size) {
    const char *s1 = NULL;
    const char *s2 = NULL;
    const char *sep = NULL;

    if (buf_size == 0) {
        return;
    }
    out_buf[0] = '\0';

    if (state_path != NULL) {
        s1 = strrchr(state_path, '/');
        s2 = strrchr(state_path, '\\');
        sep = (s1 > s2) ? s1 : s2;
    }

    if (sep != NULL) {
        size_t dir_len = (size_t)(sep - state_path + 1);
        if (dir_len + 16 < buf_size) {
            memcpy(out_buf, state_path, dir_len);
            out_buf[dir_len] = '\0';
            strcat_s(out_buf, buf_size, "p4_tactical.dat");
            return;
        }
    }
    strcpy_s(out_buf, buf_size, "p4_tactical.dat");
}

static int load_tactical_memory(const char *path, TacticalMemory *mem) {
    FILE *fp = NULL;
    size_t read_items = 0;

    memset(mem, 0, sizeof(TacticalMemory));
    if (path == NULL || path[0] == '\0') {
        return 0;
    }

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return 0;
    }

    read_items = fread(mem, sizeof(TacticalMemory), 1, fp);
    fclose(fp);

    if (read_items != 1 || mem->magic != TACTICAL_MAGIC) {
        memset(mem, 0, sizeof(TacticalMemory));
        return 0;
    }
    return 1;
}

static void save_tactical_memory(const char *path, const TacticalMemory *mem) {
    FILE *fp = NULL;
    if (path == NULL || path[0] == '\0') {
        return;
    }

    fp = fopen(path, "wb");
    if (fp == NULL) {
        return;
    }

    fwrite(mem, sizeof(TacticalMemory), 1, fp);
    fclose(fp);
}

/* =========================================================================
 * 3. BFS 거리 맵 & Dijkstra 안전 경로 탐색 엔진
 * ========================================================================= */
static void compute_bfs_distances(
    const Snapshot *s,
    Position origin,
    int allow_exit,
    int block_players,
    int dist_out[MAP_MAX][MAP_MAX]
) {
    Position queue[MAP_MAX * MAP_MAX];
    int head = 0;
    int tail = 0;
    int x, y, d;

    for (y = 0; y < MAP_MAX; y++) {
        for (x = 0; x < MAP_MAX; x++) {
            dist_out[y][x] = INF_VAL;
        }
    }

    if (!is_in_bounds(s, origin.x, origin.y)) {
        return;
    }

    dist_out[origin.y][origin.x] = 0;
    queue[tail++] = origin;

    while (head < tail && tail <= MAP_MAX * MAP_MAX) {
        Position cur = queue[head++];
        int cur_dist = dist_out[cur.y][cur.x];

        for (d = 0; d < 4; d++) {
            int nx = cur.x + DX[d];
            int ny = cur.y + DY[d];

            if (!is_passable(s, nx, ny, allow_exit)) {
                continue;
            }
            if (block_players && is_occupied(s, nx, ny, s->self)) {
                continue;
            }
            if (dist_out[ny][nx] > cur_dist + 1) {
                dist_out[ny][nx] = cur_dist + 1;
                if (tail < MAP_MAX * MAP_MAX) {
                    queue[tail].x = nx;
                    queue[tail].y = ny;
                    tail++;
                }
            }
        }
    }
}

/* 특정 위치에서 적들을 피해 이동 가능한 안전 공간 넓이(Flood-Fill 자유도) 계산 */
static int evaluate_escape_freedom(
    const Snapshot *s,
    Position start,
    int allow_exit,
    const int danger_map[MAP_MAX][MAP_MAX],
    int max_depth
) {
    Position queue[MAP_MAX * MAP_MAX];
    int visited[MAP_MAX][MAP_MAX];
    int depth[MAP_MAX][MAP_MAX];
    int head = 0, tail = 0;
    int safe_tiles = 0;
    int x, y, d;

    for (y = 0; y < MAP_MAX; y++) {
        for (x = 0; x < MAP_MAX; x++) {
            visited[y][x] = 0;
            depth[y][x] = 0;
        }
    }

    if (!is_passable(s, start.x, start.y, allow_exit)) {
        return 0;
    }

    visited[start.y][start.x] = 1;
    queue[tail++] = start;

    while (head < tail && tail <= MAP_MAX * MAP_MAX) {
        Position cur = queue[head++];
        int cur_d = depth[cur.y][cur.x];

        if (danger_map[cur.y][cur.x] < 200) {
            safe_tiles++;
        }
        if (cur_d >= max_depth) {
            continue;
        }

        for (d = 0; d < 4; d++) {
            int nx = cur.x + DX[d];
            int ny = cur.y + DY[d];
            if (!is_passable(s, nx, ny, allow_exit) || visited[ny][nx]) {
                continue;
            }
            if (is_occupied(s, nx, ny, s->self)) {
                continue;
            }
            visited[ny][nx] = 1;
            depth[ny][nx] = cur_d + 1;
            if (tail < MAP_MAX * MAP_MAX) {
                queue[tail].x = nx;
                queue[tail].y = ny;
                tail++;
            }
        }
    }
    return safe_tiles;
}

/* =========================================================================
 * 4. 상대 정보 분석, 지능형 이동 예측 및 위협 지형도 구축
 * ========================================================================= */
static void analyze_enemies(
    const Snapshot *s,
    const TacticalMemory *mem,
    int has_prev,
    const int dist_key[MAP_MAX][MAP_MAX],
    const int dist_exit[MAP_MAX][MAP_MAX],
    EnemyIntel intel[PLAYER_COUNT]
) {
    int i, d;
    for (i = 0; i < PLAYER_COUNT; i++) {
        Position cur = s->players[i].pos;
        memset(&intel[i], 0, sizeof(EnemyIntel));
        intel[i].id = i;
        intel[i].cur_pos = cur;
        intel[i].prev_pos = has_prev ? mem->prev_positions[i] : cur;
        intel[i].pred_pos = cur;
        intel[i].hp = s->players[i].hp;
        intel[i].has_key = (s->key_owner == i) ? 1 : 0;
        intel[i].active = (i != s->self && s->players[i].hp > 0 && s->players[i].rank == 0) ? 1 : 0;
        intel[i].can_act_next = (s->players[i].rest == 0) ? 1 : 0;

        if (!intel[i].active || !is_in_bounds(s, cur.x, cur.y)) {
            intel[i].dist_to_key = INF_VAL;
            intel[i].dist_to_exit = INF_VAL;
            continue;
        }

        intel[i].dist_to_key = dist_key[cur.y][cur.x];
        intel[i].dist_to_exit = dist_exit[cur.y][cur.x];

        /* 경직(rest > 0) 상태인 적은 다음 턴 움직이지 못함 */
        if (!intel[i].can_act_next) {
            continue;
        }

        /* 1순위 예측: 이전 턴 이동 방향 관성 + 목표(출구/열쇠) 지향성 결합 */
        {
            int move_dx = has_prev ? (cur.x - intel[i].prev_pos.x) : 0;
            int move_dy = has_prev ? (cur.y - intel[i].prev_pos.y) : 0;
            int best_score = -INF_VAL;
            Position best_pred = cur;
            int allow_exit = intel[i].has_key ? 1 : 0;

            for (d = 0; d < 4; d++) {
                int nx = cur.x + DX[d];
                int ny = cur.y + DY[d];
                int score = 0;

                if (!is_passable(s, nx, ny, allow_exit) || is_occupied(s, nx, ny, i)) {
                    continue;
                }

                /* 이전 턴과 같은 방향으로 계속 진행할 확률 보너스 */
                if (DX[d] == move_dx && DY[d] == move_dy) {
                    score += 35;
                }

                /* 열쇠를 가진 적은 출구로 최단 거리를 좁히는 칸을 선택할 확률이 매우 높음 */
                if (intel[i].has_key) {
                    if (dist_exit[ny][nx] < dist_exit[cur.y][cur.x]) {
                        score += 60;
                    }
                } else if (s->key_owner == -1) {
                    /* 열쇠가 바닥에 있으면 열쇠 쪽으로 접근할 확률이 높음 */
                    if (dist_key[ny][nx] < dist_key[cur.y][cur.x]) {
                        score += 50;
                    }
                } else if (s->key_owner == s->self) {
                    /* P4가 열쇠를 가졌으면 적은 P4를 추격할 확률이 높음 */
                    Position me = s->players[s->self].pos;
                    if (abs_int(nx - me.x) + abs_int(ny - me.y) < manhattan_dist(cur, me)) {
                        score += 45;
                    }
                }

                if (score > best_score) {
                    best_score = score;
                    best_pred.x = nx;
                    best_pred.y = ny;
                }
            }

            if (best_score > 0) {
                intel[i].pred_pos = best_pred;
            }
        }
    }
}

/* 적들의 공격 가능 범위 및 포위 압박을 반영한 정밀 위협도 맵 생성 */
static void build_precision_danger_map(
    const Snapshot *s,
    const EnemyIntel intel[PLAYER_COUNT],
    int danger[MAP_MAX][MAP_MAX]
) {
    int i, d, x, y;
    int self = s->self;
    int my_hp = s->players[self].hp;
    int i_have_key = (s->key_owner == self);

    /* 상황별 기본 위협 가중치 */
    int immediate_cost = (my_hp <= 1) ? 1500 : (i_have_key ? 450 : 110);
    int predicted_cost = (my_hp <= 1) ? 550 : (i_have_key ? 180 : 40);

    for (y = 0; y < MAP_MAX; y++) {
        for (x = 0; x < MAP_MAX; x++) {
            danger[y][x] = 0;
        }
    }

    for (i = 0; i < PLAYER_COUNT; i++) {
        if (!intel[i].active) {
            continue;
        }
        /* 열쇠를 가진 적이나 rest 상태인 적은 즉시 공격할 수 없음 */
        if (intel[i].has_key || !intel[i].can_act_next) {
            continue;
        }

        /* 1. 적 현재 위치 인접 4칸 (즉시 피격 위험) */
        for (d = 0; d < 4; d++) {
            int ax = intel[i].cur_pos.x + DX[d];
            int ay = intel[i].cur_pos.y + DY[d];
            if (is_in_bounds(s, ax, ay)) {
                danger[ay][ax] += immediate_cost;
            }
        }

        /* 2. 적 예측 위치 인접 4칸 (다음 턴 추격 피격 위험) */
        if (intel[i].pred_pos.x != intel[i].cur_pos.x || intel[i].pred_pos.y != intel[i].cur_pos.y) {
            for (d = 0; d < 4; d++) {
                int pax = intel[i].pred_pos.x + DX[d];
                int pay = intel[i].pred_pos.y + DY[d];
                if (is_in_bounds(s, pax, pay)) {
                    danger[pay][pax] += predicted_cost;
                }
            }
        }
    }
}

/* =========================================================================
 * 5. 정밀 경로 탐색 (Dijkstra + 지형 병목 회피 + 다중 턴 진동 방지)
 * ========================================================================= */
static int get_history_penalty(const TacticalMemory *mem, int has_prev, int nx, int ny) {
    int i;
    int penalty = 0;
    if (!has_prev || mem->history_len <= 0) {
        return 0;
    }

    /* 바로 직전 턴 칸으로 돌아가는 A-B-A 패턴 강력 억제 */
    if (mem->move_history[0].x == nx && mem->move_history[0].y == ny) {
        penalty += 95;
    }

    /* 최근 8턴 내 반복 방문 칸에 대한 점진적 페널티 (사각형 맴돌기 방지) */
    for (i = 1; i < mem->history_len && i < HISTORY_MAX; i++) {
        if (mem->move_history[i].x == nx && mem->move_history[i].y == ny) {
            penalty += (35 - i * 3);
        }
    }
    return penalty;
}

static int find_optimal_path_dir(
    const Snapshot *s,
    Position target,
    int allow_exit,
    const int danger[MAP_MAX][MAP_MAX],
    const TacticalMemory *mem,
    int has_prev,
    int avoid_dead_ends
) {
    int cost[MAP_MAX][MAP_MAX];
    int first_dir[MAP_MAX][MAP_MAX];
    int visited[MAP_MAX][MAP_MAX];
    int x, y, d;
    int limit = get_map_size(s);
    Position start = s->players[s->self].pos;

    for (y = 0; y < MAP_MAX; y++) {
        for (x = 0; x < MAP_MAX; x++) {
            cost[y][x] = INF_VAL;
            first_dir[y][x] = -1;
            visited[y][x] = 0;
        }
    }

    if (!is_in_bounds(s, start.x, start.y) || !is_in_bounds(s, target.x, target.y)) {
        return -1;
    }
    if (start.x == target.x && start.y == target.y) {
        return -1;
    }

    cost[start.y][start.x] = 0;

    while (1) {
        int best_c = INF_VAL;
        int cx = -1, cy = -1;

        for (y = 0; y < limit; y++) {
            for (x = 0; x < limit; x++) {
                if (!visited[y][x] && cost[y][x] < best_c) {
                    best_c = cost[y][x];
                    cx = x;
                    cy = y;
                }
            }
        }

        if (cx == -1 || (cx == target.x && cy == target.y)) {
            break;
        }

        visited[cy][cx] = 1;

        for (d = 0; d < 4; d++) {
            int nx = cx + DX[d];
            int ny = cy + DY[d];
            int step_cost = 20; /* 기본 1칸 이동 비용 */
            int total_cost;

            if (!is_passable(s, nx, ny, allow_exit)) {
                continue;
            }
            /* 첫 발걸음에서 다른 살아 있는 플레이어가 점유한 칸은 진입 불가 */
            if (cx == start.x && cy == start.y && is_occupied(s, nx, ny, s->self)) {
                continue;
            }

            step_cost += danger[ny][nx];

            /* 열쇠 보유 도주 중에는 좁은 골목/막다른 길 페널티 부여 */
            if (avoid_dead_ends && !(nx == target.x && ny == target.y)) {
                int exits = count_open_neighbors(s, nx, ny, allow_exit);
                if (exits <= 1) {
                    step_cost += 120;
                } else if (exits == 2) {
                    step_cost += 15;
                }
            }

            if (cx == start.x && cy == start.y) {
                step_cost += get_history_penalty(mem, has_prev, nx, ny);
            }

            total_cost = best_c + step_cost;
            if (total_cost < cost[ny][nx]) {
                cost[ny][nx] = total_cost;
                first_dir[ny][nx] = (cx == start.x && cy == start.y) ? d : first_dir[cy][cx];
            }
        }
    }

    if (first_dir[target.y][target.x] != -1) {
        return first_dir[target.y][target.x];
    }

    /* 목표 지점 자체가 점유되어 있다면 도달 가능한 칸 중 목표와 가장 가깝고 안전한 칸 선택 */
    {
        int best_md = INF_VAL;
        int best_c = INF_VAL;
        int fallback_dir = -1;

        for (y = 0; y < limit; y++) {
            for (x = 0; x < limit; x++) {
                if (first_dir[y][x] != -1) {
                    int md = abs_int(x - target.x) + abs_int(y - target.y);
                    if (md < best_md || (md == best_md && cost[y][x] < best_c)) {
                        best_md = md;
                        best_c = cost[y][x];
                        fallback_dir = first_dir[y][x];
                    }
                }
            }
        }
        return fallback_dir;
    }
}

/* =========================================================================
 * 6. 고도화된 요격(Interception) 및 매복 지점 계산기
 * ========================================================================= */
static Position compute_tactical_intercept(
    const Snapshot *s,
    const EnemyIntel *owner_intel,
    const int dist_exit[MAP_MAX][MAP_MAX],
    const int my_dist[MAP_MAX][MAP_MAX]
) {
    Position path[MAP_MAX * MAP_MAX];
    int path_len = 0;
    Position cur = owner_intel->cur_pos;
    int step, d;

    if (!is_in_bounds(s, cur.x, cur.y) || dist_exit[cur.y][cur.x] >= INF_VAL) {
        return owner_intel->pred_pos;
    }

    /* 1. 열쇠 소유자가 출구까지 이동할 실제 최단 경로 추출 */
    while (path_len < MAP_MAX * MAP_MAX) {
        Position next_node = cur;
        int best_d = dist_exit[cur.y][cur.x];

        if (cur.x == s->exit.x && cur.y == s->exit.y) {
            break;
        }

        for (d = 0; d < 4; d++) {
            int nx = cur.x + DX[d];
            int ny = cur.y + DY[d];
            if (is_in_bounds(s, nx, ny) && dist_exit[ny][nx] < best_d) {
                best_d = dist_exit[ny][nx];
                next_node.x = nx;
                next_node.y = ny;
            }
        }

        if (next_node.x == cur.x && next_node.y == cur.y) {
            break;
        }
        cur = next_node;
        path[path_len++] = cur;
    }

    /* 2. 경로 상 각 노드에 대해 P4가 적보다 먼저/동시에 '공격 가능 인접 칸'에 도착해 매복 가능한 최적 지점 탐색 */
    for (step = 0; step < path_len; step++) {
        Position node = path[step];
        int enemy_turn = step + 1;
        int best_ambush_dist = INF_VAL;
        Position best_ambush = { -1, -1 };

        for (d = 0; d < 4; d++) {
            int ax = node.x + DX[d];
            int ay = node.y + DY[d];
            if (is_passable(s, ax, ay, 0)) {
                int arr = my_dist[ay][ax];
                if (arr <= enemy_turn && arr < best_ambush_dist) {
                    best_ambush_dist = arr;
                    best_ambush.x = ax;
                    best_ambush.y = ay;
                }
            }
        }

        if (best_ambush.x != -1) {
            return best_ambush;
        }
    }

    /* 3. 선점 매복이 불가능한 거리라면 출구 바로 앞 길목(최후 방어선)으로 급행 */
    if (path_len >= 2) {
        return path[path_len - 2];
    }
    return owner_intel->pred_pos;
}

/* =========================================================================
 * 7. 메인 의사결정 엔진 (strat_newp4)
 * ========================================================================= */
Command strat_newp4(const char *state_path) {
    Snapshot s;
    TacticalMemory mem;
    char mem_path[512];
    FILE *fp = NULL;
    int has_prev = 0;
    int self;
    Position me;
    int dist_key[MAP_MAX][MAP_MAX];
    int dist_exit[MAP_MAX][MAP_MAX];
    int my_dist_map[MAP_MAX][MAP_MAX];
    EnemyIntel intel[PLAYER_COUNT];
    int danger[MAP_MAX][MAP_MAX];
    Command chosen_cmd = COMMAND_UP;
    int d, i;

    memset(&s, 0, sizeof(Snapshot));
    if (state_path == NULL) {
        return COMMAND_UP;
    }

    fp = fopen(state_path, "r");
    if (fp == NULL) {
        return COMMAND_UP;
    }
    if (!snapshot_read(fp, &s)) {
        fclose(fp);
        return COMMAND_UP;
    }
    fclose(fp);

    self = s.self;
    if (self < 0 || self >= PLAYER_COUNT) {
        return COMMAND_UP;
    }
    me = s.players[self].pos;

    /* 이전 턴 메모리 복원 및 연속성 검증 */
    make_memory_filepath(state_path, mem_path, sizeof(mem_path));
    if (load_tactical_memory(mem_path, &mem)) {
        if (s.turn == mem.turn + 1) {
            has_prev = 1;
        }
    }

    if (!has_prev) {
        memset(&mem, 0, sizeof(TacticalMemory));
        mem.magic = TACTICAL_MAGIC;
        for (i = 0; i < PLAYER_COUNT; i++) {
            mem.prev_positions[i] = s.players[i].pos;
        }
        mem.move_history[0] = me;
        mem.history_len = 1;
    }

    /* 전역 거리 맵 및 전술 데이터 구축 */
    compute_bfs_distances(&s, s.key, 0, 0, dist_key);
    compute_bfs_distances(&s, s.exit, 1, 0, dist_exit);
    compute_bfs_distances(&s, me, (s.key_owner == self), 1, my_dist_map);
    analyze_enemies(&s, &mem, has_prev, dist_key, dist_exit, intel);
    build_precision_danger_map(&s, intel, danger);

    /* =========================================================================
     * [전략 A] P4가 열쇠를 소유한 상태 -> 공격 절대 금지, 다중 평가 안전 탈출
     * ========================================================================= */
    if (s.key_owner == self) {
        int best_dir = -1;
        int best_score = -INF_VAL;
        int blocked_exit_dist[MAP_MAX][MAP_MAX];

        /* 1. 출구가 바로 옆이면 망설임 없이 즉시 진입하여 승리 확정 */
        for (d = 0; d < 4; d++) {
            int nx = me.x + DX[d];
            int ny = me.y + DY[d];
            if (nx == s.exit.x && ny == s.exit.y) {
                chosen_cmd = (Command)(COMMAND_UP + d);
                goto SAVE_STATE;
            }
        }

        /* 2. 살아 있는 플레이어를 장애물로 반영한 실시간 출구 거리 맵 계산 */
        compute_bfs_distances(&s, s.exit, 1, 1, blocked_exit_dist);

        /* 3. 4방향 한 칸 이동에 대한 다중 전술 시뮬레이션 평가 */
        for (d = 0; d < 4; d++) {
            int nx = me.x + DX[d];
            int ny = me.y + DY[d];
            Position cand;
            int e_dist;
            int freedom;
            int score = 0;

            if (!is_passable(&s, nx, ny, 1) || is_occupied(&s, nx, ny, self)) {
                continue;
            }

            cand.x = nx;
            cand.y = ny;
            e_dist = (blocked_exit_dist[ny][nx] < INF_VAL) ? blocked_exit_dist[ny][nx] : dist_exit[ny][nx];
            if (e_dist >= INF_VAL) {
                continue;
            }

            /* 출구에 가까워지는 가치 (1칸당 120점) */
            score -= e_dist * 120;

            /* 피격 위험도 감점 */
            score -= danger[ny][nx];

            /* 이동 후 3칸 반경 내 안전 도주 공간(자유도) 가점 (막다른 길 포위 방지) */
            freedom = evaluate_escape_freedom(&s, cand, 1, danger, 3);
            score += freedom * 18;

            /* 직전 위치 왕복 감점 */
            score -= get_history_penalty(&mem, has_prev, nx, ny);

            if (score > best_score) {
                best_score = score;
                best_dir = d;
            }
        }

        if (best_dir >= 0) {
            chosen_cmd = (Command)(COMMAND_UP + best_dir);
            goto SAVE_STATE;
        }

        /* 4. 모든 방향이 막혔다면 Dijkstra 우회 탐색 */
        {
            int fallback_d = find_optimal_path_dir(&s, s.exit, 1, danger, &mem, has_prev, 1);
            if (fallback_d >= 0) {
                chosen_cmd = (Command)(COMMAND_UP + fallback_d);
                goto SAVE_STATE;
            }
        }
    }

    /* =========================================================================
     * [전략 B] 열쇠가 바닥에 있는 경우 -> 즉시 집기 > 경쟁자 킬각 > 안전 돌진
     * ========================================================================= */
    if (s.key_owner == -1) {
        int my_key_dist = manhattan_dist(me, s.key);

        /* 1. 열쇠가 상하좌우 1칸 인접하면 무조건 즉시 집기 */
        if (my_key_dist == 1) {
            for (d = 0; d < 4; d++) {
                int nx = me.x + DX[d];
                int ny = me.y + DY[d];
                if (nx == s.key.x && ny == s.key.y) {
                    chosen_cmd = (Command)(COMMAND_PICK_UP + d);
                    goto SAVE_STATE;
                }
            }
        }

        /* 2. 열쇠와 같은 좌표에 겹쳐 있다면 가장 안전한 인접 칸으로 비켜서 다음 턴 집기 */
        if (my_key_dist == 0) {
            int best_d = -1;
            int min_d = INF_VAL;
            for (d = 0; d < 4; d++) {
                int nx = me.x + DX[d];
                int ny = me.y + DY[d];
                if (is_passable(&s, nx, ny, 0) && !is_occupied(&s, nx, ny, self)) {
                    if (danger[ny][nx] < min_d) {
                        min_d = danger[ny][nx];
                        best_d = d;
                    }
                }
            }
            if (best_d >= 0) {
                chosen_cmd = (Command)(COMMAND_UP + best_d);
                goto SAVE_STATE;
            }
        }

        /* 3. 전투 수 싸움: 인접 칸에 HP 1인 적(확정 킬)이 있거나, 열쇠 3칸 내에서 경쟁자가 붙어 있으면 타격 */
        for (d = 0; d < 4; d++) {
            int ax = me.x + DX[d];
            int ay = me.y + DY[d];
            for (i = 0; i < PLAYER_COUNT; i++) {
                if (intel[i].active && intel[i].cur_pos.x == ax && intel[i].cur_pos.y == ay) {
                    int enemy_key_d = manhattan_dist(intel[i].cur_pos, s.key);
                    /* 적이 HP 1이라 한 방에 죽거나, 내가 HP 2이고 적이 열쇠 경쟁자일 때 선공 */
                    if (intel[i].hp == 1 || (my_key_dist <= 3 && enemy_key_d <= my_key_dist && s.players[self].hp >= 2)) {
                        chosen_cmd = (Command)(COMMAND_ATTACK_UP + d);
                        goto SAVE_STATE;
                    }
                }
            }
        }

        /* 4. 열쇠까지의 정밀 안전 최단 경로 탐색 */
        {
            int move_dir = find_optimal_path_dir(&s, s.key, 0, danger, &mem, has_prev, 0);
            if (move_dir >= 0) {
                chosen_cmd = (Command)(COMMAND_UP + move_dir);
                goto SAVE_STATE;
            }
        }
    }

    /* =========================================================================
     * [전략 C] 다른 플레이어가 열쇠 소유 -> 확정 타격 > 예측 타격 > 출구 길목 요격
     * ========================================================================= */
    if (s.key_owner >= 0 && s.key_owner < PLAYER_COUNT && s.key_owner != self) {
        int owner = s.key_owner;
        if (intel[owner].active) {
            Position owner_cur = intel[owner].cur_pos;
            Position owner_pred = intel[owner].pred_pos;

            /* 1. 열쇠 소유자가 현재 사거리(상하좌우 1칸) 내에 있으면 100% 확정 타격 */
            for (d = 0; d < 4; d++) {
                if (me.x + DX[d] == owner_cur.x && me.y + DY[d] == owner_cur.y) {
                    chosen_cmd = (Command)(COMMAND_ATTACK_UP + d);
                    goto SAVE_STATE;
                }
            }

            /* 2. 열쇠 소유자가 다음 턴 진입할 예측 칸이 사거리 내에 있으면 선제 예측 타격 */
            if (intel[owner].can_act_next) {
                for (d = 0; d < 4; d++) {
                    if (me.x + DX[d] == owner_pred.x && me.y + DY[d] == owner_pred.y) {
                        chosen_cmd = (Command)(COMMAND_ATTACK_UP + d);
                        goto SAVE_STATE;
                    }
                }
            }

            /* 3. 적의 출구 경로를 역산하여 최적 매복 지점(Ambush Spot) 산출 및 추격 */
            {
                Position intercept_pos = compute_tactical_intercept(&s, &intel[owner], dist_exit, my_dist_map);
                if (me.x == intercept_pos.x && me.y == intercept_pos.y) {
                    /* 매복 지점에 이미 도착했으면 적의 예상 진입 방향에 가장 가까운 칸으로 미세 조정하며 압박 */
                    int best_press_dir = -1;
                    int best_press_dist = INF_VAL;
                    for (d = 0; d < 4; d++) {
                        int nx = me.x + DX[d];
                        int ny = me.y + DY[d];
                        if (is_passable(&s, nx, ny, 0) && !is_occupied(&s, nx, ny, self)) {
                            Position next_p;
                            int md;
                            next_p.x = nx;
                            next_p.y = ny;
                            md = manhattan_dist(next_p, owner_pred);
                            if (md < best_press_dist && danger[ny][nx] < 400) {
                                best_press_dist = md;
                                best_press_dir = d;
                            }
                        }
                    }
                    if (best_press_dir >= 0) {
                        chosen_cmd = (Command)(COMMAND_UP + best_press_dir);
                        goto SAVE_STATE;
                    }
                } else {
                    int move_dir = find_optimal_path_dir(&s, intercept_pos, 0, danger, &mem, has_prev, 0);
                    if (move_dir >= 0) {
                        chosen_cmd = (Command)(COMMAND_UP + move_dir);
                        goto SAVE_STATE;
                    }
                }
            }
        }
    }

    /* =========================================================================
     * [기본 Fallback] 유리한 전투 교환 또는 안전 영역으로 이동
     * ========================================================================= */
    if (s.key_owner != self) {
        for (d = 0; d < 4; d++) {
            int ax = me.x + DX[d];
            int ay = me.y + DY[d];
            for (i = 0; i < PLAYER_COUNT; i++) {
                if (intel[i].active && intel[i].cur_pos.x == ax && intel[i].cur_pos.y == ay) {
                    if (intel[i].hp == 1 || s.players[self].hp >= 2) {
                        chosen_cmd = (Command)(COMMAND_ATTACK_UP + d);
                        goto SAVE_STATE;
                    }
                }
            }
        }
    }

    {
        int best_d = -1;
        int best_score = -INF_VAL;
        for (d = 0; d < 4; d++) {
            int nx = me.x + DX[d];
            int ny = me.y + DY[d];
            if (is_passable(&s, nx, ny, (s.key_owner == self)) && !is_occupied(&s, nx, ny, self)) {
                Position cand;
                int score;
                cand.x = nx;
                cand.y = ny;
                score = evaluate_escape_freedom(&s, cand, (s.key_owner == self), danger, 3) * 20
                        - danger[ny][nx]
                        - get_history_penalty(&mem, has_prev, nx, ny);
                if (score > best_score) {
                    best_score = score;
                    best_d = d;
                }
            }
        }
        if (best_d >= 0) {
            chosen_cmd = (Command)(COMMAND_UP + best_d);
        }
    }

SAVE_STATE:
    /* 절대 안전장치: 열쇠 보유 시 공격 및 버리기 명령 원천 차단 */
    if (s.key_owner == self) {
        if (chosen_cmd >= COMMAND_ATTACK_UP && chosen_cmd <= COMMAND_DROP_RIGHT) {
            chosen_cmd = COMMAND_UP;
        }
    }

    /* 다음 턴을 위한 정밀 메모리 갱신 */
    {
        int limit_h;
        mem.magic = TACTICAL_MAGIC;
        mem.turn = s.turn;
        if (has_prev) {
            limit_h = (mem.history_len < HISTORY_MAX) ? mem.history_len : (HISTORY_MAX - 1);
            for (i = limit_h; i > 0; i--) {
                mem.move_history[i] = mem.move_history[i - 1];
            }
            mem.move_history[0] = me;
            if (mem.history_len < HISTORY_MAX) {
                mem.history_len++;
            }
        } else {
            mem.move_history[0] = me;
            mem.history_len = 1;
        }

        for (i = 0; i < PLAYER_COUNT; i++) {
            mem.prev_positions[i] = s.players[i].pos;
        }
        mem.last_command = (int)chosen_cmd;
        save_tactical_memory(mem_path, &mem);
    }

    return chosen_cmd;
}