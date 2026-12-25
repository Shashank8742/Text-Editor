/*
 * text_ops.h
 * Editor lifecycle, cursor navigation and text manipulation
 * (insert, delete, copy, cut, paste, delete line).
 *
 * Positions are 0-based internally. A '\n' counts as ONE character when
 * deleting or undoing, so line breaks can be removed like any other char.
 */
#ifndef TEXT_OPS_H
#define TEXT_OPS_H

#include "text_editor.h"
#include "undo_redo.h"

/* ---------- memory helpers ---------- */

void outOfMemory(void) {
    fputs("Fatal: out of memory\n", stderr);
    exit(1);
}

char *dupString(const char *s) {
    size_t n = strlen(s);
    char *p = malloc(n + 1);
    if (!p) outOfMemory();
    memcpy(p, s, n + 1);
    return p;
}

Node *createNode(const char *text, size_t len) {
    Node *n = malloc(sizeof(Node));
    char *t = malloc(len + 1);
    if (!n || !t) outOfMemory();
    memcpy(t, text, len);
    t[len] = '\0';
    n->text = t;
    n->prev = n->next = NULL;
    return n;
}

/* ---------- editor lifecycle ---------- */

void initEditor(TextEditor *ed) {
    ed->head = ed->tail = ed->cursor = createNode("", 0);
    ed->cursorLine = ed->cursorPos = 0;
    ed->lineCount = 1;
    ed->clipboard = NULL;
    ed->filename[0] = '\0';
    ed->modified = 0;
    initStack(&ed->undoStack);
    initStack(&ed->redoStack);
}

static void freeLines(TextEditor *ed) {
    Node *n = ed->head;
    while (n) {
        Node *next = n->next;
        free(n->text);
        free(n);
        n = next;
    }
}

/* Throw away the document and history; leave one empty line */
void resetDocument(TextEditor *ed) {
    freeLines(ed);
    ed->head = ed->tail = ed->cursor = createNode("", 0);
    ed->cursorLine = ed->cursorPos = 0;
    ed->lineCount = 1;
    ed->filename[0] = '\0';
    ed->modified = 0;
    clearStack(&ed->undoStack);
    clearStack(&ed->redoStack);
}

void freeEditor(TextEditor *ed) {
    freeLines(ed);
    free(ed->clipboard);
    freeStack(&ed->undoStack);
    freeStack(&ed->redoStack);
}

/* ---------- cursor navigation ---------- */

/* Absolute positioning (clamped to valid range) */
void setCursor(TextEditor *ed, int line, int pos) {
    if (line < 0) line = 0;
    if (line >= ed->lineCount) line = ed->lineCount - 1;
    Node *n = ed->head;
    for (int i = 0; i < line; i++) n = n->next;
    int len = (int)strlen(n->text);
    if (pos < 0) pos = 0;
    if (pos > len) pos = len;
    ed->cursor = n;
    ed->cursorLine = line;
    ed->cursorPos = pos;
}

int moveCursorUp(TextEditor *ed) {
    if (!ed->cursor->prev) return 0;
    ed->cursor = ed->cursor->prev;
    ed->cursorLine--;
    int len = (int)strlen(ed->cursor->text);
    if (ed->cursorPos > len) ed->cursorPos = len;
    return 1;
}

int moveCursorDown(TextEditor *ed) {
    if (!ed->cursor->next) return 0;
    ed->cursor = ed->cursor->next;
    ed->cursorLine++;
    int len = (int)strlen(ed->cursor->text);
    if (ed->cursorPos > len) ed->cursorPos = len;
    return 1;
}

int moveCursorLeft(TextEditor *ed) {
    if (ed->cursorPos > 0) { ed->cursorPos--; return 1; }
    if (!ed->cursor->prev) return 0;
    ed->cursor = ed->cursor->prev;             /* wrap to end of previous line */
    ed->cursorLine--;
    ed->cursorPos = (int)strlen(ed->cursor->text);
    return 1;
}

int moveCursorRight(TextEditor *ed) {
    if (ed->cursorPos < (int)strlen(ed->cursor->text)) { ed->cursorPos++; return 1; }
    if (!ed->cursor->next) return 0;
    ed->cursor = ed->cursor->next;             /* wrap to start of next line */
    ed->cursorLine++;
    ed->cursorPos = 0;
    return 1;
}

void jumpToStartOfFile(TextEditor *ed) { setCursor(ed, 0, 0); }
void jumpToEndOfFile(TextEditor *ed) {
    ed->cursor = ed->tail;
    ed->cursorLine = ed->lineCount - 1;
    ed->cursorPos = (int)strlen(ed->tail->text);
}
void jumpToStartOfLine(TextEditor *ed) { ed->cursorPos = 0; }
void jumpToEndOfLine(TextEditor *ed)   { ed->cursorPos = (int)strlen(ed->cursor->text); }

/* ---------- low-level edits (no history) ---------- */

static void insertInLine(TextEditor *ed, const char *s, size_t n) {
    if (n == 0) return;
    Node *c = ed->cursor;
    size_t len = strlen(c->text);
    size_t pos = (size_t)ed->cursorPos;
    char *t = realloc(c->text, len + n + 1);
    if (!t) outOfMemory();
    memmove(t + pos + n, t + pos, len - pos + 1);
    memcpy(t + pos, s, n);
    c->text = t;
    ed->cursorPos += (int)n;
}

static void splitLine(TextEditor *ed) {
    Node *c = ed->cursor;
    const char *tail = c->text + ed->cursorPos;
    Node *n = createNode(tail, strlen(tail));
    c->text[ed->cursorPos] = '\0';
    n->prev = c;
    n->next = c->next;
    if (c->next) c->next->prev = n; else ed->tail = n;
    c->next = n;
    ed->cursor = n;
    ed->cursorLine++;
    ed->cursorPos = 0;
    ed->lineCount++;
}

/* Insert text at the cursor; '\n' starts a new line. Cursor ends after it. */
void rawInsert(TextEditor *ed, const char *text) {
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t seg = nl ? (size_t)(nl - p) : strlen(p);
        insertInLine(ed, p, seg);
        p += seg;
        if (nl) { splitLine(ed); p++; }
    }
}

/* Delete up to n chars FORWARD from the cursor (cursor stays put).
   Returns a malloc'd string of what was removed. */
char *rawDeleteForward(TextEditor *ed, int n) {
    char *out = malloc((size_t)n + 1);
    if (!out) outOfMemory();
    int o = 0;
    while (n > 0) {
        Node *c = ed->cursor;
        int len = (int)strlen(c->text);
        if (ed->cursorPos < len) {
            int k = len - ed->cursorPos;
            if (k > n) k = n;
            memcpy(out + o, c->text + ed->cursorPos, (size_t)k);
            o += k;
            memmove(c->text + ed->cursorPos, c->text + ed->cursorPos + k,
                    (size_t)(len - ed->cursorPos - k + 1));
            n -= k;
        } else if (c->next) {                  /* remove the line break */
            Node *nx = c->next;
            size_t nl = strlen(nx->text);
            char *t = realloc(c->text, (size_t)len + nl + 1);
            if (!t) outOfMemory();
            memcpy(t + len, nx->text, nl + 1);
            c->text = t;
            c->next = nx->next;
            if (nx->next) nx->next->prev = c; else ed->tail = c;
            free(nx->text);
            free(nx);
            ed->lineCount--;
            out[o++] = '\n';
            n--;
        } else break;
    }
    out[o] = '\0';
    return out;
}

/* Move the cursor back up to n characters (crossing lines). Returns moved. */
static int moveBack(TextEditor *ed, int n) {
    int moved = 0;
    while (moved < n) {
        if (ed->cursorPos > 0) {
            int step = ed->cursorPos < n - moved ? ed->cursorPos : n - moved;
            ed->cursorPos -= step;
            moved += step;
        } else if (ed->cursor->prev) {
            ed->cursor = ed->cursor->prev;
            ed->cursorLine--;
            ed->cursorPos = (int)strlen(ed->cursor->text);
            moved++;                           /* the newline */
        } else break;
    }
    return moved;
}

/* How many characters exist before the cursor (newlines count as 1) */
int charsBeforeCursor(const TextEditor *ed) {
    int total = ed->cursorPos;
    for (Node *n = ed->cursor->prev; n; n = n->prev)
        total += (int)strlen(n->text) + 1;
    return total;
}

/* ---------- editing commands (recorded for undo) ---------- */

int insertText(TextEditor *ed, const char *text) {
    if (!text || !*text) return 0;
    int line = ed->cursorLine, pos = ed->cursorPos;
    rawInsert(ed, text);
    pushAction(&ed->undoStack, makeAction("insert", text, line, pos));
    clearStack(&ed->redoStack);
    ed->modified = 1;
    return 1;
}

/* Backspace-style: removes n characters BEFORE the cursor */
int deleteCharacters(TextEditor *ed, int n) {
    if (n <= 0 || n > charsBeforeCursor(ed)) return 0;
    moveBack(ed, n);
    int line = ed->cursorLine, pos = ed->cursorPos;
    char *removed = rawDeleteForward(ed, n);
    pushAction(&ed->undoStack, makeAction("delete", removed, line, pos));
    free(removed);
    clearStack(&ed->redoStack);
    ed->modified = 1;
    return 1;
}

/* Remove the entire current line, including its line break */
void deleteLine(TextEditor *ed) {
    int len = (int)strlen(ed->cursor->text);
    if (ed->cursor->next) {
        setCursor(ed, ed->cursorLine + 1, 0);
        deleteCharacters(ed, len + 1);
    } else {
        setCursor(ed, ed->cursorLine, len);
        deleteCharacters(ed, len + (ed->cursor->prev ? 1 : 0));
    }
}

/* ---------- clipboard (works on the current line) ---------- */

void copyText(TextEditor *ed) {
    free(ed->clipboard);
    ed->clipboard = dupString(ed->cursor->text);
}

void cutText(TextEditor *ed) {
    copyText(ed);
    deleteLine(ed);
}

int pasteText(TextEditor *ed) {
    if (!ed->clipboard) return 0;
    if (!*ed->clipboard) return 1;             /* empty clipboard: nothing to do */
    return insertText(ed, ed->clipboard);
}

#endif
