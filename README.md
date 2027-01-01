<p align="center">
  <img src="docs/plane.svg" width="88" height="88" alt="API Bench paper plane">
</p>
<h1 align="center">API Bench</h1>
<p align="center">Benchmark HTTP APIs, inspect slow requests and monitor an endpoint from Windows.</p>
<p align="center">
  <a href="https://github.com/SayanNnd/api-bench/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/SayanNnd/api-bench?label=release&amp;color=c7a2e0"></a>
  <a href="https://github.com/SayanNnd/api-bench/actions/workflows/windows.yml"><img alt="Windows build" src="https://github.com/SayanNnd/api-bench/actions/workflows/windows.yml/badge.svg?branch=main"></a>
  <a href="https://github.com/SayanNnd/api-bench/releases/latest/download/API-Bench-Setup.exe"><img alt="Download for Windows x64" src="https://img.shields.io/badge/Windows-x64-efad79?logo=windows&amp;logoColor=white"></a>
</p>
<p align="center">
  <a href="https://github.com/SayanNnd/api-bench/releases/latest/download/API-Bench-Setup.exe"><strong>Download installer</strong></a> ·
  <a href="#first-run">First run</a> ·
  <a href="#swarm">SWARM</a> ·
  <a href="#monitoring">Monitoring</a> ·
  <a href="#architecture">Architecture</a>
</p>

![Benchmark results showing a pinned request, time to headers, body download time and HTTP status counts](docs/dashboard.png)

API Bench runs on your own Windows machine. Send a single request, increase concurrency in stages or compare two runs against the same endpoint. Every point in the latency trace represents a completed attempt. Select one to see how long the server took to return headers and how much time remained before the body finished downloading.

*Screenshots use synthetic measurements. SWARM, performance targets and slowest-first sorting are available in this source tree after v1.0.0.*

## First run

1. Install [API Bench for Windows x64](https://github.com/SayanNnd/api-bench/releases/latest). Windows 10 or 11 and Direct3D 12 are required. The installer is unsigned. You can verify your download against the release’s `SHA256SUMS`.
2. Choose **Fixed concurrency** and **GET**. Enter an endpoint you have permission to test. Start with **1 request** and **1** for concurrency.
3. Check the status and response size. Increase the request count to establish a baseline, then change one setting and run again.
4. Open **History** to revisit a run or **Export CSV** to keep individual measurements.

For authenticated requests, open **Auth, headers & body**. Paste a bearer token or add one header per row. Editable templates cover JSON, GraphQL and SQL over HTTP. Editing the URL clears a pasted token. Review manually entered headers before changing hosts. POST, PUT, PATCH and DELETE require confirmation.

## Choose a benchmark

| Question | Mode | How it works |
| --- | --- | --- |
| What is normal latency? | Fixed concurrency | Keep a chosen number of requests in flight. |
| Where does latency start climbing? | Ramp up | Increase concurrency from one worker to the chosen limit in up to four stages. |
| Can the endpoint sustain a steady rate? | Paced requests | Cap request starts at 1–100 per second. Actual throughput can be lower. |
| How much does connection reuse help? | Fresh connections | Disable keep-alive and compare with a fixed run. |
| Does the first request skew the result? | Repeat trials | Exclude warm-up attempts from metrics, then split the remaining budget across 2–10 trials. |
| Does the endpoint recover after a spike? | Burst & recovery | Compare a single worker before and after a full-concurrency burst. |
| How does request size affect performance? | Payload scaling | Send generated text bodies at three sizes from 1 byte to 1 MiB using POST, PUT or PATCH. |
| Does performance drift over time? | Soak test | Limit starts by rate, duration and total count. Compare four time windows. |
| What do users experience between actions? | [SWARM](#swarm) | Give each virtual user a share of the request budget and a pause after each response. |

The limit is **1,000 total attempts** across all stages, including warm-ups. Concurrency is capped at 20. WinHTTP applies the configured 1–120 second timeout per operation. API Bench also marks requests that exceed the overall deadline as timed out. **Stop** cancels queued work. In-flight calls may take until their timeout to return.

## SWARM

Choose **SWARM**, select GET or HEAD and set **Requests**, **Users** and **Pause (ms)**. Review the destination and total before pressing **Start SWARM**.

With **40 requests**, **4 users** and a **500 ms pause**, each user sends 10 requests. Each waits for its own response before starting its pause. A slow user therefore sends fewer requests per second. The other users continue independently.

- Choose 2–20 users and a pause of 250–60,000 ms. Each user must have at least one request.
- Requests are assigned round-robin. For 11 requests and 4 users, the split is 3, 3, 3 and 2.
- All users run on one machine and share the endpoint, credentials and WinHTTP connection pool. Cookies are disabled.
- **Virtual users** shows each user’s p95, success rate and HTTP 429 count. The chart inspector and CSV identify the user for each request.

<details>
<summary>View SWARM results by user</summary>

![SWARM results showing per-user latency, success and rate limiting](docs/swarm.png)

</details>

## Read the results

**Latency** includes the request and response body. **p95** is the nearest-rank 95th percentile of measured attempts, including failures. **Throughput** counts completed attempts per second. **Success** counts HTTP 2xx responses. Redirects are recorded without following them.

| Action | What you see |
| --- | --- |
| Select a metric card | Running average, p95, throughput or success rate. |
| Select Headers, Body, Bytes or Status | Per-request timings, response size or status code. Zero status means no HTTP response. |
| Hover, then click a point | Preview a completion and pin it. Use ← and → to step through requests. Escape releases the pin. |
| Select a latency bin or status row | The share of completions in that group over the run. |
| Select Full range | Restore outliers marked by chevrons in a zoomed chart. The distribution always covers the full range. |
| Open Request log | Filter failures, isolate attempts at or above p95 or sort slowest first. |

The horizontal axis follows **completion order**. With concurrent work, request 12 can finish before request 9. Pin a point to see its original ID. Time to headers includes connection setup and request transmission. Body time includes the remaining processing after headers arrive.

**Compare** uses the most recent completed run with the same method, URL without query and load settings. Check headers, query and body separately. Stopped runs and monitors are excluded.

### Performance targets

In **Settings**, enter a maximum p95 in milliseconds, a minimum success percentage or both. These optional whole-number targets apply to the current session. Changing them rechecks existing results without sending traffic.

A 150 ms p95 target can pass even if several requests took longer. Select **Over 150 ms** in the request log to find those attempts. Sorting preserves the chart selection and original CSV order.

## Monitoring

Select **Monitor** to check one GET or HEAD endpoint every 5–3,600 seconds. Review the URL and choose **Save and monitor**. The latest status, consecutive failures and recent success rate appear alongside the latency chart.

![Monitor showing a sequence of HTTP 429 responses and the change in success rate](docs/monitor.png)

Checks continue while minimized and never overlap. Closing the app pauses them. Reopening resumes the saved schedule without replaying missed checks. **Stop monitoring** clears the saved schedule and checks, and frees the runner for a benchmark.

### What stays on disk

| Data | Retention |
| --- | --- |
| Benchmark history | Last 20 runs in memory. Closing the app clears them. History omits query strings, headers, tokens and bodies. |
| Monitor | URL, schedule and latest 240 checks encrypted for the current Windows account using DPAPI under `HKCU\Software\API Bench\MonitorV1`. Use a URL without secrets. Queries, credentials, custom headers and bodies are excluded. |
| CSV | Written only when you export. Includes warm-up flags, timings, byte counts, HTTP and Windows errors, timestamps and phase or virtual user. The URL is omitted. |
| Theme | Dark or light preference saved for the Windows account. |

## Architecture

[Blood](https://github.com/anomalyco/blood) owns the desktop interface, scheduling and metrics. A small C adapter connects the app to Windows. Network calls run on worker threads so the interface can redraw, inspect samples and accept cancellation while a run is active.

```mermaid
flowchart LR
    UI["Blood UI"] -->|Run or stop| R["Scheduler"]
    R -->|Request budget| W["Windows workers"]
    W --> H["WinHTTP"]
    H <-->|HTTP or HTTPS| API["Target API"]
    W -->|Completed samples| Q["Locked queue"]
    Q -->|UI tick| S["Run history"]
    S --> M["Metrics and charts"]
    M --> UI
    S -->|Export| CSV["CSV file"]
    W -->|Monitor only| D["DPAPI and registry"]
    D -->|Resume| R
```

| Source | Responsibility |
| --- | --- |
| [bench.blood](native/bench.blood) · [view.blood](native/view.blood) | Window lifecycle, user actions, request editor, settings and history. |
| [runner.blood](native/runner.blood) | Validation, worker dispatch, stage budgets, sample collection and CSV encoding. |
| [windows.c](native/windows.c) | WinHTTP transport, worker threads, timing, synchronization, encrypted storage and Windows dialogs. |
| [charts.blood](native/charts.blood) · [series.blood](native/series.blood) · [plot.blood](native/plot.blood) | Percentiles, comparisons, per-point series, rendering and inspection. |
| [installer.blood](native/installer.blood) · [setup.nsi](native/setup.nsi) | Setup interface, per-user installation, shortcuts and uninstall. |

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
