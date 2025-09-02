// ============================================
// The Snake class file
//
// Copyright 2025 Georgia Tech. All rights reserved.
// The materials provided by the instructor in this course are for
// the use of the students currently enrolled in the course.
// Copyrighted course materials may not be further disseminated.
// This file must NOT be made publicly available anywhere.
//=================================================================


#define __FPU_PRESENT 0
#include "snake.h"
#include "doubly_linked_list.h"
#include "hardware.h"
#include "graphics.h"
#include <cstdio>
#include "globals.h"

// We'll store a single, global Snake* and a linked list pointer
Snake* snake = nullptr;
DLinkedList* snakeBodyList = nullptr;

/**
 * Return the snake's head location in grid coordinates.
 * If there's no snake or the list is empty, we just return (0,0).
 */
point get_snake_head_location(void)
{
    // Make sure we have a valid snakeBodyList
    if (!snakeBodyList) {
        return {0, 0};
    }

    // If there's no head, we also return (0,0)
    LLNode* headNode = getHead(snakeBodyList);
    if (!headNode) {
        return {0, 0};
    }

    // Otherwise, let's retrieve the SnakeItem from the head node
    SnakeItem* headData = (SnakeItem*) headNode->data;
    return headData->position;
}

/**
 * snake_init:
 *   We'll set the snake pointer if it's null, create a DLL,
 *   and place 3 segments (head + 2 body).
 *   The snake is at (5,5) horizontally with direction RIGHT by default.
 */
void snake_init(void)
{
    // If we haven't allocated 'snake', do it now
    if (!snake) {
        snake = new Snake;
    }

    // Basic default stats
    snake->length        = 3;
    snake->score         = 0;
    snake->boosted       = 0;      // simple flag if you want
    snake->boosted_timer = 0;      // countdown for double points
    snake->direction     = RIGHT;  // start going right

    // Create the doubly linked list for snake body
    snakeBodyList = create_dlinkedlist();
    snake->snake_list = snakeBodyList;

    // We'll place them horizontally at (5,5)
    // The head is at (5,5), next is (4,5), then (3,5)
    int startX = 5, startY = 5;

    for (int i = 0; i < snake->length; i++) {
        SnakeItem* newSegment = new SnakeItem;
        // Position each segment
        newSegment->position.x = startX - i;
        newSegment->position.y = startY;

        // By default, let's set draw_snake_body (we'll handle head later)
        newSegment->draw = draw_snake_body;

        // Insert at tail in the DLL
        insertTail(snakeBodyList, newSegment);
    }

    // Now let's tweak the head's draw function to be draw_snake_head
    LLNode* listHead = getHead(snakeBodyList);
    if (listHead && listHead->data) {
        SnakeItem* headSegment = (SnakeItem*) listHead->data;
        headSegment->draw = draw_snake_head;
    }

    // Also store the old tail's position for future grows
    LLNode* tailNode = getTail(snakeBodyList);
    if (tailNode && tailNode->data) {
        snake->previous_tail_position = ((SnakeItem*)tailNode->data)->position;
    }
    printf("[snake_init] Snake length: %d, starting direction: %d\n",
           snake->length, snake->direction);
}

/**
 * move_snake:
 *   Move the snake one step in snake->direction.
 *   We'll:
 *     1) find the head node and compute newHeadPos
 *     2) store old tail pos
 *     3) create new head node with draw_snake_head
 *     4) remove the old tail
 */
void move_snake(void)
{
    // If there's no list or no head, we bail
    if (!snakeBodyList) {
        return;
    }
    LLNode* headNode = getHead(snakeBodyList);
    if (!headNode) {
        return;
    }

    // The existing head item
    SnakeItem* oldHeadItem = (SnakeItem*) headNode->data;
    point oldHeadPos = oldHeadItem->position;

    // We'll compute the next position based on direction
    point newHeadPos = oldHeadPos;

    switch(snake->direction) {
        case UPWARD:
            newHeadPos.y -= 1;
            break;
        case RIGHT:
            newHeadPos.x += 1;
            break;
        case DOWNWARD:
            newHeadPos.y += 1;
            break;
        case LEFT:
            newHeadPos.x -= 1;
            break;
        default:
            printf("[move_snake] Invalid direction %d\n", snake->direction);
            break;
    }

    printf("[move_snake] from (%d, %d) to (%d, %d)\n",
           oldHeadPos.x, oldHeadPos.y, newHeadPos.x, newHeadPos.y);

    // Save old tail position in case we need it for grow_snake
    LLNode* tailNode = getTail(snakeBodyList);
    if (tailNode) {
        SnakeItem* tailItem = (SnakeItem*) tailNode->data;
        snake->previous_tail_position = tailItem->position;
    }

    // Build a new head item
    SnakeItem* newHead = new SnakeItem;
    newHead->position = newHeadPos;
    newHead->draw     = draw_snake_head;

    insertHead(snakeBodyList, newHead);

    LLNode* secondNode = getNext(getHead(snakeBodyList));
    if (secondNode && secondNode->data) {
        SnakeItem* oldHead = (SnakeItem*)secondNode->data;
        oldHead->draw = draw_snake_body;
    }

    deleteNode(snakeBodyList, tailNode);

}

/**
 * check_wall_collision:
 *   If the snake's head is outside [0..(max_x-1)], [0..(max_y-1)], or y <= 0
 *   (because we treat y=0 as scoreboard row?), we declare collision.
 */
bool check_wall_collision(void)
{
    point headPos = get_snake_head_location();

    int max_x = SIZE_X / CELL_SIZE; // 16 typical
    int max_y = SIZE_Y / CELL_SIZE; // 16 typical

    // We'll treat y=0 as a wall, so we do (headPos.y < 1)
    // or we can do (headPos.y <= 0) if we want the scoreboard row
    if (headPos.y <= 0 || headPos.y >= max_y ||
        headPos.x < 0   || headPos.x >= max_x)
    {
        return true;
    }
    return false;
}

/**
 * check_self_collision:
 *   If the snake head collides with any other segment, we die
 */
bool check_self_collision(void)
{
    point hd = get_snake_head_location();
    // skip the head node in the list
    LLNode* cur = getHead(snakeBodyList);
    if (cur) {
        cur = getNext(cur);
    }

    while (cur) {
        SnakeItem* seg = (SnakeItem*) cur->data;
        if (seg->position.x == hd.x && seg->position.y == hd.y) {
            // head is on a body piece
            return true;
        }
        cur = getNext(cur);
    }
    return false;
}

/**
 * grow_snake:
 *   We add 1 segment at the old tail's position,
 *   so the next move doesn't overwrite it. The new tail is a body piece.
 */
void grow_snake(void)
{
    // We'll place the new segment at snake->previous_tail_position
    SnakeItem* newSeg = new SnakeItem;
    newSeg->position = snake->previous_tail_position;
    newSeg->draw     = draw_snake_body;

    // Insert at tail
    insertTail(snakeBodyList, newSeg);

    snake->length++;
    printf("[grow_snake] snake length => %d\n", snake->length);
}

/**
 * draw_snake:
 *   We run through the linked list. The head is the first node,
 *   so we do a flag isHead to draw the head vs the body.
 */
void draw_snake(void)
{
    if (!snakeBodyList) {
        printf("[draw_snake] no list!\n");
        return;
    }

    LLNode* ptr = getHead(snakeBodyList);
    if (!ptr) {
        printf("[draw_snake] empty!\n");
        return;
    }

    bool firstSegment = true;
    while (ptr) {
        SnakeItem* seg = (SnakeItem*) ptr->data;
        if (firstSegment) {
            // We'll forcibly use draw_snake_head if you want guaranteed head
            // but we already set newHead->draw = draw_snake_head, so either approach is fine
            seg->draw(seg->position.x, seg->position.y);
            firstSegment = false;
        } else {
            seg->draw(seg->position.x, seg->position.y);
        }
        ptr = getNext(ptr);
    }
}

/**
 * update_snake_direction:
 *   optional method if you want to read user inputs here,
 *   but we typically do that in main. We'll keep it for reference.
 */
void update_snake_direction(Snake* s, GameInputs inputs)
{
    if (!s) return;
    printf("[update_snake_direction] current dir=%d, up=%d down=%d left=%d right=%d\n",
           s->direction, inputs.up, inputs.down, inputs.left, inputs.right);

    // no 180 flips
    if (inputs.up && s->direction != DOWNWARD) {
        s->direction = UPWARD;
    } else if (inputs.down && s->direction != UPWARD) {
        s->direction = DOWNWARD;
    } else if (inputs.left && s->direction != RIGHT) {
        s->direction = LEFT;
    } else if (inputs.right && s->direction != LEFT) {
        s->direction = RIGHT;
    }
}

/**
 * get_snake:
 *   returns the global snake pointer
 */
Snake* get_snake(void)
{
    return snake;
}