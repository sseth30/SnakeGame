// ============================================
// The Items class file
//
// Copyright 2025 Georgia Tech. All rights reserved.
// The materials provided by the instructor in this course are for
// the use of the students currently enrolled in the course.
// Copyrighted course materials may not be further disseminated.
// This file must NOT be made publicly available anywhere.
//==================================================================



#include "items.h"
#include "snake.h"
#include "globals.h"
#include "graphics.h"
#include "doubly_linked_list.h"
#include <cstdlib> // rand, srand
#include <cstdio>

// The global Items pointer
Items* items = NULL;

// We want a constant number of FRUITS, plus some poison, boost, etc.
#define NUM_FRUITS  3
#define NUM_POISON  3
#define NUM_BOOST   2
#define NUM_DEATH   1
#define NUM_REVERSE 1
#define NUM_CLOUD   1

// Helper: pick a random X in [0 .. 15] or up to (SIZE_X / CELL_SIZE - 1)
static int pick_random_x()
{
    // We assume 16 columns (128px / 8px = 16). If that changes, this logic is still good
    return rand() % (SIZE_X / CELL_SIZE);
}

// Helper: pick a random Y in [1 .. 15], ignoring row 0
static int pick_random_y()
{
    // We skip 0 for scoreboard reasons
    int totalRows = SIZE_Y / CELL_SIZE;  // typically 16
    // so we do [1 .. totalRows-1]
    int r = 1 + (rand() % (totalRows - 1));
    return r;
}

/**
 * Some logic to see if the Snake currently occupies (x,y).
 * If it does, we can't place an item there.
 */
static bool snakeOccupiesCell(int x, int y)
{
    // get the snake pointer
    Snake* s = get_snake();
    if (!s || !s->snake_list) {
        // If there's no snake or empty list, it can't occupy anything
        return false;
    }

    // we'll walk the snake list to see if any piece occupies (x,y)
    LLNode* nodePtr = getHead(s->snake_list);
    while (nodePtr) {
        SnakeItem* sitem = (SnakeItem*) getData(nodePtr);
        if (sitem->position.x == x && sitem->position.y == y) {
            return true; // yep, snake body is here
        }
        nodePtr = getNext(nodePtr);
    }
    return false; // not found
}

/**
 * Similarly, we see if an existing item in the Items list occupies (x,y).
 */
static bool itemOccupiesCell(DLinkedList* itemList, int x, int y)
{
    // we iterate over all items
    LLNode* runner = getHead(itemList);
    while (runner) {
        Item* possible = (Item*) getData(runner);
        // check coords
        if (possible->position.x == x && possible->position.y == y) {
            return true;
        }
        runner = getNext(runner);
    }
    return false;
}

/**
 * We'll define a helper that checks if (x,y) is free for an item:
 *  - Not in row=0 (scoreboard row)
 *  - Not on the snake
 *  - Not on top of an existing item
 */
static bool cellIsFree(int x, int y)
{
    // skip row 0
    if (y == 0) {
        return false;
    }

    // check snake
    if (snakeOccupiesCell(x, y)) {
        return false;
    }

    // check existing items
    if (itemOccupiesCell(items->items_list, x, y)) {
        return false;
    }

    // if we got here, it's free
    return true;
}

/**
 * We'll define a function that finds an open cell for an item to spawn in.
 * If we fail, we just keep rolling until we find a valid location.
 */
static void find_open_spot(int &dest_x, int &dest_y)
{
    while (true) {
        int rx = pick_random_x();
        int ry = pick_random_y();

        // if that spot is free, we're good
        if (cellIsFree(rx, ry)) {
            dest_x = rx;
            dest_y = ry;
            return;
        }
        // if not free, keep rolling
    }
}

/**
 * We'll define a function that places a certain count of items of a given type:
 *  - type: FRUIT, POISON, or BOOST
 *  - drawFunc: the function pointer (e.g. draw_fruit, draw_poison, draw_boost)
 */
static void place_some_items(int howMany, int whichType, void (*drawFunc)(int, int))
{
    for (int i = 0; i < howMany; i++) {
        // make a new item
        Item* newItem = new Item;
        newItem->type = whichType;
        newItem->draw = drawFunc;

        // find an open (x,y) for it
        find_open_spot(newItem->position.x, newItem->position.y);

        // add it to the items DLL
        insertTail(items->items_list, newItem);
    }
    // done placing "howMany" items
}

// ------------------------------------------------------------

/**
 * items_init:
 *  1. If "items" isn't allocated, make it
 *  2. Place FRUIT, POISON, BOOST
 */
void items_init(void)
{
    if (!items) {
        items = new Items;
        items->items_list = create_dlinkedlist();
        items->data = NULL;
    }

    // We'll place fruit, poison, boost, death, reverse
    place_some_items(NUM_FRUITS, FRUIT, draw_fruit);
    place_some_items(NUM_POISON, POISON, draw_poison);
    place_some_items(NUM_BOOST,  BOOST,  draw_boost);
    place_some_items(NUM_DEATH, DEATH, draw_death_sprite);
    place_some_items(NUM_REVERSE, REVERSE, draw_reverse_sprite);
    place_some_items(NUM_CLOUD, CLOUD, draw_cloud_sprite);


    int total = NUM_FRUITS + NUM_POISON + NUM_BOOST + NUM_DEATH + NUM_REVERSE + NUM_CLOUD;
    printf("[items_init] We placed %d items in total!\n", total);
}

/**
 * replace_item: If an item got eaten, we relocate it.
 * We keep same type/draw function, just randomize location again.
 */
void replace_item(LLNode* node)
{
    if (!node) return;

    // retrieve the item from the DLL node
    Item* theItem = (Item*) getData(node);

    // find a new free location
    find_open_spot(theItem->position.x, theItem->position.y);

    printf("[replace_item] item type %d -> new location (%d, %d)\n",
           theItem->type,
           theItem->position.x,
           theItem->position.y);
}

/**
 * check_item_collision:
 *   checks if the snake's head is on any item
 *   - fruit -> +score, grow
 *   - poison -> -score
 *   - boost -> sets snake->boosted_timer
 *   uses double effect if boosted_timer>0
 * returns 0 for "no game over," but you could return 1 for poison if you want
 */
bool check_item_collision()
{
    // get head location
    point hd = get_snake_head_location();

    // get the item list
    DLinkedList* myItems = get_items()->items_list;
    LLNode* walker = getHead(myItems);

    // get snake pointer
    Snake* s = get_snake();

    while (walker) {
        LLNode* nxt = getNext(walker);
        Item* it = (Item*) getData(walker);

        // if the snake's head is at same coords
        if (it->position.x == hd.x && it->position.y == hd.y) {
            printf("[check_item_collision] Snake head hit item type %d\n", it->type);

            // figure out points factor
            int factor = (s->boosted_timer > 0) ? 2 : 1;

            switch (it->type) {
                case FRUIT:
                    // +score, grow
                    s->score += (1 * factor);
                    grow_snake();
                    replace_item(walker);
                    break;
                case POISON:
                    // -score only
                    s->score -= (1 * factor);
                    // if (s->score < 0) return 1; // optional game over
                    replace_item(walker);
                    break;
                case BOOST:
                    // set boosted_timer
                    s->boosted_timer = 30;
                    replace_item(walker);
                    break;
                case DEATH:
                    printf("[check_item_collision] Death sprite encountered!\n");
                    return 1;
                case REVERSE:
                    extern bool controls_reversed;
                    extern int reverse_timer;
                    controls_reversed = true;
                    reverse_timer = 150; 
                    replace_item(walker);
                    break;
                case CLOUD:
                    extern bool cloud_mode;
                    extern int cloud_timer;
                    cloud_mode = true;
                    cloud_timer = 100; 
                    replace_item(walker);
                    break;
                default:
                    break;
            }
        }
        walker = nxt;
    }
    return 0; // no game over triggered here
}

/**
 * draw_items:
 *   just runs through the items list and calls item->draw
 */
void draw_items(void)
{
    DLinkedList* myList = get_items()->items_list;
    LLNode* pointer = getHead(myList);
    while (pointer) {
        Item* i = (Item*) getData(pointer);
        // call that draw function
        i->draw(i->position.x, i->position.y);
        pointer = getNext(pointer);
    }
}

/**
 * get_items:
 *   returns the global pointer
 */
Items* get_items(void)
{
    return items;
}