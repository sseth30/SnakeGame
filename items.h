// ============================================
// The header file for the Items class file.
//
// Copyright 2025 Georgia Tech. All rights reserved.
// The materials provided by the instructor in this course are for
// the use of the students currently enrolled in the course.
// Copyrighted course materials may not be further disseminated.
// This file must NOT be made publicly available anywhere.
//==================================================================


#ifndef ITEMS_H
#define ITEMS_H

#include "doubly_linked_list.h"
#include "globals.h"

// Defines for item types
#define FRUIT 0
#define BOOST 1
#define POISON 2
#define DEATH 3
#define REVERSE 4
#define CLOUD 5

// Decide how many items you want at once
#define NUM_ITEMS 10

typedef struct {
    DLinkedList* items_list; 
    void* data; 
} Items;

typedef struct {
    int type;              // FRUIT, BOOST, POISON, etc.
    void (*draw)(int, int);   // e.g. draw_fruit, draw_boost
    point position;        // (x,y) location on the grid
    void* data;            // For advanced features if needed
} Item;

void items_init(void);
Items* get_items(void);

// Return 1 if collision is game-ending, else 0
bool check_item_collision();

// Re-randomize or remove item from the list
void replace_item(LLNode* current_item);

// Draw every item in items_list
void draw_items();

extern Items* items;

#endif