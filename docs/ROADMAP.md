# API benchmark roadmap

All six benchmarks from the original plan are available alongside fixed concurrency, ramp-up, pacing and fresh connections. Monitoring has a separate schedule and requires explicit confirmation.

| Available now | What to look for |
| --- | --- |
| Warm-up and repeat trials | Compare measured trials after excluding startup requests. Warm-ups still count against the total. |
| Response time by phase | Inspect any sample to distinguish waiting for headers from downloading the body. |
| Burst and recovery | Compare p95, HTTP 429s and the success rate before, during and after peak concurrency. |
| Payload scaling | Compare p95 and upload bytes per second at three configured body sizes. |
| Soak test | Compare time windows for rising latency or failure rates. Duration, rate and request caps all apply. |
| Baseline comparison | Check absolute and relative changes across matching completed runs. Check differences in request body, headers and query manually. |
| Persistent monitoring | Track recent availability and latency. Minimize to continue, reopen to resume, stop to delete saved state. |

## Next validation work

The automated suite uses synthetic samples, offscreen UI input and isolated storage. Before wider distribution, run the following checks on a Windows test machine with an authorized remote staging API.

1. Compare time to headers and download duration with independently delayed responses. Check received byte counts against the server.
2. Verify the sum of warm-up and measured requests against server logs for uneven trial sizes. Confirm generated body sizes and 429 recovery across phases.
3. Run a full soak while minimized. Check start times against both caps and verify that Stop prevents further dispatch.
4. Close and reopen an active monitor, verify one schedule survives, then stop and relaunch to confirm no requests occur.
5. Exercise setup, upgrade and uninstall, Windows Snap, touch and mixed-DPI monitors. Sign the release before broad distribution.

## Candidate benchmarks

| Experiment | Decision it supports | Acceptance criteria |
| --- | --- | --- |
| Cache validation | Does conditional GET reduce bandwidth? | Compare ordinary GET with If-None-Match on the same resource. Report 304 separately and show bytes saved. |
| Regional endpoint comparison | Which deployment gives this client lower tail latency? | Alternate two explicitly approved endpoints under a shared budget. Separate per-host credentials and compare p50, p95 and errors. |
| Streaming responses | Is slow delivery caused by startup or pauses between chunks? | Measure first body byte, maximum chunk gap and full duration, with bounded memory and an explicit byte cap. |

Keep requests opt-in. Never increase the confirmed budget or retry writes automatically.
