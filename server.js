import http from 'node:http'
import https from 'node:https'
import { readFile } from 'node:fs/promises'

const port = Number(process.env.PORT || 8350)
const methods = ['GET', 'POST', 'PUT', 'PATCH', 'DELETE', 'HEAD', 'OPTIONS']
const types = { html: 'text/html', css: 'text/css', js: 'text/javascript', woff2: 'font/woff2' }

function integer(value, max, label) {
  if (!Number.isInteger(value) || value < 1 || value > max) {
    throw Error(`${label} must be an integer from 1 to ${max}.`)
  }
  return value
}

async function settings(req) {
  const chunks = []
  let size = 0
  for await (const chunk of req) {
    size += chunk.length
    if (size > 1024 * 1024) throw Error('Request configuration exceeds 1 MiB.')
    chunks.push(chunk)
  }
  const input = JSON.parse(Buffer.concat(chunks).toString())
  const url = new URL(input.url)
  if (!['http:', 'https:'].includes(url.protocol) || url.username || url.password || url.hash) {
    throw Error('Use an HTTP or HTTPS URL without credentials or fragments.')
  }
  const { method, body } = input
  if (!methods.includes(method) || typeof body !== 'string' || typeof input.headers !== 'string') {
    throw Error('Invalid request configuration.')
  }
  if (body && ['GET', 'HEAD'].includes(method)) throw Error('GET and HEAD cannot have a body.')
  const headers = Object.create(null)
  for (const line of input.headers.split('\n')) {
    if (!line.trim()) continue
    const colon = line.indexOf(':')
    if (colon < 1) throw Error('Use one Name: value pair per header line.')
    const name = line.slice(0, colon).trim().toLowerCase()
    const value = line.slice(colon + 1).trim()
    if (['host', 'content-length', 'transfer-encoding', 'connection', 'upgrade', 'expect',
      'origin'].includes(name) || name in headers) {
      throw Error(`Reserved or duplicate header: ${name}`)
    }
    try {
      http.validateHeaderName(name)
      http.validateHeaderValue(name, value)
    } catch {
      throw Error('Invalid header name or value.')
    }
    headers[name] = value
  }
  if (body) headers['content-length'] = Buffer.byteLength(body)
  return {
    url, method, headers, body,
    count: integer(input.count, 1000, 'Requests'),
    concurrency: integer(input.concurrency, 20, 'Concurrency'),
    timeout: integer(input.timeout, 120, 'Timeout') * 1000
  }
}

function measure(client, agent, config, signal) {
  const started = performance.now()
  return new Promise(resolve => {
    let bytes = 0
    const finish = (status, error) => {
      clearTimeout(timer)
      resolve({ status, error, bytes, ms: performance.now() - started })
    }
    const { url, method, headers, body, timeout } = config
    const request = client.request(url, { method, headers, agent, signal }, response => {
      response.on('data', chunk => { bytes += chunk.length })
      response.on('end', () => finish(response.statusCode))
      response.on('error', () => finish(0, 'Incomplete response'))
    })
    const timer = setTimeout(() => {
      finish(0, 'Timeout')
      request.destroy()
    }, timeout)
    request.on('error', error => finish(0, error.code || 'Network error'))
    request.end(body)
  })
}

async function benchmark(config, res) {
  const client = config.url.protocol === 'https:' ? https : http
  const agent = new client.Agent({ keepAlive: true })
  const controller = new AbortController()
  res.on('close', () => controller.abort())
  res.writeHead(200, { 'Content-Type': 'application/x-ndjson' })
  res.flushHeaders()
  let next = 0
  const start = performance.now()
  async function worker() {
    while (!controller.signal.aborted && next < config.count) {
      const id = ++next
      const sample = await measure(client, agent, config, controller.signal)
      if (controller.signal.aborted) return
      res.write(JSON.stringify({ id, ...sample, elapsed: performance.now() - start }) + '\n')
    }
  }
  try {
    await Promise.all(Array.from({ length: Math.min(config.count, config.concurrency) }, worker))
    res.end()
  } finally {
    controller.abort()
    agent.destroy()
  }
}

const server = http.createServer(async (req, res) => {
  res.setHeader('Cache-Control', 'no-store')
  res.setHeader('Content-Security-Policy', "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
  const fail = (code, message) => res.writeHead(code, { 'Content-Type': 'text/plain' }).end(message)
  if (![`127.0.0.1:${port}`, `localhost:${port}`].includes(req.headers.host)) {
    return fail(403, 'Open API Bench on localhost.')
  }
  if (req.method === 'POST' && req.url === '/run') {
    if (req.headers.origin !== 'http://' + req.headers.host ||
        req.headers['content-type'] !== 'application/json') return fail(403, 'Use the local dashboard.')
    try {
      await benchmark(await settings(req), res)
    } catch (error) {
      if (res.headersSent) res.destroy()
      else fail(400, error instanceof SyntaxError ? 'Invalid configuration.' : error.message)
    }
    return
  }
  if (req.url === '/ping' && req.method === 'GET') {
    res.writeHead(200, { 'Content-Type': 'application/json' }).end('{"ok":true}')
    return
  }
  const path = req.url === '/' ? '/index.html' : req.url
  if (req.method !== 'GET' || !/^\/(index\.html|style\.css|app\.js|charts\.js|fonts\/[a-z0-9-]+\.woff2)$/.test(path)) {
    return fail(404, 'Not found')
  }
  try {
    const file = await readFile(new URL('.' + path, import.meta.url))
    res.writeHead(200, { 'Content-Type': types[path.split('.').pop()] }).end(file)
  } catch {
    fail(404, 'Not found')
  }
})

server.listen(port, '127.0.0.1', () => console.log(`API Bench http://127.0.0.1:${port}`))
