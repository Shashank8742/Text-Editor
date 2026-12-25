/*
 * undo_redo.h
 * Dynamic-array stack plus undo / redo execution.
 *
 * Every edit pushes an Action on the undo stack and clears the redo stack.
 *   undo : pop undo stack, apply the INVERSE, push on redo stack
 *   redo : pop redo stack, re-apply the action, push on undo stack
 */
#ifndef UNDO_REDO_H
#define UNDO_REDO_H

#include "text_editor.h"

/* ---------- stack primitives ---------- */

void initStack(DynamicArrayStack *s) {
    s->size = 0;
    s->capacity = 8;
    s->actions = malloc(sizeof(Action) * (size_t)s->capacity);
    if (!s->actions) outOfMemory();
}

int isStackEmpty(const DynamicArrayStack *s) { return s->size == 0; }

void pushAction(DynamicArrayStack *s, Action a) {
    if (s->size == s->capacity) {              /* grow x2 when full */
        int newCap = s->capacity * 2;
        Action *p = realloc(s->actions, sizeof(Action) * (size_t)newCap);
        if (!p) outOfMemory();
        s->actions = p;
        s->capacity = newCap;
    }
    s->actions[s->size++] = a;
}

/* Returns 1 and fills *out on success, 0 if the stack is empty */
int popAction(DynamicArrayStack *s, Action *out) {
    if (isStackEmpty(s)) return 0;
    *out = s->actions[--s->size];
    return 1;
}

Action *peekAction(DynamicArrayStack *s) {
    return isStackEmpty(s) ? NULL : &s->actions[s->size - 1];
}

void freeAction(Action *a) {
    free(a->operation);
    free(a->text);
    a->operation = NULL;
    a->text = NULL;
}

void clearStack(DynamicArrayStack *s) {
    while (s->size > 0) freeAction(&s->actions[--s->size]);
}

void freeStack(DynamicArrayStack *s) {
    clearStack(s);
    free(s->actions);
    s->actions = NULL;
    s->capacity = 0;
}

Action makeAction(const char *op, const char *text, int line, int pos) {
    Action a;
    a.operation  = dupString(op);
    a.text       = dupString(text);
    a.cursorLine = line;
    a.cursorPos  = pos;
    return a;
}

/* ---------- undo / redo ---------- */

/* Re-apply an action exactly as it originally happened */
static void applyForward(TextEditor *ed, const Action *a) {
    setCursor(ed, a->cursorLine, a->cursorPos);
    if (strcmp(a->operation, "insert") == 0)
        rawInsert(ed, a->text);
    else {
        char *removed = rawDeleteForward(ed, (int)strlen(a->text));
        free(removed);
    }
}

/* Apply the opposite of an action */
static void applyInverse(TextEditor *ed, const Action *a) {
    setCursor(ed, a->cursorLine, a->cursorPos);
    if (strcmp(a->operation, "insert") == 0) {
        char *removed = rawDeleteForward(ed, (int)strlen(a->text));
        free(removed);
    } else {
        rawInsert(ed, a->text);
    }
}

/* Returns 1 on success, 0 if there is nothing to undo */
int undoOperation(TextEditor *ed) {
    Action a;
    if (!popAction(&ed->undoStack, &a)) return 0;
    applyInverse(ed, &a);
    pushAction(&ed->redoStack, a);
    ed->modified = 1;
    return 1;
}

/* Returns 1 on success, 0 if there is nothing to redo */
int redoOperation(TextEditor *ed) {
    Action a;
    if (!popAction(&ed->redoStack, &a)) return 0;
    applyForward(ed, &a);
    pushAction(&ed->undoStack, a);
    ed->modified = 1;
    return 1;
}

#endif
