/* SPDX-License-Identifier: Apache-2.0 */
#include "StartGame.h"
#include "Settings.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    wchar_t program[MAX_PATH];
    char *source;                /* our script, as a JSON text */
    HWND window;
    UINT message;
    HANDLE process, to_game, from_game;
    DWORD id;
    int number;                  /* of the last command */
    bool page;                   /* the game's page was there and got the script */
} game;

/* ------------------------------------------------------------- the little JSON we need */

static char *json_text(const char *text)
{
    size_t n = strlen(text);
    char *out = malloc(n * 6 + 3), *p = out;
    if (!out) return NULL;
    *p++ = '"';
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) {
        if (*c == '"' || *c == '\\') { *p++ = '\\'; *p++ = (char)*c; }
        else if (*c < 0x20) p += sprintf(p, "\\u%04x", *c);
        else *p++ = (char)*c;
    }
    *p++ = '"';
    *p = 0;
    return out;
}

/* Copies the text behind "name":" that comes first after `from`. Chromium writes its messages without spaces, and these values (ids, kinds,
 * addresses) never hold an escaped quote. */
static bool value_of(const char *from, const char *name, char *out, size_t size)
{
    char key[48];
    snprintf(key, sizeof key, "\"%s\":\"", name);
    const char *a = strstr(from, key), *b = a ? strchr(a += strlen(key), '"') : NULL;
    if (!b || (size_t)(b - a) >= size) return false;
    memcpy(out, a, (size_t)(b - a));
    out[b - a] = 0;
    return true;
}

/* -------------------------------------------------------------- talking to the game */

static bool send_command(game *g, const char *session, const char *method, const char *values)
{
    size_t size = strlen(values) + 256;
    char *text = malloc(size);
    if (!text) return false;
    int n = session ? snprintf(text, size, "{\"id\":%d,\"sessionId\":\"%s\",\"method\":\"%s\",\"params\":%s}", ++g->number, session, method, values)
                    : snprintf(text, size, "{\"id\":%d,\"method\":\"%s\",\"params\":%s}", ++g->number, method, values);
    bool ok = n > 0 && (size_t)n < size;
    for (DWORD done, sent = 0; ok && sent < (DWORD)n + 1; sent += done)   /* the zero at the end belongs to the message */
        ok = WriteFile(g->to_game, text + sent, (DWORD)n + 1 - sent, &done, NULL) && done;
    free(text);
    return ok;
}

/* Each page and worker of the game waits until we let it go on. The pages get our script first; it looks itself which one it is on. */
static void on_message(game *g, const char *text)
{
    /* A page is empty when it comes, and is sent to its address afterwards. */
    if (!g->page && strstr(text, "\"method\":\"Page.frameNavigated\"") && strstr(text, "renderer/index.html")) {
        g->page = true;
        log_line(L"the game's page is there");
    }
    if (!strstr(text, "\"method\":\"Target.attachedToTarget\"")) return;
    char session[80], kind[32];
    const char *info = strstr(text, "\"targetInfo\":");
    if (!info || !value_of(text, "sessionId", session, sizeof session) || !value_of(info, "type", kind, sizeof kind)) return;
    if (!strcmp(kind, "page")) {
        size_t size = strlen(g->source) + 16;
        char *values = malloc(size);
        if (values) {
            snprintf(values, size, "{\"source\":%s}", g->source);
            send_command(g, session, "Page.enable", "{}");
            send_command(g, session, "Page.addScriptToEvaluateOnNewDocument", values);
            free(values);
        }
    }
    send_command(g, session, "Runtime.runIfWaitingForDebugger", "{}");
}

/* Reads until the game closes its end. */
static void listen(game *g)
{
    size_t size = 1 << 16, used = 0;
    char *buffer = malloc(size);
    DWORD n;
    while (buffer) {
        if (used + 4096 > size) {
            char *more = realloc(buffer, size * 2);
            if (!more) break;
            buffer = more;
            size *= 2;
        }
        if (!ReadFile(g->from_game, buffer + used, (DWORD)(size - used), &n, NULL) || !n) break;
        used += n;
        char *start = buffer, *end;
        while ((end = memchr(start, 0, used - (size_t)(start - buffer)))) {
            on_message(g, start);
            start = end + 1;
        }
        used -= (size_t)(start - buffer);
        memmove(buffer, start, used);
    }
    free(buffer);
}

/* ------------------------------------------------------------------- starting it */

static bool create(game *g)
{
    HANDLE theirs[2] = { 0 };   /* what the game reads from, and writes to */
    SECURITY_ATTRIBUTES pass = { .nLength = sizeof pass, .bInheritHandle = TRUE };
    wchar_t line[MAX_PATH * 2 + 256], data[MAX_PATH] = L"", folder[MAX_PATH];
    STARTUPINFOEXW start = { .StartupInfo.cb = sizeof start };
    PROCESS_INFORMATION made = { 0 };
    SIZE_T size = 0;
    if (!CreatePipe(&theirs[0], &g->to_game, &pass, 1 << 16) || !CreatePipe(&g->from_game, &theirs[1], &pass, 1 << 16)) return false;
    SetHandleInformation(g->to_game, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(g->from_game, HANDLE_FLAG_INHERIT, 0);
    int n = swprintf(line, ARRAYSIZE(line), L"\"%ls\" --remote-debugging-pipe --remote-debugging-io-pipes=%u,%u", g->program,
                     (unsigned)(uintptr_t)theirs[0], (unsigned)(uintptr_t)theirs[1]);
    /* The tests give the game a save folder of their own. */
    if (GetEnvironmentVariableW(L"GARDENDLESS_GAME_DATA", data, MAX_PATH)) swprintf(line + n, ARRAYSIZE(line) - (size_t)n, L" --user-data-dir=\"%ls\"", data);
    wcscpy(folder, g->program);
    *wcsrchr(folder, L'\\') = 0;

    /* Only these two handles go to the game, not everything we have open. */
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    start.lpAttributeList = malloc(size);
    bool ok = start.lpAttributeList && InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size) &&
              UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, theirs, sizeof theirs, NULL, NULL) &&
              CreateProcessW(g->program, line, NULL, NULL, TRUE, EXTENDED_STARTUPINFO_PRESENT, NULL, folder, &start.StartupInfo, &made);
    DWORD error = GetLastError();
    if (start.lpAttributeList) DeleteProcThreadAttributeList(start.lpAttributeList);
    free(start.lpAttributeList);
    CloseHandle(theirs[0]);   /* now only the game has these: when it ends, our reading ends too */
    CloseHandle(theirs[1]);
    if (made.hThread) CloseHandle(made.hThread);
    g->process = made.hProcess;
    g->id = made.dwProcessId;
    SetLastError(error);
    return ok;
}

static BOOL CALLBACK find_window(HWND h, LPARAM p)
{
    DWORD id;
    GetWindowThreadProcessId(h, &id);
    if (id != ((game *)p)->id || !IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    ((game *)p)->id = 0;   /* found */
    return FALSE;
}

/* Tells the launcher when the game's window is there. */
static DWORD WINAPI wait_for_window(void *p)
{
    game g = *(game *)p;
    free(p);
    for (int i = 0; i < 1200 && g.id && WaitForSingleObject(g.process, 50) == WAIT_TIMEOUT; i++) EnumWindows(find_window, (LPARAM)&g);
    if (!g.id) PostMessageW(g.window, g.message, GAME_SHOWN, 0);
    CloseHandle(g.process);
    return 0;
}

static void watch_window(const game *g)
{
    game *copy = malloc(sizeof *copy);
    if (!copy) return;
    *copy = *g;
    if (!DuplicateHandle(GetCurrentProcess(), g->process, GetCurrentProcess(), &copy->process, 0, FALSE, DUPLICATE_SAME_ACCESS)) { free(copy); return; }
    HANDLE thread = CreateThread(NULL, 0, wait_for_window, copy, 0, NULL);
    if (thread) CloseHandle(thread);
    else { CloseHandle(copy->process); free(copy); }
}

static DWORD WINAPI run(void *p)
{
    game *g = p;
    DWORD code = 0;
    /* Once in about thirty tries the game ended by itself right after its start. A second try has always worked. */
    for (int try = 1; try <= 2 && !g->page; try++) {
        ULONGLONG begin = GetTickCount64();
        if (create(g)) {
            log_line(L"the game is started, try %d", try);
            watch_window(g);
            send_command(g, NULL, "Target.setAutoAttach", "{\"autoAttach\":true,\"waitForDebuggerOnStart\":true,\"flatten\":true}");
            listen(g);
            WaitForSingleObject(g->process, 10000);
            GetExitCodeProcess(g->process, &code);
            CloseHandle(g->process);
        } else code = GetLastError();
        log_line(L"the game ended after %llu s, code %#lx, %ls", (GetTickCount64() - begin) / 1000, code, g->page ? L"by the player" : L"before its page was there");
        if (g->to_game) CloseHandle(g->to_game);
        if (g->from_game) CloseHandle(g->from_game);
        g->to_game = g->from_game = g->process = NULL;
    }
    PostMessageW(g->window, g->message, g->page ? GAME_ENDED : GAME_NOT_STARTED, (LPARAM)code);
    free(g->source);
    free(g);
    return 0;
}

bool start_game(const wchar_t *program, const char *script, HWND window, UINT message)
{
    game *g = calloc(1, sizeof *g);
    if (!g) return false;
    wcsncpy(g->program, program, MAX_PATH - 1);
    g->source = json_text(script ? script : "");
    g->window = window;
    g->message = message;
    HANDLE thread = g->source ? CreateThread(NULL, 0, run, g, 0, NULL) : NULL;
    if (!thread) { free(g->source); free(g); return false; }
    CloseHandle(thread);
    return true;
}
