# API Bench

A Windows x64 desktop app for measuring HTTP and HTTPS endpoints. Blood drives the interface, benchmark scheduling and metrics. The Windows adapter uses WinHTTP, DirectWrite through Blood UI, and the native Save dialog.

![API Bench inspecting a synthetic benchmark](docs/dashboard.png)

## Run

Open **API Bench Setup.exe**. It installs for the current user and adds a Start menu shortcut. Choose whether to add a desktop shortcut and whether to launch after setup. Uninstall from Windows Settings → Apps. The desktop app requires Windows 10 or 11 with Direct3D 12 support. The build is unsigned.

Open **Settings** below the title bar to change dark mode. Windows saves the theme for your user account. Drag the title or empty header space to move the window. [Preview setup](docs/setup.png).

The [request menus](docs/dropdown.png) open over the form. Use the arrow keys to move between options and Enter to select one. Escape or a click outside the menu closes it without changing the selection.

Enter an endpoint you have permission to measure. Start with one request and concurrency set to one. Pick an HTTP method or an editable JSON, GraphQL or SQL-over-HTTP template. Open **Auth, headers & body** to add a header per row, paste a bearer token from the clipboard or enter a single-line request body. Editing the URL clears the token. Review any manually added credentials before changing targets. POST, PUT, PATCH and DELETE require confirmation.

## Choose a benchmark

| Mode | What it measures |
| --- | --- |
| Fixed concurrency | Keep up to 1–20 requests in flight. Use this for a baseline. |
| Ramp up | Split requests among up to four stages, increasing concurrency from one to the chosen limit. Look for a jump in latency or failures. |
| Paced requests | Limit starts to 1–100 requests per second. Concurrency and Windows scheduling can reduce the achieved rate. |
| Fresh connections | Disable HTTP keep-alive. Compare with fixed concurrency on the same endpoint to estimate connection setup cost. |
| Repeat trials | Exclude the warm-up from metrics and split the remaining budget into 2–10 trials. The CSV marks each warm-up row. |
| Burst & recovery | Compare a single worker before and after a full-concurrency burst. Each phase gets about a third of the request budget. |
| Payload scaling | Send generated text at three sizes from 1 byte to 1 MiB using POST, PUT or PATCH. Each phase shows p95 and request-body bytes per second. |
| Soak test | Set a duration of 1–3,600 seconds, rate and request budget. The first limit reached ends new starts. Results group requests by start time in quarters of the configured duration. |

Benchmarks accept 1–1,000 requests across all stages and a 1–120 second timeout. WinHTTP applies timeouts per operation. API Bench also marks responses over the total deadline as timed out. Stop cancels queued work. An in-flight Windows network call can take until its timeout to return.

## Persistent monitoring

Choose **Monitor** from the mode picker, enter a GET or HEAD endpoint and choose an interval of 5–3,600 seconds. Select **Start monitoring** and review the URL before **Save and monitor**. Use a non-sensitive URL with no secrets in the path. Monitoring excludes query strings, credentials, custom headers and request bodies.

One monitor runs at a time, including while minimized. Checks never overlap. Closing the app pauses checks. Reopening resumes the saved monitor without replaying missed checks. No Windows service or startup task is installed. Start another benchmark after stopping the monitor.

The schedule, URL and last 240 checks are encrypted with Windows DPAPI for your account under `HKCU\Software\API Bench\MonitorV1`. The dashboard shows the latest status, consecutive failures, recent 2xx rate and check times in UTC. Export CSV for full timestamps. **Stop monitoring** removes the persisted schedule and checks. Results remain in session history until cleared or closed.

[Preview monitoring with synthetic checks](docs/monitor.png)

## Read results

Latency covers the request and complete response body. p95 is the nearest-rank 95th percentile across all attempts. Throughput counts completed attempts per second. Success counts HTTP 2xx. The client records redirects without following them.

Select a summary card to graph the running average, p95, throughput or success rate. **Per request** switches to latency, time to headers, body download time, received bytes or HTTP status. A missing HTTP response is plotted at zero. Select a histogram bin or status row to see its cumulative share. Select p99 or Peak for the running value. Monitor statistics cover the retained checks.

Hover to preview a completion. Click or tap to pin it. Moving the pointer previews other samples until you leave the chart, then the pinned selection returns. Use the arrow keys to step between samples and Escape to unpin. The same controls work in **History**. The x-axis shows completion order. Request IDs can differ under concurrency or after warm-up.

When a spike exceeds twice p95 in a series of at least 20 points, the chart can focus on the middle 90% automatically. Chevrons and an off-scale count flag clipped values. Choose **Full range** to include all points. The histogram always covers the full latency range.

**Request log** filters by failed requests or latency at or above p95. **Export CSV** includes all attempts, including warm-ups, with request ID, concurrency limit, HTTP status, Windows error, latency, bytes received, elapsed time, phase, warm-up flag, time to headers, remaining download time, request-body bytes and Unix milliseconds. Header time includes connection setup and sending the request. Download time includes final processing. Elapsed time resets when a monitor resumes.

**Request setup** reopens the current editor. **Compare** appears when an earlier completed run matches the method, URL without query, mode and load settings. It reports p95, throughput and success changes against the most recent match. Check query, body and headers separately. Stopped runs and monitors are excluded.

**History** keeps the last 20 runs in memory until you clear them or exit. History omits query strings, headers, tokens and bodies. CSV excludes the target URL. The operating system clipboard can retain pasted tokens.

## Build and test

Use [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30), LLVM Clang, Visual Studio C++ Build Tools with the Windows SDK and x64 redistributable files, and NSIS 3. Blood's Windows support is experimental. The native dependency revisions are pinned in [package.lock](native/package.lock).

With blood.exe and makensis.exe on PATH, run the following from PowerShell.

```powershell
./build.ps1
```

The script runs the native tests, compiles for baseline x64 and writes **dist/API Bench Setup.exe**. For custom tool locations, pass absolute paths using -Blood, -MakeNSIS and -Runtime. For tests alone, run `blood test` from the native directory. The tests exercise input checks, scheduling, statistics and chart interaction in an offscreen UI scene. They do not send network requests.

[Layout tests](native/layout_tests.blood) check dropdown placement, keyboard and pointer input, form spacing at responsive breakpoints, dashboard gutters and installer actions with long paths.

Run the additional Windows persistence test from the project root after creating `dist`. It uses Windows encryption with an in-memory substitute for registry I/O.

```powershell
clang -std=c11 -D_CRT_SECURE_NO_WARNINGS tests/monitor.c -o dist/monitor-test.exe -lwinhttp -lcomdlg32 -ladvapi32 -lshell32 -lcrypt32 -luser32
./dist/monitor-test.exe
./dist/monitor-test.exe --setup 'Test Directory' 1 "$PWD/dist/monitor-test.exe"
./dist/monitor-test.exe --setup 'Test Directory' 0 "$PWD/dist/monitor-test.exe"
```

## Windows CI and releases

The [Windows workflow](.github/workflows/windows.yml) runs on pull requests, updates to main, manual dispatch and version tags. It verifies the compiler download, runs the native and Windows tests, builds the installer and checks silent install and uninstall on a disposable Windows runner. Download the installer and SHA256SUMS from the workflow artifacts. A pushed tag matching `v*` publishes those same files to GitHub Releases after the checks pass. Only the release job has write access.

[Benchmark roadmap](docs/ROADMAP.md) · [Blood license](native/assets/Blood-LICENSE.txt) · [Bricolage Grotesque license](native/assets/OFL.txt)
