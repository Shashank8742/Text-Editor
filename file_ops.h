/*
 * file_ops.h
 * Open, save and close files.
 * Lines are stored without '\n'; saving writes one '\n' after every line.
 */
#ifndef FILE_OPS_H
#define FILE_OPS_H

#include "text_editor.h"
#include "text_ops.h"

/* Read one line of any length; NULL at end of file */
static char *readLine(FILE *fp) {
    size_t cap = 64, n = 0;
    char *buf = malloc(cap);
    int c;
    if (!buf) outOfMemory();
    while ((c = fgetc(fp)) != EOF && c != '\n') {
        if (n + 1 >= cap) {
            cap *= 2;
            char *t = realloc(buf, cap);
            if (!t) outOfMemory();
            buf = t;
        }
        buf[n++] = (char)c;
    }
    if (c == EOF && n == 0) { free(buf); return NULL; }
    if (n > 0 && buf[n - 1] == '\r') n--;      /* tolerate CRLF files */
    buf[n] = '\0';
    return buf;
}

/* Returns 1 on success, 0 if the file can't be opened */
int openFile(TextEditor *ed, const char *name, int *lines, long *chars) {
    FILE *fp = fopen(name, "r");
    if (!fp) return 0;

    resetDocument(ed);
    int first = 1;
    long total = 0;
    char *line;
    while ((line = readLine(fp)) != NULL) {
        total += (long)strlen(line);
        if (first) {
            free(ed->head->text);
            ed->head->text = line;
            first = 0;
        } else {
            Node *n = malloc(sizeof(Node));
            if (!n) outOfMemory();
            n->text = line;
            n->prev = ed->tail;
            n->next = NULL;
            ed->tail->next = n;
            ed->tail = n;
            ed->lineCount++;
        }
    }
    fclose(fp);

    setCursor(ed, 0, 0);
    strncpy(ed->filename, name, MAX_FILENAME - 1);
    ed->filename[MAX_FILENAME - 1] = '\0';
    *lines = ed->lineCount;
    *chars = total;
    return 1;
}

/* name may be NULL/empty to reuse the current file name.
   Returns 1 on success, 0 on failure. */
int saveFile(TextEditor *ed, const char *name, int *lines, long *chars) {
    if (!name || !*name) name = ed->filename;
    if (!*name) return 0;
    FILE *fp = fopen(name, "w");
    if (!fp) return 0;

    long total = 0;
    for (Node *n = ed->head; n; n = n->next) {
        fputs(n->text, fp);
        fputc('\n', fp);
        total += (long)strlen(n->text);
    }
    fclose(fp);

    strncpy(ed->filename, name, MAX_FILENAME - 1);
    ed->filename[MAX_FILENAME - 1] = '\0';
    ed->modified = 0;
    *lines = ed->lineCount;
    *chars = total;
    return 1;
}

/* Returns 1 if closed, -1 if there are unsaved changes and force == 0 */
int closeFile(TextEditor *ed, int force) {
    if (ed->modified && !force) return -1;
    resetDocument(ed);
    return 1;
}

#endif
