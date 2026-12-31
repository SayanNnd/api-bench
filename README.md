# API Bench

Benchmark HTTP APIs from your machine. Pick an endpoint, set how many requests to send in parallel, and watch latency, throughput, and status codes update as responses arrive.

![API Bench showing a completed run of 50 requests against the built-in local ping endpoint](docs/dashboard.png)

## Quick start

Requires **Node.js 22 or later** and a modern browser. API Bench uses Node’s built-in HTTP clients and serves the dashboard directly. There’s no package installation or build step.

```sh
git clone https://github.com/SayanNnd/api-bench.git
cd api-bench
npm start
```

Open [127.0.0.1:8350](http://127.0.0.1:8350). Choose **Local test · Ping** and click **Run benchmark** to try it with the built-in endpoint. The dashboard starts at zero and fills in as requests finish.

Set the `PORT` environment variable to use a different port. Press Ctrl+C in the terminal to stop the server.

## Benchmark your API

Enter an HTTP or HTTPS URL and choose a method. Start with a custom request or use a template for JSON, GraphQL, or SQL over HTTP. The SQL template sends a JSON body to an HTTP endpoint, so adapt it to your API’s expected format.

Open **Auth, headers & body** to add a bearer token, enter one header per line, or edit the request body. Each attempt sends the same request. For endpoints that change data, check the request count before running.

| Setting | Default | Range |
| --- | ---: | ---: |
| Total requests | 50 | 1–1,000 |
| Concurrent requests | 1 | 1–20 |
| Timeout per request | 10 seconds | 1–120 seconds |

## Read the results

- **Latency** includes connection setup and reading the full response body. The runner reuses connections within a run. The first few requests may take longer.
- **p95 latency** is the time within which at least 95% of measured attempts finished.
- **Throughput** is the number of completed attempts divided by elapsed seconds, including failed attempts.
- **Success rate** is the percentage of attempts that returned HTTP 2xx. Redirects are recorded directly. Timeouts and network errors appear in the request log.

Use **History** to revisit the last 20 runs in the current tab. Reloading clears the history. **Export CSV** saves per-request timings, status codes, errors, and response sizes. Request headers and bodies stay out of history and exports.

## Local runner

The server listens on `127.0.0.1`. Requests originate from the Node.js process on your machine, so you can measure local services and remote APIs without configuring browser CORS on each target.

The bundled fonts are [Figtree](fonts/figtree-LICENSE.txt) and [IBM Plex Mono](fonts/plex-mono-LICENSE.txt), both under the SIL Open Font License.
