#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <commdlg.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <wchar.h>

// WinHTTP and Win32 bindings. Only the UI thread creates and releases a session.
typedef uint64_t U;
typedef struct { U id, limit, status, bytes, us, elapsed, error, headers, sent, stamp, phase; } Sample;
extern void bench_worker(U limit, U interval, U user, U last, U pause_ms);
static struct {
    HINTERNET session, connection;
    WCHAR *host, *path, *verb, *headers;
    BYTE *body;
    DWORD size, flags, timeout;
    bool fresh;
    LONG next, last, workers, cancelled;
    U limit, interval, start, frequency;
    U duration, next_check, pause_ms;
    HANDLE monitor;
    Sample rows[1000];
    unsigned head, tail;
} run;
static SRWLOCK lock = SRWLOCK_INIT;
static WCHAR token[8192];
static const WCHAR settings_key[] = L"Software\\API Bench";

// A current-user DPAPI record. Only the URL, schedule and timing samples are saved.
typedef struct {
    char url[2048];
    U method, seconds, timeout, count;
    Sample recent[240];
} Monitor;
static Monitor saved;

static U unix_ms(void) {
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    return (((U)now.dwHighDateTime << 32) | now.dwLowDateTime) / 10000 - 11644473600000ULL;
}

static bool persist_monitor(void) {
    DATA_BLOB plain = {sizeof saved,(BYTE *)&saved}, sealed = {0};
    if (!CryptProtectData(&plain,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&sealed)) return false;
    LONG rc = RegSetKeyValueW(HKEY_CURRENT_USER,settings_key,L"MonitorV1",REG_BINARY,sealed.pbData,sealed.cbData);
    LocalFree(sealed.pbData);
    return rc == ERROR_SUCCESS;
}

U bench_restore(char *url, size_t size, U *method, U *period, U *timeout) {
    if (wcsstr(GetCommandLineW(), L"--headless-render")) return 0;
    BYTE buf[sizeof saved + 4096];
    DWORD length = sizeof buf;
    if (RegGetValueW(HKEY_CURRENT_USER,settings_key,L"MonitorV1",RRF_RT_REG_BINARY,NULL,buf,&length)) return 0;
    DATA_BLOB sealed = {length,buf}, plain = {0};
    if (!CryptUnprotectData(&sealed,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&plain)) return 0;
    bool valid = plain.cbData == sizeof saved;
    if (valid) memcpy(&saved,plain.pbData,sizeof saved);
    LocalFree(plain.pbData);
    size_t n = strnlen(saved.url,sizeof saved.url);
    if (!valid || !n || n >= sizeof saved.url || n > size || saved.count > 240 ||
        !saved.timeout || saved.timeout > 120 || saved.seconds < 5 || saved.seconds > 3600 ||
        (saved.method != 0 && saved.method != 5)) return 0;
    memcpy(url,saved.url,n);
    *method=saved.method; *period=saved.seconds; *timeout=saved.timeout;
    return n;
}

bool bench_monitor(const char *url,size_t n,U method,U period,U timeout,bool resume) {
    if (n >= sizeof saved.url || period < 5 || period > 3600 || (method != 0 && method != 5)) return false;
    run.monitor = CreateMutexW(NULL,FALSE,L"Local\\APIBench.Monitor.V1");
    if (!run.monitor || GetLastError()==ERROR_ALREADY_EXISTS) return false;
    if (!resume) {
        memset(&saved,0,sizeof saved);
        memcpy(saved.url,url,n);
        saved.method=method; saved.seconds=period; saved.timeout=timeout;
        if (!persist_monitor()) return false;
    }
    memcpy(run.rows,saved.recent,saved.count*sizeof(Sample));
    run.tail=(unsigned)saved.count;
    if (saved.count) {
        U last = saved.recent[saved.count-1].stamp, now = unix_ms();
        if (now >= last && now-last < period*1000)
            run.next_check = (period*1000-(now-last))*1000;
    }
    return true;
}

bool bench_forget(void) {
    AcquireSRWLockExclusive(&lock);
    LONG rc = RegDeleteKeyValueW(HKEY_CURRENT_USER,settings_key,L"MonitorV1");
    ReleaseSRWLockExclusive(&lock);
    return rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND;
}



static WCHAR *wide(const char *s, size_t n) {
    if (n > 1048576 || (n && memchr(s, 0, n))) return NULL;
    WCHAR *out = calloc(n + 1, sizeof(WCHAR));
    if (out && n && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, (int)n, out, (int)n)) {
        free(out);
        return NULL;
    }
    return out;
}

void bench_clear_token(void) { SecureZeroMemory(token, sizeof token); }
bool bench_token(void) {
    bench_clear_token();
    if (!OpenClipboard(NULL)) return false;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *p = h ? GlobalLock(h) : NULL;
    if (p) {
        size_t len = wcsnlen(p, GlobalSize(h)/2);
        if (len && len < 8192 && len < GlobalSize(h)/2 && wcscspn(p,L" \r\n\t") == len)
            memcpy(token, p, len * 2);
        GlobalUnlock(h);
    }
    CloseClipboard();
    return token[0] != 0;
}

bool bench_idle(void) { return InterlockedCompareExchange(&run.workers,0,0) == 0; }
void bench_stop(void) { InterlockedExchange(&run.cancelled, 1); }
void bench_close(void) {
    if (!bench_idle()) return;
    if (run.monitor) CloseHandle(run.monitor);
    if (run.connection) WinHttpCloseHandle(run.connection);
    if (run.session) WinHttpCloseHandle(run.session);
    if (run.headers) SecureZeroMemory(run.headers, wcslen(run.headers)*2);
    free(run.headers); free(run.host); free(run.verb); free(run.path); free(run.body);
    memset(&run, 0, sizeof run);
}

static bool make_headers(WCHAR *text) {
    static const WCHAR *reserved[] = {L"host",L"origin",L"connection",L"content-length",L"transfer-encoding",L"upgrade",L"expect"};
    WCHAR *names[128], *ctx = NULL;
    int n = 0;
    run.headers = calloc(wcslen(text)*2 + 8300, sizeof(WCHAR));
    if (!run.headers) return false;
    for (WCHAR *p = wcstok_s(text,L"\n",&ctx); p; p = wcstok_s(NULL,L"\n",&ctx)) {
        size_t len = wcslen(p);
        if (len && p[len-1] == '\r') p[--len] = 0;
        if (!len) continue;
        WCHAR *colon = wcschr(p, ':');
        if (!colon || colon == p || n == 128 || wcschr(p,'\r')) return false;
        *colon = 0;
        if (wcsspn(p,L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!#$%&'*+-.^_`|~") != wcslen(p)) return false;
        for (int i=0; i<7; ++i) if (!_wcsicmp(p,reserved[i])) return false;
        for (int i=0; i<n; ++i) if (!_wcsicmp(p,names[i])) return false;
        if (token[0] && !_wcsicmp(p,L"authorization")) return false;
        names[n++] = p;
        wcscat(run.headers,p); wcscat(run.headers,L":"); wcscat(run.headers,colon+1); wcscat(run.headers,L"\r\n");
    }
    if (token[0]) {
        wcscat(run.headers,L"Authorization: Bearer "); wcscat(run.headers,token); wcscat(run.headers,L"\r\n");
    }
    return true;
}

U bench_open(const char *url,size_t n,const char *method,size_t m,const char *headers,size_t h,
             const char *body,size_t b,U seconds,bool fresh) {
    if (!bench_idle() || b > 1048576 || !seconds || seconds > 120) return 3;
    bench_close();
    WCHAR *input = wide(url,n), *fields = wide(headers,h);

    U error = 1;
    if (!input || !fields || wcspbrk(input,L"\r\n#\\ ")) goto done;

    URL_COMPONENTS u = {.dwStructSize=sizeof u, .dwHostNameLength=(DWORD)-1, .dwUrlPathLength=(DWORD)-1,
        .dwUserNameLength=(DWORD)-1,.dwPasswordLength=(DWORD)-1,.dwExtraInfoLength=(DWORD)-1};
    if (!WinHttpCrackUrl(input,0,0,&u) || !u.dwHostNameLength || u.dwUserNameLength || u.dwPasswordLength ||
        (u.nScheme != INTERNET_SCHEME_HTTP && u.nScheme != INTERNET_SCHEME_HTTPS)) goto done;
    error = 2;
    if (!make_headers(fields)) goto done;
    error = 3;
    run.host = calloc(u.dwHostNameLength+1,2);
    run.path = calloc(wcslen(input)+2,2);
    run.verb = wide(method,m);
    run.body = malloc(b+1);
    if (!run.host || !run.path || !run.verb || !run.body) goto done;
    wmemcpy(run.host,u.lpszHostName,u.dwHostNameLength);
    if (u.dwUrlPathLength) wcsncat(run.path,u.lpszUrlPath,u.dwUrlPathLength); else wcscpy(run.path,L"/");
    if (u.dwExtraInfoLength) wcsncat(run.path,u.lpszExtraInfo,u.dwExtraInfoLength);
    run.flags = u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    run.timeout = (DWORD)seconds * 1000;
    run.fresh = fresh;
    if (b) memcpy(run.body,body,b);
    run.size = (DWORD)b;
    run.session = WinHttpOpen(L"API Bench/1.0",WINHTTP_ACCESS_TYPE_NO_PROXY,NULL,NULL,0);
    if (!run.session) goto done;
    DWORD cap = 20;
    WinHttpSetOption(run.session,WINHTTP_OPTION_MAX_CONNS_PER_SERVER,&cap,sizeof cap);
    run.connection = WinHttpConnect(run.session,run.host,u.nPort,0);
    if (!run.connection) goto done;
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    run.frequency = f.QuadPart; run.start = t.QuadPart;
    error = 0;
done:
    free(input); free(fields);
    if (error) bench_close();
    return error;
}

U bench_clock(void) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    U ticks = now.QuadPart - run.start;
    return ticks / run.frequency * 1000000 + ticks % run.frequency * 1000000 / run.frequency;
}
bool bench_wait(U until) {
    while (!InterlockedCompareExchange(&run.cancelled,0,0)) {
        U now = bench_clock();
        if (run.duration && now >= run.duration) return false;
        if (now >= until) {
            if (!run.interval) return true;
            // A delayed worker cannot spend missed pacing slots in a burst.
            AcquireSRWLockExclusive(&lock);
            now = bench_clock();
            until = run.next_check;
            if (now >= until) run.next_check = now + run.interval;
            ReleaseSRWLockExclusive(&lock);
            if (now >= until) return (!run.duration || now < run.duration) &&
                !InterlockedCompareExchange(&run.cancelled,0,0);
        }
        Sleep((DWORD)min(run.monitor ? 250 : 10, 1+(until-now)/1000));
    }
    return false;
}
U bench_take(void) {
    if (run.monitor) {
        if (!bench_wait(run.next_check)) return 0;
        run.next_check = bench_clock() + saved.seconds * 1000000;
        return saved.count ? saved.recent[saved.count-1].id + 1 : 1;
    }
    LONG n = InterlockedIncrement(&run.next);
    return n > run.last || InterlockedCompareExchange(&run.cancelled,0,0) ? 0 : n;
}

void bench_fetch(Sample *s) {
    U started = bench_clock(), deadline = started + run.timeout * 1000ULL;
    s->sent = run.size;
    HINTERNET req = WinHttpOpenRequest(run.connection,run.verb,run.path,NULL,NULL,NULL,run.flags);
    if (!req) { s->error = GetLastError(); return; }
    DWORD flags = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION |
        (run.fresh ? WINHTTP_DISABLE_KEEP_ALIVE : 0);
    DWORD status = 0, size = sizeof status, count;
    BYTE buf[16384];
    if (!WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&flags,sizeof flags) ||
        !WinHttpSetTimeouts(req,run.timeout,run.timeout,run.timeout,run.timeout) ||
        !WinHttpSendRequest(req,run.headers,(DWORD)-1,run.body,run.size,run.size,0) ||
        !WinHttpReceiveResponse(req,NULL) ||
        !WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&size,NULL)) {
        s->error = GetLastError();
    } else {
        s->headers = bench_clock() - started;
        for (;;) {
            if (InterlockedCompareExchange(&run.cancelled,0,0)) { s->error = ERROR_CANCELLED; break; }
            if (!WinHttpReadData(req,buf,sizeof buf,&count)) { s->error = GetLastError(); break; }
            if (!count) { s->status = status; break; }
            s->bytes += count;
            if (bench_clock() >= deadline) break;
        }
    }
    if (bench_clock() >= deadline) { s->error = ERROR_WINHTTP_TIMEOUT; s->status = 0; }
    WinHttpCloseHandle(req);
}
void bench_emit(const Sample *s) {
    Sample value = *s;
    value.stamp = unix_ms();
    AcquireSRWLockExclusive(&lock);
    if (run.monitor && !InterlockedCompareExchange(&run.cancelled,0,0)) {
        if (saved.count == 240) {
            memmove(saved.recent,saved.recent+1,239*sizeof(Sample));
            saved.count--;
        }
        saved.recent[saved.count++] = value;
        if (!persist_monitor()) bench_stop();
        if (run.tail == 1000) {
            memmove(run.rows,run.rows+760,240*sizeof(Sample));
            run.head = run.head > 760 ? run.head-760 : 0;
            run.tail = 240;
        }
    }
    if (run.tail < 1000 && s->error != ERROR_CANCELLED) run.rows[run.tail++] = value;
    ReleaseSRWLockExclusive(&lock);
}
bool bench_read(Sample *s) {
    AcquireSRWLockExclusive(&lock);
    bool ready = run.head < run.tail;
    if (ready) *s = run.rows[run.head++];
    ReleaseSRWLockExclusive(&lock);
    return ready;
}
static DWORD WINAPI worker(void *user) {
    bench_worker(run.limit,run.interval,(U)(uintptr_t)user,run.last,run.pause_ms);
    InterlockedDecrement(&run.workers);
    return 0;
}
bool bench_launch(U first,U last,U limit,U interval,U payload,U duration,U pause_ms) {
    if (!bench_idle() || !limit || limit > 20 || first > last || last > 1000) return false;
    if (pause_ms && (pause_ms < 250 || pause_ms > 60000 || first != 1 || limit < 2 ||
        last < limit || interval || duration || payload || run.monitor)) return false;
    run.pause_ms = pause_ms;
    if (payload) {
        if (payload > 1048576) return false;
        BYTE *data = realloc(run.body,(size_t)payload);
        if (!data) return false;
        run.body=data; run.size=(DWORD)payload;
        memset(data,'x',run.size);
    }
    run.duration = duration*1000000;
    run.limit = limit; run.interval = interval; run.next = (LONG)first-1; run.last = (LONG)last;
    for (U i=0; i<limit && i<=last-first; ++i) {
        InterlockedIncrement(&run.workers);
        HANDLE h = CreateThread(NULL,0,worker,(void *)(uintptr_t)(i+1),0,NULL);
        if (!h) {
            InterlockedDecrement(&run.workers);
            if (pause_ms) bench_stop();
            return i != 0;
        }
        CloseHandle(h);
    }
    return true;
}

U bench_save(const char *csv,size_t n) {
    WCHAR path[32768] = L"api-bench.csv";
    OPENFILENAMEW d = {.lStructSize=sizeof d, .hwndOwner=GetActiveWindow(), .lpstrFile=path,
        .nMaxFile=32768, .lpstrFilter=L"CSV files\0*.csv\0\0", .lpstrDefExt=L"csv",
        .Flags=OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR};
    if (!GetSaveFileNameW(&d)) return CommDlgExtendedError() ? 2 : 0;
    WCHAR tmp[32768];
    if (swprintf(tmp,32768,L"%ls.%lu.tmp",path,GetCurrentProcessId()) < 0) return 2;
    HANDLE file = CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file == INVALID_HANDLE_VALUE) return 2;
    DWORD wrote;
    bool ok = WriteFile(file,csv,(DWORD)n,&wrote,NULL) && wrote == n && FlushFileBuffers(file);
    CloseHandle(file);
    if (ok && MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
    DeleteFileW(tmp);
    return 2;
}

U bench_font(char *out,size_t size) {
    WCHAR path[2048];
    DWORD n = GetModuleFileNameW(NULL,path,2048);
    if (!n || n >= 2000) return 0;
    WCHAR *sep = wcsrchr(path,L'\\');
    if (!sep) return 0;
    wcscpy(sep+1,L"BricolageGrotesque.ttf");
    return WideCharToMultiByte(CP_UTF8,0,path,-1,out,(int)size,NULL,NULL);
}

// Use Blood's native hit testing so Windows still owns Snap, resize and caption actions.
extern HWND blood_win_hwnd_for_host(U host);
extern uint32_t blood_win_set_titlebar(HWND hwnd, float height, uint32_t flags,
                                      const float *client_rects, uint32_t count);
extern U blood_ui_set_theme(U host, U light);

void bench_titlebar(U host) {
    HWND hwnd = blood_win_hwnd_for_host(host);
    if (!hwnd) return;
    blood_win_set_titlebar(hwnd, 36, 2 /* system menu on the logo */, NULL, 0);
}

// Keep the visible UI alive while the same NSIS package runs its silent section.
static HANDLE setup_process;
U bench_setup(char *path, size_t size, bool *shortcut) {
    int argc = 0;
    WCHAR **args = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!args) return 0;
    int len = 0;
    if (argc >= 4 && !wcscmp(args[1],L"--setup")) {
        *shortcut = argc >= 4 && !wcscmp(args[3],L"1");
        len = WideCharToMultiByte(CP_UTF8,0,args[2],-1,path,(int)size,NULL,NULL);
    }
    LocalFree(args);
    return len;
}

// 0 = working, 1 = completed, 2 = failed. Polling never starts another install.
U bench_install(bool begin, bool shortcut) {
    if (begin && !setup_process) {
        int argc = 0;
        WCHAR **args = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!args) return 2;
        BOOL ok = FALSE;
        if (argc == 5 && !wcscmp(args[1],L"--setup") && !wcschr(args[4],L'"') &&
            !wcschr(args[2],L'"') && !wcsstr(GetCommandLineW(),L"--headless-render")) {
            WCHAR command[32768];
            STARTUPINFOW si = {.cb=sizeof si};
            PROCESS_INFORMATION pi = {0};
            // NSIS requires /D to be the last argument, without quotation marks.
            if (swprintf(command,32768,L"\"%ls\" /S /DESKTOP=%u /D=%ls",args[4],shortcut?1u:0u,args[2]) > 0)
                ok = CreateProcessW(args[4],command,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
            if (ok) {
                CloseHandle(pi.hThread);
                setup_process = pi.hProcess;
            }
        }
        LocalFree(args);
        if (!ok) return 2;
    }
    if (!setup_process) return 2;
    if (WaitForSingleObject(setup_process,0) == WAIT_TIMEOUT) return 0;
    DWORD code = 1;
    BOOL done = GetExitCodeProcess(setup_process,&code);
    CloseHandle(setup_process);
    setup_process = NULL;
    return done && !code ? 1 : 2;
}

bool bench_logo(BYTE *out, size_t size) {
    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(10));
    if (!resource || SizeofResource(NULL, resource) != size) return false;
    const void *rgba = LockResource(LoadResource(NULL, resource));
    if (!rgba) return false;
    memcpy(out, rgba, size);
    return true;
}

bool bench_light(void) {
    DWORD value = 0, size = sizeof value;
    return RegGetValueW(HKEY_CURRENT_USER, settings_key, L"Light", RRF_RT_REG_DWORD,
                        NULL, &value, &size) == ERROR_SUCCESS && value == 1;
}

bool bench_theme(U host, bool light) {
    if (!host) return true; // Headless UI tests have no user settings.
    blood_ui_set_theme(host, light);
    DWORD value = light;
    return RegSetKeyValueW(HKEY_CURRENT_USER, settings_key, L"Light", REG_DWORD,
                           &value, sizeof value) == ERROR_SUCCESS;
}
