/*
 * display_search.h
 * Rendering the document, cursor position, find and replace.
 */
#ifndef DISPLAY_SEARCH_H
#define DISPLAY_SEARCH_H

#include "text_editor.h"
#include "text_ops.h"

void showCursorPosition(const TextEditor *ed) {
    printf("Cursor position: Line %d, Column %d\n",
           ed->cursorLine + 1, ed->cursorPos);
}

void displayText(const TextEditor *ed) {
    printf("-------------------------------------------------------\n");
    printf(" %s%s  (%d line%s)\n",
           ed->filename[0] ? ed->filename : "[untitled]",
           ed->modified ? " *" : "",
           ed->lineCount, ed->lineCount == 1 ? "" : "s");
    printf("-------------------------------------------------------\n");
    int n = 1;
    for (Node *p = ed->head; p; p = p->next, n++) {
        printf("%4d | %s\n", n, p->text);
        if (p == ed->cursor)                    /* caret under cursor column */
            printf("     | %*s^\n", ed->cursorPos, "");
    }
    printf("-------------------------------------------------------\n");
    showCursorPosition(ed);
}

/* Prints every match; returns the number of matches */
int findText(const TextEditor *ed, const char *pattern) {
    size_t pl = strlen(pattern);
    if (pl == 0) return -1;
    int count = 0, line = 1;
    for (Node *n = ed->head; n; n = n->next, line++) {
        const char *p = n->text;
        while ((p = strstr(p, pattern)) != NULL) {
            printf("Found \"%s\" at Line %d, Column %d\n",
                   pattern, line, (int)(p - n->text));
            count++;
            p += pl;
        }
    }
    return count;
}

/* Replaces every occurrence. Each replacement goes through the normal
   delete + insert path, so it can be undone (2 undo steps per match).
   Returns the number of replacements, or -1 for an empty pattern. */
int replaceText(TextEditor *ed, const char *oldS, const char *newS) {
    int ol = (int)strlen(oldS);
    if (ol == 0) return -1;
    int count = 0;
    for (int l = 0; l < ed->lineCount; l++) {
        setCursor(ed, l, 0);
        int from = 0;
        for (;;) {
            const char *line = ed->cursor->text;
            if (from > (int)strlen(line)) break;
            const char *m = strstr(line + from, oldS);
            if (!m) break;
            int col = (int)(m - line);
            setCursor(ed, l, col + ol);         /* just after the match   */
            deleteCharacters(ed, ol);           /* cursor is now at col   */
            insertText(ed, newS);               /* no-op when newS is ""  */
            from = ed->cursorPos;               /* continue after new text */
            count++;
        }
    }
    return count;
}

#endif
