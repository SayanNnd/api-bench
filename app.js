import { draw, stats } from './charts.js'

const $ = selector => document.querySelector(selector)
const config = $('#config')
const method = $('#method')
const url = $('#url')
const preset = $('#preset')
const key = $('#key')
const body = $('#body')
const headers = $('#headers')
const ping = location.origin + '/ping'
const postBodies = {
  post: '{}',
  graphql: '{"query":"query { __typename }"}',
  sql: '{"sql":"SELECT 1"}'
}

const initialResult = { state: 'Ready', samples: [] }
let result = initialResult
let active = false
const history = []

function expand(open) {
  $('#details').hidden = !open
  $('#advanced').setAttribute('aria-expanded', open)
}

function setBodyMode() {
  body.disabled = ['GET', 'HEAD'].includes(method.value)
  body.placeholder = body.disabled ? `${method.value} has no request body` : 'Request body'
}

let targetOrigin
preset.onchange = () => {
  const name = preset.value
  if (name === 'ping' || url.value === ping) {
    url.value = name === 'ping' ? ping : ''
    targetOrigin = name === 'ping' ? location.origin : undefined
    key.value = ''
  }
  body.value = postBodies[name] || ''
  method.value = body.value ? 'POST' : 'GET'
  headers.value = name === 'get' ? 'Accept: application/json' : ''
  if (body.value) headers.value = 'Content-Type: application/json'
  expand(Boolean(headers.value || key.value))
  setBodyMode()
  if (!url.value) url.focus()
  $('#error').hidden = true
}

url.oninput = () => {
  if (preset.value === 'ping') preset.value = 'custom'
  const nextOrigin = URL.parse(url.value)?.origin
  if (!nextOrigin) return
  if (targetOrigin && nextOrigin !== targetOrigin) {
    key.value = ''
    if (headers.value) expand(true)
  }
  targetOrigin = nextOrigin
}
method.onchange = () => {
  preset.value = 'custom'
  setBodyMode()
}
$('#advanced').onclick = () => expand($('#details').hidden)

function updateLog() {
  if (!$('.log').open) return
  const rows = document.createDocumentFragment()
  for (const s of result.samples.toSorted((a, b) => a.id - b.id)) {
    const row = document.createElement('tr')
    for (const value of [s.id, s.status || s.error, s.ms.toFixed(2) + ' ms', s.bytes + ' B']) {
      const cell = row.insertCell()
      cell.textContent = value
    }
    rows.append(row)
  }
  $('#rows').replaceChildren(rows)
}
$('.log').ontoggle = updateLog

function render() {
  const { samples, state, target, count } = result
  $('#state').textContent = active ? `Running · ${samples.length}/${count}` : state
  $('#export').disabled = !samples.length || active
  $('#summary').hidden = !target
  const elapsed = (samples.at(-1)?.elapsed || 0) / 1000
  $('#summary').textContent = target ? `${target} · ${samples.length}/${count} requests · ${elapsed.toFixed(3)} s` : ''
  draw(samples)
  updateLog()
}

function notice(text) {
  $('#error').textContent = text
  $('#error').hidden = !text
}

function showHistory(open) {
  $('#bench').hidden = open
  $('#past').hidden = !open
  $('#historyTab').setAttribute('aria-pressed', open)
  $('#benchTab').setAttribute('aria-pressed', !open)
  if (!open) return render()
  $('#clear').disabled = !history.length
  $('#runs').replaceChildren()
  for (const run of history) {
    const button = document.createElement('button')
    const name = document.createElement('span')
    name.textContent = run.target
    const [avg, , , success] = stats(run.samples)
    button.append(name, `${run.time} · ${run.state} · ${run.samples.length}/${run.count} · ${avg.toFixed(2)} ms avg · ${success.toFixed(1)}% success`)
    button.onclick = () => {
      result = run
      notice('')
      showHistory(false)
    }
    $('#runs').append(button)
  }
}
$('#historyTab').onclick = () => showHistory(true)
$('#benchTab').onclick = () => showHistory(false)
$('#clear').onclick = () => {
  history.length = 0
  result = initialResult
  notice('')
  showHistory(true)
}

async function run(settings, signal) {
  const response = await fetch('/run', {
    method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(settings), signal
  })
  if (!response.ok) throw Error(await response.text())
  let pending = ''
  let painted = 0
  for await (const chunk of response.body.pipeThrough(new TextDecoderStream())) {
    const lines = (pending + chunk).split('\n')
    pending = lines.pop()
    for (const line of lines) result.samples.push(JSON.parse(line))
    if (performance.now() - painted > 100) {
      render()
      painted = performance.now()
    }
  }
  if (result.samples.length !== settings.count) throw Error('Runner disconnected.')
}

config.onsubmit = async event => {
  event.preventDefault()
  if (active) return
  const endpoint = new URL(url.value)
  const settings = {
    url: endpoint.href, method: method.value, headers: headers.value,
    body: body.disabled ? '' : body.value, count: $('#count').valueAsNumber,
    concurrency: $('#concurrency').valueAsNumber, timeout: $('#timeout').valueAsNumber
  }
  if (key.value.trim()) {
    if (/^\s*authorization\s*:/im.test(settings.headers)) {
      expand(true)
      return notice('Use either the bearer token field or an Authorization header.')
    }
    settings.headers += '\nAuthorization: Bearer ' + key.value.trim()
  }
  const readOnly = ['GET', 'HEAD', 'OPTIONS'].includes(settings.method)
  if (!readOnly && !confirm(`Send ${settings.count} ${settings.method} requests to ${endpoint.host}? Each request may change data.`)) return
  notice('')
  const controller = new AbortController()
  $('#cancel').onclick = () => controller.abort()
  $('#cancel').hidden = false
  $('fieldset').disabled = $('#historyTab').disabled = active = true
  result = {
    samples: [], count: settings.count, time: new Date().toLocaleTimeString(),
    target: `${settings.method} ${endpoint.origin}${endpoint.pathname}`
  }
  render()
  try {
    await run(settings, controller.signal)
    result.state = 'Completed'
    const first = result.samples[0]
    if (first.error && result.samples.every(s => s.error === first.error)) {
      notice(first.error === 'ECONNREFUSED' ?
        `Connection refused at ${endpoint.host}. Check that the API is running or try Local test · Ping.` :
        `All requests failed (${first.error}). Check the endpoint and timeout.`)
    } else if (first.status === 401) {
      notice('The API returned 401 Unauthorized. Check the bearer token or authentication headers.')
    }
  } catch (error) {
    result.state = controller.signal.aborted ? 'Stopped' : 'Failed'
    if (!controller.signal.aborted) notice(error.message)
  } finally {
    $('fieldset').disabled = $('#historyTab').disabled = active = false
    $('#cancel').hidden = true
    if (result.samples.length) {
      history.unshift(result)
      history.length = Math.min(history.length, 20)
    }
    render()
  }
}

$('#export').onclick = () => {
  const rows = ['request,status,error,latency_ms,body_bytes,elapsed_ms']
  for (const s of result.samples.toSorted((a, b) => a.id - b.id)) {
    rows.push([s.id, s.status || '', s.error || '', s.ms.toFixed(3), s.bytes, s.elapsed.toFixed(3)].join(','))
  }
  const link = document.createElement('a')
  link.href = URL.createObjectURL(new Blob([rows.join('\r\n')], { type: 'text/csv' }))
  link.download = 'api-bench.csv'
  link.click()
  setTimeout(() => URL.revokeObjectURL(link.href), 1000)
}

function theme(light) {
  document.documentElement.classList.toggle('light', light)
  $('#theme use').setAttribute('href', light ? '#moon' : '#sun')
  $('#theme').title = light ? 'Dark theme' : 'Light theme'
  $('#theme').setAttribute('aria-label', $('#theme').title)
  if (!$('#bench').hidden) draw(result.samples)
}
$('#theme').onclick = () => {
  const light = !document.documentElement.classList.contains('light')
  theme(light)
  localStorage.theme = light ? 'light' : 'dark'
}
$('#guide').onclick = () => $('dialog').showModal()
$('dialog button').onclick = () => $('dialog').close()
new ResizeObserver(() => {
  if (!$('#bench').hidden) draw(result.samples)
}).observe($('.graph'))
setBodyMode()
theme(localStorage.theme === 'light')
document.fonts.ready.then(render)
