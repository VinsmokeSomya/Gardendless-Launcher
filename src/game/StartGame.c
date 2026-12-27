/* SPDX-License-Identifier: Apache-2.0 */
#include "StartGame.h"
#include "Json.h"
#include "Settings.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    wchar_t program[MAX_PATH], folder[MAX_PATH];   /* the folder of a quiet game's save; empty: the player's game */
    text_buffer source;          /* our script, as a JSON text */
    hear_message hear;
    HWND window;
    UINT message;
    HANDLE process, to_game, from_game;
    DWORD id;
    int number;                  /* of the last command */
    bool page;                   /* the game's page was there and got the script */
} game;

static volatile LONG g_stop;     /* for the quiet game */

/* -------------------------------------------------------------- talking to the game */

static bool send_command(game *g, const char *session, const char *method, const char *values)
{
    text_buffer t = { 0 };
    text_print(&t, "{\"id\":%d,\"method\":\"%s\"", ++g->number, method);
    if (session) text_print(&t, ",\"sessionId\":\"%s\"", session);
    text_print(&t, ",\"params\":");
    text_add(&t, values, strlen(values));
    text_add(&t, "}", 2);   /* with its zero: that ends a message */
    bool ok = !t.failed;
    for (DWORD done, sent = 0; ok && sent < t.length; sent += done) ok = WriteFile(g->to_game, t.data + sent, (DWORD)t.length - sent, &done, NULL) && done;
    text_free(&t);
    return ok;
}

static void on_message(game *g, const char *text, size_t length)
{
    /* Most messages are of no interest, such as what the game writes to its console. */
    bool told = strstr(text, "\"method\":\"Runtime.bindingCalled\""), page = strstr(text, "\"method\":\"Target.attachedToTarget\"");
    /* A page is empty when it comes, and is sent to its address afterwards. */
    if (!g->page && strstr(text, "\"method\":\"Page.frameNavigated\"") && strstr(text, "renderer/index.html")) {
        g->page = true;
        log_line(L"the game's page is there");
    }
    if (!told && !page) return;
    json *m = json_read(text, length);
    const json *values = json_get(m, "params");
    if (told && !strcmp(json_string(values, "name"), "tellLauncher")) {
        const char *message = json_string(values, "payload");
        g->hear(message, strlen(message));
    }
    if (page) {
        /* Each page and worker of the game waits until we let it go on. The pages get our script first; it looks itself which one it is on.
         * Runtime.enable is what makes tellLauncher() exist before the first script runs. */
        const char *session = json_string(values, "sessionId");
        if (!strcmp(json_string(json_get(values, "targetInfo"), "type"), "page")) {
            text_buffer script = { 0 };
            text_print(&script, "{\"source\":");
            text_add(&script, g->source.data, g->source.length);
            text_add(&script, "}", 1);
            send_command(g, session, "Page.enable", "{}");
            send_command(g, session, "Runtime.enable", "{}");
            send_command(g, session, "Runtime.addBinding", "{\"name\":\"tellLauncher\"}");
            if (!script.failed) send_command(g, session, "Page.addScriptToEvaluateOnNewDocument", script.data);
            text_free(&script);
        }
        send_command(g, session, "Runtime.runIfWaitingForDebugger", "{}");
    }
    json_free(m);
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
            on_message(g, start, (size_t)(end - start));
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
    wchar_t line[MAX_PATH * 2 + 512], data[MAX_PATH] = L"", folder[MAX_PATH];
    STARTUPINFOEXW start = { .StartupInfo.cb = sizeof start };
    PROCESS_INFORMATION made = { 0 };
    SIZE_T size = 0;
    if (!CreatePipe(&theirs[0], &g->to_game, &pass, 1 << 16) || !CreatePipe(&g->from_game, &theirs[1], &pass, 1 << 16)) return false;
    SetHandleInformation(g->to_game, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(g->from_game, HANDLE_FLAG_INHERIT, 0);
    int n = swprintf(line, ARRAYSIZE(line), L"\"%ls\" --remote-debugging-pipe --remote-debugging-io-pipes=%u,%u", g->program,
                     (unsigned)(uintptr_t)theirs[0], (unsigned)(uintptr_t)theirs[1]);
    /* Windows stops drawing a page that nobody sees. The quiet game has to go on. */
    if (*g->folder) swprintf(line + n, ARRAYSIZE(line) - (size_t)n, L" --user-data-dir=\"%ls\" --mute-audio --disable-features=CalculateNativeWinOcclusion"
                             L" --disable-backgrounding-occluded-windows --disable-renderer-backgrounding --disable-background-timer-throttling", g->folder);
    /* The tests give the game a save folder of their own. */
    else if (GetEnvironmentVariableW(L"GARDENDLESS_GAME_DATA", data, MAX_PATH)) swprintf(line + n, ARRAYSIZE(line) - (size_t)n, L" --user-data-dir=\"%ls\"", data);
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

/* The quiet game's windows become clear as glass, before the game shows them for the first time, and go far away. */
static BOOL CALLBACK hide_window(HWND h, LPARAM p)
{
    DWORD id;
    GetWindowThreadProcessId(h, &id);
    if (id != ((game *)p)->id) return TRUE;
    LONG_PTR style = GetWindowLongPtrW(h, GWL_EXSTYLE), glass = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    if ((style & glass) != glass) {
        SetWindowLongPtrW(h, GWL_EXSTYLE, (style | glass) & ~WS_EX_APPWINDOW);
        SetLayeredWindowAttributes(h, 0, 0, LWA_ALPHA);
    }
    RECT r;
    if (IsWindowVisible(h) && GetWindowRect(h, &r) && r.left > -20000) SetWindowPos(h, HWND_BOTTOM, -30000, -30000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    return TRUE;
}

static DWORD WINAPI keep_hidden(void *p)
{
    game g = *(game *)p;
    free(p);
    ULONGLONG begin = GetTickCount64();
    while (WaitForSingleObject(g.process, GetTickCount64() - begin < 15000 ? 4 : 200) == WAIT_TIMEOUT) {
        EnumWindows(hide_window, (LPARAM)&g);
        if (g_stop) TerminateProcess(g.process, 0);
    }
    CloseHandle(g.process);
    return 0;
}

static void watch_window(const game *g)
{
    game *copy = malloc(sizeof *copy);
    if (!copy) return;
    *copy = *g;
    if (!DuplicateHandle(GetCurrentProcess(), g->process, GetCurrentProcess(), &copy->process, 0, FALSE, DUPLICATE_SAME_ACCESS)) { free(copy); return; }
    HANDLE thread = CreateThread(NULL, 0, *g->folder ? keep_hidden : wait_for_window, copy, 0, NULL);
    if (thread) CloseHandle(thread);
    else { CloseHandle(copy->process); free(copy); }
}

static DWORD WINAPI run(void *p)
{
    game *g = p;
    DWORD code = 0;
    /* Once in about thirty tries the game ended by itself right after its start. A second try has always worked. */
    for (int try = 1; try <= 2 && !g->page && !(*g->folder && g_stop); try++) {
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
    PostMessageW(g->window, g->message, g->page || (*g->folder && g_stop) ? GAME_ENDED : GAME_NOT_STARTED, (LPARAM)code);
    text_free(&g->source);
    free(g);
    return 0;
}

static bool start(const wchar_t *program, const wchar_t *folder, const char *script, hear_message hear, HWND window, UINT message)
{
    game *g = calloc(1, sizeof *g);
    if (!g) return false;
    wcsncpy(g->program, program, MAX_PATH - 1);
    wcsncpy(g->folder, folder, MAX_PATH - 1);
    text_quote(&g->source, script);
    g->hear = hear;
    g->window = window;
    g->message = message;
    HANDLE thread = g->source.failed ? NULL : CreateThread(NULL, 0, run, g, 0, NULL);
    if (!thread) { text_free(&g->source); free(g); return false; }
    CloseHandle(thread);
    return true;
}

bool start_game(const wchar_t *program, const char *script, hear_message hear, HWND window, UINT message) { return start(program, L"", script, hear, window, message); }

bool start_quiet_game(const wchar_t *program, const wchar_t *folder, const char *script, hear_message hear, HWND window, UINT message)
{
    g_stop = 0;
    return start(program, folder, script, hear, window, message);
}

void stop_quiet_game(void) { InterlockedExchange(&g_stop, 1); }
