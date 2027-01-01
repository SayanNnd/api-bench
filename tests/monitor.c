// Exercise the real DPAPI record and worker queue without network or registry I/O.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
static BYTE record[32768];
static DWORD length;

static LONG store(const void *data, DWORD n) {
    assert(n <= sizeof record);
    memcpy(record,data,n);
    length = n;
    return ERROR_SUCCESS;
}
static LONG load(void *data,DWORD *n) {
    if (!length) return ERROR_FILE_NOT_FOUND;
    assert(length <= *n);
    memcpy(data,record,length);
    *n = length;
    return ERROR_SUCCESS;
}

#define RegSetKeyValueW(root,key,name,type,data,n) store(data,n)
#define RegGetValueW(root,key,name,flags,type,data,n) load(data,n)
#define RegDeleteKeyValueW(root,key,name) (length=0,ERROR_SUCCESS)
#define CreateMutexW(a,b,name) CreateMutexW(a,b,L"Local\\APIBench.Tests.Monitor")
#include "../native/windows.c"

static LONG seen[4];
void bench_worker(U limit,U interval,U user,U last,U pause_ms) {
    assert(limit==4 && !interval && user>=1 && user<=limit && last==11 && pause_ms==250);
    InterlockedIncrement(&seen[user-1]);
}
HWND blood_win_hwnd_for_host(U host) { return NULL; }
uint32_t blood_win_set_titlebar(HWND hwnd,float height,uint32_t flags,const float *rects,uint32_t count) { return 0; }
U blood_ui_set_theme(U host,U light) { return 0; }

int main(int argc, char **argv) {
    // Stand in for the silent installer. No setup files or shortcuts are written.
    if (argc > 1 && !strcmp(argv[1],"/S")) {
        return argc == 5 && !strcmp(argv[2],"/DESKTOP=1") &&
            !strcmp(argv[3],"/D=Test") && !strcmp(argv[4],"Directory") ? 0 : 1;
    }
    if (argc == 5 && !strcmp(argv[1],"--setup")) {
        char path[64];
        bool shortcut = false;
        assert(bench_setup(path,sizeof path,&shortcut) && !strcmp(path,"Test Directory"));
        U status = bench_install(true,shortcut);
        while (!status) { Sleep(10); status = bench_install(false,shortcut); }
        assert(status == (shortcut ? 1 : 2));
        assert(bench_install(false,shortcut) == 2);
        puts("Installer handoff and exit status passed.");
        return 0;
    }
    const char url[] = "https://example.invalid/health";
    assert(bench_monitor(url,strlen(url),5,30,10,false));
    for (U i=1;i<=1001;i++) {
        Sample row = {.id=i,.status=200,.us=13575};
        bench_emit(&row);
    }
    assert(saved.count==240 && saved.recent[0].id==762);
    bench_close();
    memset(&saved,0,sizeof saved);
    char dest[2048] = {0};
    U method,period,timeout;
    assert(bench_restore(dest,sizeof dest,&method,&period,&timeout)==strlen(url));
    assert(!strcmp(url,dest) && method==5 && period==30 && timeout==10);
    assert(bench_monitor(dest,strlen(dest),method,period,timeout,true));
    assert(run.next_check>0 && run.next_check<=30000000);
    Sample row;
    for (U i=762;i<=1001;i++) {
        assert(bench_read(&row) && row.id==i && row.us==13575 && row.stamp);
    }
    assert(!bench_read(&row));
    bench_stop();
    assert(bench_forget());
    bench_emit(&row);
    assert(!length && !bench_restore(dest,sizeof dest,&method,&period,&timeout));
    bench_close();
    LARGE_INTEGER freq, start;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    run.frequency = freq.QuadPart;
    run.start = start.QuadPart;
    run.interval = 10000;
    assert(bench_wait(0));
    U first = run.next_check;
    assert(bench_wait(0) && run.next_check >= first+run.interval);
    run.duration = bench_clock();
    assert(!bench_wait(0));
    bench_close();
    assert(!bench_launch(1,11,4,0,0,0,249));
    assert(!bench_launch(1,11,4,0,0,0,60001));
    assert(!bench_launch(1,3,4,0,0,0,250));
    assert(bench_launch(1,11,4,0,0,0,250));
    for (int i=0; i<5000 && !bench_idle(); i++) Sleep(1);
    assert(bench_idle());
    for (int i=0; i<4; i++) assert(seen[i]==1);
    puts("SWARM launches exactly one worker per virtual user.");
    puts("Monitor retention, encrypted recovery, resume delay, stop, pacing and soak deadline passed.");
}
