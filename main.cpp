//=================================================================
// The main program file.
//
// Copyright 2025 Georgia Tech.  All rights reserved.
// The materials provided by the instructor in this course are for
// the use of the students currently enrolled in the course.
// Copyrighted course materials may not be further disseminated.
// This file must not be made publicly available anywhere.
//==================================================================

// ADVANCED FEATURES LIST:
// +5: Death sprite
// +5: Cloud sprite
// +5: Reverse sprite
// +5: More than 5 unique sprites
// +5: Pause menu button
// +5: Restart game button
// +10: Portal to secondary map
// +10: Enemy snake
// TOTAL: +50 PTS


#include <cstdio>
#include <cstdlib>

#include "globals.h"
#include "hardware.h"
#include "mbed_retarget.h"
#include "snake.h"
#include "items.h"
#include "doubly_linked_list.h"

// Game timing
constexpr int TICK_RATE = 2;

// Colors
constexpr int WALL_COLOR = 0x555555;  // dark gray
constexpr int PORTAL_COLOR = 0x00FFFF;  // bright cyan
constexpr int ENEMY_HEAD = 0xFF5555;  // bright red
constexpr int ENEMY_BODY = 0xAA0000;  // dark red

// Map & Portal Setup
int   current_map = 0;
bool  wall_map[2][16][16];
const point PORTAL_A{15, 8}, PORTAL_B{0, 8};

void initWallMap() {
    for (int m = 0; m < 2; m++)
      for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
          wall_map[m][y][x] = false;

    for (int y = 0; y < 16; y++)
        wall_map[1][y][7] = true;

    // carve out portal + top/bottom gaps
    wall_map[1][PORTAL_B.y][PORTAL_B.x] = false;
    wall_map[1][1][7] = false;
    wall_map[1][15][7] = false;
}

bool isPortalCell(int x, int y) {
    return (x == PORTAL_A.x && y == PORTAL_A.y)
        || (x == PORTAL_B.x && y == PORTAL_B.y);
}

// Item Placement Cleanup
void scrubInvalidItems() {
    auto lst = get_items()->items_list;
    for (LLNode* n = getHead(lst); n; n = getNext(n)) {
        Item* it = (Item*)getData(n);
        while (
            wall_map[current_map][it->position.y][it->position.x] ||
            isPortalCell(it->position.x, it->position.y)     ||
            (current_map == 1 && it->position.x >= 8)
        ) {
            replace_item(n);
        }
    }
}

// Global Game State
static int oldScore = -1, oldBoost = -1;
bool controls_reversed = false;
static bool oldReverse = false;
int reverse_timer = 0;
bool cloud_mode = false;
int cloud_timer = 0;
bool is_paused = false;
static bool last_center_pressed = false;

// Enemy Snake State & Helpers
static DLinkedList* enemy_list = nullptr;
static int enemy_dir  = 1;   // 0=up,1=right,2=down,3=left
static constexpr int enemy_min_x = 8, enemy_max_x = 14;

bool enemyCellFree(int x, int y) {
    if (current_map != 1) return false;
    if (y < 1 || y >= 16) return false;
    if (x < enemy_min_x || x > enemy_max_x) return false;
    if (wall_map[1][y][x]) return false;
    if (isPortalCell(x, y)) return false;
    return true;
}

void spawnEnemy() {
    if (enemy_list) destroyList(enemy_list);
    enemy_list = create_dlinkedlist();
    for (int x = 10; x <= 13; x++) {
        auto seg = new SnakeItem;
        seg->position = { x, 10 };
        insertTail(enemy_list, seg);
    }
    enemy_dir = 1;
}

void drawEnemy() {
    bool head = true;
    for (LLNode* n = getHead(enemy_list); n; n = getNext(n)) {
        auto seg = (SnakeItem*)getData(n);
        int px = seg->position.x * CELL_SIZE;
        int py = seg->position.y * CELL_SIZE;
        uLCD.filled_rectangle(px, py, px + CELL_SIZE - 1, py + CELL_SIZE - 1,
                             head ? ENEMY_HEAD : ENEMY_BODY);
        head = false;
    }
}

void moveEnemy() {
    auto tail = getTail(enemy_list);
    point oldTailPos = ((SnakeItem*)tail->data)->position;

    auto headNode = getHead(enemy_list);
    auto hseg = (SnakeItem*)getData(headNode);
    point cur = hseg->position, cand = cur;

    // step forward
    switch (enemy_dir) {
      case 0: cand.y--; break;
      case 1: cand.x++; break;
      case 2: cand.y++; break;
      default: cand.x--; break;
    }
    // if blocked, pick orthogonal
    if (!enemyCellFree(cand.x, cand.y)) {
        if (enemy_dir == 1 || enemy_dir == 3) {
            if (enemyCellFree(cur.x, cur.y - 1)) {
                enemy_dir = 0; cand = { cur.x, cur.y - 1 };
            } else if (enemyCellFree(cur.x, cur.y + 1)) {
                enemy_dir = 2; cand = { cur.x, cur.y + 1 };
            } else {
                enemy_dir = (enemy_dir == 1 ? 3 : 1);
                cand = cur;
            }
        } else {
            if (enemyCellFree(cur.x + 1, cur.y)) {
                enemy_dir = 1; cand = { cur.x + 1, cur.y };
            } else if (enemyCellFree(cur.x - 1, cur.y)) {
                enemy_dir = 3; cand = { cur.x - 1, cur.y };
            } else {
                enemy_dir = (enemy_dir == 0 ? 2 : 0);
                cand = cur;
            }
        }
    }

    auto nh = new SnakeItem;
    nh->position = cand;
    insertHead(enemy_list, nh);
    deleteNode(enemy_list, tail);

    // erase old tail
    int px = oldTailPos.x * CELL_SIZE;
    int py = oldTailPos.y * CELL_SIZE;
    uLCD.filled_rectangle(px, py, px + CELL_SIZE - 1, py + CELL_SIZE - 1,
                         BACKGROUND_COLOR);
}

bool checkEnemyCollision(Snake* s) {
    point ph = get_snake_head_location();
    // enemy head on player -> lose
    auto eh = (SnakeItem*)getData(getHead(enemy_list));
    if (eh->position.x == ph.x && eh->position.y == ph.y) return true;
    // player head on enemy body -> win
    for (LLNode* c = getNext(getHead(enemy_list)); c; c = getNext(c)) {
        auto seg = (SnakeItem*)getData(c);
        if (seg->position.x == ph.x && seg->position.y == ph.y) {
            uLCD.cls();
            uLCD.locate(5,5);
            uLCD.printf("YOU WIN!");
            return true;
        }
    }
    return false;
}

// --- Drawing Helpers ---
void clearCell(int gx, int gy) {
    int px = gx * CELL_SIZE, py = gy * CELL_SIZE;
    uLCD.filled_rectangle(px, py, px + CELL_SIZE - 1, py + CELL_SIZE - 1,
                         BACKGROUND_COLOR);
}

void clearTopBar() {
    uLCD.filled_rectangle(0, 0, SIZE_X, CELL_SIZE, BACKGROUND_COLOR);
}

void drawWalls() {
    for (int y = 1; y < 16; y++)
      for (int x = 0; x < 16; x++)
        if (wall_map[current_map][y][x]) {
            int px = x * CELL_SIZE, py = y * CELL_SIZE;
            uLCD.filled_rectangle(px, py, px + CELL_SIZE - 1, py + CELL_SIZE - 1,
                                 WALL_COLOR);
        }
}

void drawPortal() {
    const point& P = (current_map == 0 ? PORTAL_A : PORTAL_B);
    int px = P.x * CELL_SIZE, py = P.y * CELL_SIZE;
    uLCD.filled_rectangle(px, py, px + CELL_SIZE - 1, py + CELL_SIZE - 1,
                         PORTAL_COLOR);
}

void drawItemsSafe() {
    auto lst = get_items()->items_list;
    for (LLNode* n = getHead(lst); n; n = getNext(n)) {
        auto it = (Item*)getData(n);
        it->draw(it->position.x, it->position.y);
    }
}

void printHeader(Snake* s) {
    clearTopBar();
    uLCD.locate(0,0);
    if (s->boosted_timer > 0) {
        uLCD.printf("Score:%2d Boost:%2d  ", s->score, s->boosted_timer);
    } else if (controls_reversed) {
        uLCD.printf("Score:%2d REVERSED!  ", s->score);
    } else {
        uLCD.printf("Score:%2d            ", s->score);
    }
}

// main game function
int main() {
    ASSERT_P(hardware_init() == ERROR_NONE, -1);
    Timer t; t.start();

    // Start Screen
    uLCD.printf("Press any button to start.\n");
    uLCD.locate(0,3);
    uLCD.printf("Good luck!\n");
    GameInputs inputs;
    while (true) {
        inputs = read_inputs();
        if (inputs.up||inputs.down||inputs.left||inputs.right
         ||inputs.center||inputs.b1||inputs.b2||inputs.b3)
        {
            srand(t.elapsed_time().count());
            break;
        }
    }

    uLCD.cls();
    initWallMap();

    // Outer Restart Loop
    while (true) {
        // reset
        oldScore = oldBoost = -1;
        controls_reversed = oldReverse = false;
        reverse_timer = cloud_timer = 0;
        cloud_mode = is_paused = false;
        last_center_pressed = false;

        // init game
        snake_init();
        items_init();
        scrubInvalidItems();
        spawnEnemy();

        // header
        printHeader(get_snake());

        uLCD.baudrate(115200);
        int tick = 0;
        t.reset();

        // Main Game Loop 
        while (true) {
            inputs = read_inputs();
            Snake* s = get_snake();

            // Pause toggle
            bool cen = inputs.center;
            if (cen && !last_center_pressed) {
                is_paused = !is_paused;
                if (is_paused) {
                    uLCD.cls();
                    uLCD.locate(1,5);
                    uLCD.printf("Game Paused");
                    uLCD.locate(1,7);
                    uLCD.printf("Score:%2d", s->score);
                    uLCD.locate(1,9);
                    uLCD.printf("Press center");
                } else {
                    uLCD.cls();
                    printHeader(s);
                }
            }
            last_center_pressed = cen;

            if (!is_paused) {
                // timers
                if (s->boosted_timer > 0) s->boosted_timer--;
                if (s->boosted_timer == 0 && oldBoost > 0) oldBoost = -1;
                if (reverse_timer > 0 && --reverse_timer == 0) {
                    controls_reversed = false;
                    oldBoost = -1;
                }
                if (cloud_timer > 0 && --cloud_timer == 0) {
                    cloud_mode = false;
                }

                // direction
                if      (inputs.up    && s->direction != DOWNWARD)
                    s->direction = controls_reversed ? DOWNWARD : UPWARD;
                else if (inputs.down  && s->direction != UPWARD)
                    s->direction = controls_reversed ? UPWARD : DOWNWARD;
                else if (inputs.left  && s->direction != RIGHT)
                    s->direction = controls_reversed ? RIGHT : LEFT;
                else if (inputs.right && s->direction != LEFT)
                    s->direction = controls_reversed ? LEFT : RIGHT;

                // move
                if (tick % TICK_RATE == 0) {
                    point oldT = s->previous_tail_position;
                    move_snake();

                    // portal teleport
                    point hd = get_snake_head_location();
                    auto headNode = getHead(s->snake_list);
                    auto headSeg = (SnakeItem*)getData(headNode);
                    bool tele = false;

                    if (current_map == 0 && hd.x == PORTAL_A.x && hd.y == PORTAL_A.y) {
                        current_map = 1; headSeg->position = PORTAL_B; tele = true;
                    }
                    else if (current_map == 1 && hd.x == PORTAL_B.x && hd.y == PORTAL_B.y) {
                        current_map = 0; headSeg->position = PORTAL_A; tele = true;
                    }

                    if (tele) {
                        uLCD.cls();
                        printHeader(s);
                        scrubInvalidItems();
                        drawWalls();    drawPortal();
                        drawItemsSafe(); draw_snake();
                        if (current_map == 1) { moveEnemy(); drawEnemy(); }
                    } else {
                        clearCell(oldT.x, oldT.y);
                    }

                    if (current_map == 1) moveEnemy();

                    // collisions
                    hd = get_snake_head_location();
                    if ((!cloud_mode && check_self_collision())  ||
                        check_wall_collision()                  ||
                        wall_map[current_map][hd.y][hd.x]       ||
                        check_item_collision()                  ||
                        (current_map == 1 && checkEnemyCollision(s)))
                    {
                        uLCD.cls();
                        uLCD.locate(5,5);
                        uLCD.printf("GAME OVER");
                        break;
                    }
                }

                // win?
                if (s->score >= 10) {
                    uLCD.cls();
                    clearTopBar();
                    uLCD.locate(5,5);
                    uLCD.printf("YOU WIN!");
                    break;
                }

                // normal draw
                scrubInvalidItems();    
                drawWalls();
                drawPortal();
                drawItemsSafe();
                draw_snake();
                if (current_map == 1) drawEnemy();

                // header update
                int nowS = s->score, nowB = s->boosted_timer;
                if (nowS != oldScore || nowB != oldBoost || controls_reversed != oldReverse) {
                    printHeader(s);
                    oldScore = nowS;
                    oldBoost = nowB;
                    oldReverse = controls_reversed;
                }

                tick++;
                t.reset();
            }
        }

        // Restart prompt
        uLCD.locate(1,11);
        uLCD.printf("Press any button");
        uLCD.locate(1,13);
        uLCD.printf("to restart");
        while (true) {
            inputs = read_inputs();
            if (inputs.up||inputs.down||inputs.left||inputs.right
             ||inputs.center||inputs.b1||inputs.b2||inputs.b3)
                break;
        }

        // Cleanup
        if (get_snake() && get_snake()->snake_list) destroyList(get_snake()->snake_list);
        if (get_items() && get_items()->items_list) destroyList(get_items()->items_list);
        if (enemy_list)                           destroyList(enemy_list);

        delete get_snake();  snake = nullptr;
        delete get_items();  items = nullptr;
        enemy_list = nullptr;

        uLCD.cls();
    }

    return 0;
}