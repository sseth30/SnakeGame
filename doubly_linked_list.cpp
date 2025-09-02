//=================================================================
// Implementation for DLL module.
//
// Copyright 2025 Georgia Tech.  All rights reserved.
// The materials provided by the instructor in this course are for
// the use of the students currently enrolled in the course.
// Copyrighted course materials may not be further disseminated.
// This file must not be made publicly available anywhere.
//=================================================================
#include <stdlib.h>
#include <stdio.h>
#include "doubly_linked_list.h"

// Creates a new node by allocating space for it on the heap.
// If allocation fails, we exit with an error.
LLNode* create_llnode(void* data) {
    LLNode* freshNode = (LLNode*) malloc(sizeof(LLNode));
    if (freshNode == NULL) {
        perror("Failed to allocate memory for LLNode");
        exit(EXIT_FAILURE);
    }
    freshNode->data = data;
    freshNode->prev = NULL;
    freshNode->next = NULL;
    return freshNode;
}

// Makes a new doubly linked list structure
DLinkedList* create_dlinkedlist(void) {
    DLinkedList* dll = (DLinkedList*) malloc(sizeof(DLinkedList));
    if (dll == NULL) {
        perror("Failed to allocate memory for DLinkedList");
        exit(EXIT_FAILURE);
    }
    dll->head = NULL;
    dll->tail = NULL;
    dll->size = 0;
    return dll;
}

// Returns how many nodes are in the list (or 0 if the list is NULL)
int getSize(DLinkedList* dLinkedList) {
    if (dLinkedList == NULL) {
        return 0;
    }
    return dLinkedList->size;
}

// Returns the head node (NULL if list is NULL)
LLNode* getHead(DLinkedList* dLinkedList) {
    if (dLinkedList == NULL) {
        return NULL;
    }
    return dLinkedList->head;
}

// Returns the tail node (NULL if list is NULL)
LLNode* getTail(DLinkedList* dLinkedList) {
    if (dLinkedList == NULL) {
        return NULL;
    }
    return dLinkedList->tail;
}

// Returns the node after node (or NULL if node is NULL)
LLNode* getNext(LLNode* node) {
    if (node == NULL) {
        return NULL;
    }
    return node->next;
}

// Returns the node before node (or NULL if node is NULL)
LLNode* getPrev(LLNode* node) {
    if (node == NULL) {
        return NULL;
    }
    return node->prev;
}

// Returns the data pointer stored in node
void* getData(LLNode* node) {
    if (node == NULL) {
        return NULL;
    }
    return node->data;
}

// Inserts data after prev_node (which must not be NULL)
void insertAfter(DLinkedList* dLinkedList, LLNode* prev_node, void* data) {
    if (prev_node == NULL) {
        printf("Error: the given previous node cannot be NULL\n");
        return;
    }
    LLNode* freshNode = create_llnode(data);

    // Link our new node in between prev_node and prev_node->next
    freshNode->prev = prev_node;
    freshNode->next = prev_node->next;

    // If prev_node was the tail, update the lists tail pointer
    if (prev_node->next == NULL) {
        dLinkedList->tail = freshNode;
    } else {
        prev_node->next->prev = freshNode;
    }
    prev_node->next = freshNode;
    dLinkedList->size++;
}

// Inserts data before next_node (which must not be NULL)
void insertBefore(DLinkedList* dLinkedList, LLNode* next_node, void* data){
    if (next_node == NULL) {
        printf("the given next node cannot be NULL");
        return;
    }
    LLNode* newNode = create_llnode(data);
    newNode->next = next_node;
    newNode->prev = next_node->prev;

    // If next_node was originally the head, we need to adjust the list head
    if (next_node->prev == NULL) {
        dLinkedList->head = newNode;
    } else {
        next_node->prev->next = newNode;
    }
    next_node->prev = newNode;
    dLinkedList->size++;
}

// Inserts data at the front of the list; if empty, we set both head and tail
void insertHead(DLinkedList* dLinkedList, void* data) {
    // If the list is empty, head/tail both become the new node
    if (dLinkedList->head == NULL) {
        LLNode* first = create_llnode(data);
        dLinkedList->head = first;
        dLinkedList->tail = first;
        dLinkedList->size++;
    } else {
        // Otherwise, just call insertBefore to place data in front
        insertBefore(dLinkedList, dLinkedList->head, data);
    }
}

// Inserts data at the end of the list; if empty, it's equivalent to insertHead
void insertTail(DLinkedList* dLinkedList, void* data) {
    if (dLinkedList->tail == NULL) {
        // Empty list, same effect as insertHead
        insertHead(dLinkedList, data);
    } else {
        // Otherwise, append after the existing tail
        insertAfter(dLinkedList, dLinkedList->tail, data);
    }
}

// Removes node from the list and frees node->data, then node itself
void deleteNode(DLinkedList* dLinkedList, LLNode* node) {
    if (node == NULL) {
        printf("Error: Cannot delete a NULL node.\n");
        return;
    }
    // If node is at the head, move the head pointer
    if (node->prev == NULL) {
        dLinkedList->head = node->next;
    } else {
        node->prev->next = node->next;
    }

    // If node is at the tail, move the tail pointer
    if (node->next == NULL) {
        dLinkedList->tail = node->prev;
    } else {
        node->next->prev = node->prev;
    }

    // Free the nodes data, then free the node
    free(node->data);
    free(node);

    // One fewer item in the list now
    dLinkedList->size--;
}

// Frees all nodes (and their data) in the list, then frees the list itself
void destroyList(DLinkedList* dLinkedList) {
    if (dLinkedList == NULL) {
        return;
    }
    LLNode* walker = dLinkedList->head;
    while (walker != NULL) {
        LLNode* nextOne = walker->next;
        free(walker->data);
        free(walker);
        walker = nextOne;
    }
    free(dLinkedList);
}

// Splits the list at node, such that the original list goes from head up to node,
// while the new list goes from node->next through the old tail.
DLinkedList* split(DLinkedList* dLinkedList, LLNode* node) {
    // If list or node is invalid, or node is last in the list, theres nothing to split
    if (dLinkedList == NULL || node == NULL || node->next == NULL) {
        return NULL;
    }

    // Make a new list for everything after node
    DLinkedList* splittedList = create_dlinkedlist();
    splittedList->head = node->next;
    splittedList->tail = dLinkedList->tail;

    // Break the chain so our original list ends at node
    node->next->prev = NULL;
    node->next = NULL;

    // Recount how many nodes go into splittedList
    int newCount = 0;
    LLNode* tmp = splittedList->head;
    while (tmp != NULL) {
        newCount++;
        if (tmp->next == NULL) {
            break;
        }
        tmp = tmp->next;
    }
    splittedList->size = newCount;

    // Recount how many remain in the original list
    int oldCount = 0;
    LLNode* scan = dLinkedList->head;
    while (scan != NULL) {
        oldCount++;
        if (scan == node) {
            break;
        }
        scan = scan->next;
    }
    dLinkedList->tail = node;
    dLinkedList->size = oldCount;

    return splittedList;
}
