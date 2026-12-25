/*
 * text_editor.h
 * Core data structures and shared prototypes for the console text editor.
 *
 * Text is stored as a doubly linked list of lines.
 * Undo/redo history is stored in two dynamic-array stacks.
 *
 * NOTE: the other headers contain function definitions, so the project is a
 * single translation unit: compile only text_editor.c.
 */
#ifndef TEXT_EDITOR_H
#define TEXT_EDITOR_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FILENAME    256
#define MAX_INPUT       1024

/* One line of text in the document */
typedef struct Node 
{
    char *text;            /* heap-allocated, NUL-terminated line (no '\n') */
    struct Node *prev;
    struct Node *next;
} Node;

/* One undoable operation */
typedef struct
 {
    char *operation;       /* "insert" or "delete"                    */
    char *text;            /* text inserted / deleted ('\n' = newline) */
    int   cursorLine;      /* 0-based line where the operation began   */
    int   cursorPos;       /* 0-based column where the operation began */
} Action;

/* Growable stack of actions */
typedef struct 
{
    Action *actions;
    int size;
    int capacity;
} DynamicArrayStack;

/* The editor state */
typedef struct
 {
    Node *head;            /* first line   */
    Node *tail;            /* last line    */
    Node *cursor;          /* current line */
    int   cursorLine;      /* 0-based line number of the cursor   */
    int   cursorPos;       /* 0-based column of the cursor        */
    int   lineCount;
    char *clipboard;       /* last copied/cut text (or NULL)      */
    char  filename[MAX_FILENAME];
    int   modified;        /* unsaved changes?                    */
    DynamicArrayStack undoStack;
    DynamicArrayStack redoStack;
} TextEditor;

/* Primitives defined in text_ops.h but used by undo_redo.h */
void  outOfMemory(void);
char *dupString(const char *s);
void  setCursor(TextEditor *ed, int line, int pos);
void  rawInsert(TextEditor *ed, const char *text);
char *rawDeleteForward(TextEditor *ed, int n);

#endif
