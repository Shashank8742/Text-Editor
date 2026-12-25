/*
 * text_editor.c
 * Main controller: menu, command parsing and the interactive loop.
 *
 * Build:  gcc -o text_editor text_editor.c -std=c99 -Wall -Wextra
 * Run:    ./text_editor
 */
#include "text_editor.h"
#include "text_ops.h"
#include "undo_redo.h"
#include "file_ops.h"
#include "display_search.h"

static void printMenu(void) {
    puts("=======================================================");
    puts("                   TEXT EDITOR v1.0");
    puts("=======================================================");
    puts("Editing:");
    puts("  insert <text>        insert text at cursor (use \\n for a new line)");
    puts("  newline              insert a line break");
    puts("  delete <n>           delete n characters BEFORE the cursor");
    puts("  delline              delete the current line");
    puts("  copy | cut | paste   clipboard (copy/cut work on current line)");
    puts("  undo | redo          multi-level undo / redo");
    puts("Navigation:");
    puts("  up | down | left | right");
    puts("  home | end           start / end of line");
    puts("  top | bottom         start / end of file");
    puts("  goto <line> [col]    jump to a position (1-based line)");
    puts("Search:");
    puts("  find <text>");
    puts("  replace <old> <new>  (use \"quotes\" for words with spaces)");
    puts("Files:");
    puts("  open <file> | save [file] | close | close!");
    puts("Other:");
    puts("  print | pos | help | exit | exit!");
    puts("=======================================================");
}

/* Read one token (optionally "quoted") from s into out; returns rest of s */
static const char *parseToken(const char *s, char *out, size_t cap) {
    size_t n = 0;
    while (*s == ' ') s++;
    if (*s == '"') {
        s++;
        while (*s && *s != '"') { if (n + 1 < cap) out[n++] = *s; s++; }
        if (*s == '"') s++;
    } else {
        while (*s && *s != ' ') { if (n + 1 < cap) out[n++] = *s; s++; }
    }
    out[n] = '\0';
    return s;
}

/* Turn the two characters "\n" into a real newline, in place */
static void unescapeNewlines(char *s) {
    char *w = s;
    for (; *s; s++) {
        if (s[0] == '\\' && s[1] == 'n') { *w++ = '\n'; s++; }
        else *w++ = *s;
    }
    *w = '\0';
}

/* Returns 0 when the program should exit, 1 otherwise */
static int handleCommand(TextEditor *ed, char *input) {
    char cmd[32];
    int off = 0;
    if (sscanf(input, "%31s%n", cmd, &off) != 1) return 1;   /* blank line */
    const char *args = input + off;
    if (*args == ' ') args++;                                /* one separator */

    if (strcmp(cmd, "insert") == 0) {
        char text[MAX_INPUT];
        strncpy(text, args, sizeof text - 1);
        text[sizeof text - 1] = '\0';
        unescapeNewlines(text);
        if (insertText(ed, text)) puts("OK: Text inserted successfully.");
        else puts("Error: Usage: insert <text>");
    }
    else if (strcmp(cmd, "newline") == 0) {
        insertText(ed, "\n");
        puts("OK: Line break inserted.");
    }
    else if (strcmp(cmd, "delete") == 0) {
        char *end;
        long n = strtol(args, &end, 10);
        if (end == args || n <= 0) puts("Error: Usage: delete <positive number>");
        else if (n > charsBeforeCursor(ed))
            printf("Error: Cannot delete %ld characters. Only %d characters available.\n",
                   n, charsBeforeCursor(ed));
        else {
            deleteCharacters(ed, (int)n);
            printf("OK: Deleted %ld characters successfully.\n", n);
        }
    }
    else if (strcmp(cmd, "delline") == 0) { deleteLine(ed); puts("OK: Line deleted."); }
    else if (strcmp(cmd, "copy") == 0)     { copyText(ed);  puts("OK: Line copied."); }
    else if (strcmp(cmd, "cut") == 0)      { cutText(ed);   puts("OK: Line cut."); }
    else if (strcmp(cmd, "paste") == 0) {
        if (pasteText(ed)) puts("OK: Pasted.");
        else puts("Error: Clipboard is empty.");
    }
    else if (strcmp(cmd, "undo") == 0) {
        if (undoOperation(ed)) puts("OK: Undo operation successful.");
        else puts("Error: Nothing to undo.");
    }
    else if (strcmp(cmd, "redo") == 0) {
        if (redoOperation(ed)) puts("OK: Redo operation successful.");
        else puts("Error: Nothing to redo.");
    }
    else if (strcmp(cmd, "up") == 0)    { if (!moveCursorUp(ed))    puts("Error: Already at first line."); }
    else if (strcmp(cmd, "down") == 0)  { if (!moveCursorDown(ed))  puts("Error: Already at last line."); }
    else if (strcmp(cmd, "left") == 0)  { if (!moveCursorLeft(ed))  puts("Error: Already at start of file."); }
    else if (strcmp(cmd, "right") == 0) { if (!moveCursorRight(ed)) puts("Error: Already at end of file."); }
    else if (strcmp(cmd, "home") == 0)   jumpToStartOfLine(ed);
    else if (strcmp(cmd, "end") == 0)    jumpToEndOfLine(ed);
    else if (strcmp(cmd, "top") == 0)    jumpToStartOfFile(ed);
    else if (strcmp(cmd, "bottom") == 0) jumpToEndOfFile(ed);
    else if (strcmp(cmd, "goto") == 0) {
        int line = 1, col = 0;
        if (sscanf(args, "%d %d", &line, &col) >= 1) setCursor(ed, line - 1, col);
        else puts("Error: Usage: goto <line> [col]");
    }
    else if (strcmp(cmd, "find") == 0) {
        char pat[MAX_INPUT];
        parseToken(args, pat, sizeof pat);
        int n = findText(ed, pat);
        if (n < 0) puts("Error: Usage: find <text>");
        else printf("OK: Search completed. %d match%s found.\n", n, n == 1 ? "" : "es");
    }
    else if (strcmp(cmd, "replace") == 0) {
        char a[MAX_INPUT], b[MAX_INPUT];
        const char *rest = parseToken(args, a, sizeof a);
        parseToken(rest, b, sizeof b);
        int n = replaceText(ed, a, b);
        if (n < 0) puts("Error: Usage: replace <old> <new>");
        else printf("OK: Replaced %d occurrence%s.\n", n, n == 1 ? "" : "s");
    }
    else if (strcmp(cmd, "open") == 0) {
        char name[MAX_FILENAME];
        int lines; long chars;
        parseToken(args, name, sizeof name);
        if (!*name) puts("Error: Usage: open <file>");
        else if (ed->modified) puts("Error: Unsaved changes. 'save' first or 'close!' to discard.");
        else if (openFile(ed, name, &lines, &chars))
            printf("OK: File '%s' opened. Loaded %d lines, %ld characters.\n", name, lines, chars);
        else printf("Error: File '%s' not found.\n", name);
    }
    else if (strcmp(cmd, "save") == 0) {
        char name[MAX_FILENAME];
        int lines; long chars;
        parseToken(args, name, sizeof name);
        if (saveFile(ed, name, &lines, &chars))
            printf("OK: File saved as '%s'. Saved %d lines, %ld characters.\n",
                   ed->filename, lines, chars);
        else puts("Error: Could not save (give a file name: save <file>).");
    }
    else if (strcmp(cmd, "close") == 0 || strcmp(cmd, "close!") == 0) {
        if (closeFile(ed, cmd[5] == '!') == 1) puts("OK: File closed successfully.");
        else puts("Error: Unsaved changes. Use 'save' or 'close!' to discard.");
    }
    else if (strcmp(cmd, "print") == 0) displayText(ed);
    else if (strcmp(cmd, "pos") == 0)   showCursorPosition(ed);
    else if (strcmp(cmd, "help") == 0)  printMenu();
    else if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "exit!") == 0) {
        if (ed->modified && cmd[4] != '!') {
            puts("Error: Unsaved changes. Use 'save' or 'exit!' to quit anyway.");
            return 1;
        }
        puts("Goodbye! Thank you for using Text Editor v1.0");
        return 0;
    }
    else {
        printf("Error: Unknown command '%s'.\nType 'help' for available commands.\n", cmd);
    }
    return 1;
}

int main(void) {
    TextEditor ed;
    char input[MAX_INPUT];

    initEditor(&ed);
    printMenu();

    for (;;) {
        printf("\nEnter command: ");
        fflush(stdout);
        if (!fgets(input, sizeof input, stdin)) break;       /* EOF (Ctrl+D) */
        input[strcspn(input, "\r\n")] = '\0';
        if (!handleCommand(&ed, input)) break;
    }

    freeEditor(&ed);
    return 0;
}
