const line = document.querySelector('#line')
const tooltip = document.querySelector('#tooltip')
const metrics = document.querySelectorAll('.metrics section')
const donut = document.querySelector('#donut')
const breakdown = document.querySelector('#breakdown')
const styles = getComputedStyle(document.documentElement)
const color = name => styles.getPropertyValue('--' + name).trim()
const round = value => Number(value.toFixed(2))

export function stats(samples, start = 0) {
  if (!samples.length) return [0, 0, 0, 0]
  const sorted = samples.map(s => s.ms).sort((a, b) => a - b)
  const n = sorted.length
  return [
    sorted.reduce((a, b) => a + b, 0) / n,
    sorted[Math.ceil(n * .95) - 1],
    1000 * n / (samples.at(-1).elapsed - start),
    100 * samples.filter(s => s.status >= 200 && s.status < 300).length / n
  ]
}

function surface(canvas) {
  const { width, height } = canvas.getBoundingClientRect()
  const scale = window.devicePixelRatio
  canvas.width = Math.round(width * scale)
  canvas.height = Math.round(height * scale)
  const ctx = canvas.getContext('2d')
  ctx.scale(scale, scale)
  return { ctx, width, height }
}

function area(ctx, points, ink, bottom, weight) {
  if (!points.length) return
  ctx.beginPath()
  ctx.lineJoin = 'round'
  ctx.lineCap = 'round'
  ctx.lineWidth = weight
  ctx.strokeStyle = ink
  for (const [x, y] of points) ctx.lineTo(x, y)
  ctx.stroke()
  ctx.lineTo(points.at(-1)[0], bottom)
  ctx.lineTo(points[0][0], bottom)
  const fill = ctx.createLinearGradient(0, 0, 0, bottom)
  fill.addColorStop(0, ink + '59')
  fill.addColorStop(1, ink + '03')
  ctx.fillStyle = fill
  ctx.fill()
}

function sparkline(canvas, series, ink) {
  const { ctx, width, height } = surface(canvas)
  const min = Math.min(...series)
  const range = Math.max(...series) - min
  const points = series.map((value, i) => [
    i * width / Math.max(1, series.length - 1),
    range ? 3 + (height - 10) * (1 - (value - min) / range) : height / 2
  ])
  area(ctx, points, ink, height, 1.6)
}

function statusChart(samples) {
  const counts = new Map()
  for (const sample of samples) {
    const label = sample.status || sample.error
    counts.set(label, (counts.get(label) || 0) + 1)
  }
  const { ctx, width } = surface(donut)
  const size = width / 2
  ctx.lineWidth = size * .2
  let angle = -Math.PI / 2
  breakdown.replaceChildren()
  document.querySelector('#total').textContent = samples.length
  const groups = [...counts].sort((a, b) => b[1] - a[1])
  const segmented = samples.length >= 8 && samples.length <= size
  const radius = size - ctx.lineWidth / 2 - 1
  if (!samples.length) {
    ctx.strokeStyle = color('border')
    ctx.beginPath()
    ctx.arc(size, size, radius, 0, Math.PI * 2)
    ctx.stroke()
    return
  }
  for (const [index, [label, count]] of groups.entries()) {
    const share = count / samples.length
    let ink = color('red')
    if (label >= 200 && label < 300) ink = color(index ? 'sky' : 'line')
    else if (label >= 300 && label < 500) ink = color('amber')
    const end = angle + share * Math.PI * 2
    const gap = groups.length > 1 ? Math.min(.02, (end - angle) / 4) : 0
    ctx.strokeStyle = ink
    const slices = segmented ? count : 1
    const step = (end - angle) / slices
    const padding = segmented ? .95 / radius : gap
    for (let i = 0; i < slices; i++) {
      const offset = angle + i * step
      ctx.beginPath()
      ctx.arc(size, size, radius, offset + padding, offset + step - padding)
      ctx.stroke()
    }
    angle = end
    const row = document.createElement('div')
    const dot = document.createElement('i')
    dot.style.background = ink
    const amount = document.createElement('span')
    amount.textContent = count
    const percent = document.createElement('small')
    percent.textContent = Number((share * 100).toFixed(1)) + '%'
    const names = { 200: ' OK', 201: ' Created', 204: ' No Content', 400: ' Bad Request',
      401: ' Unauthorized', 403: ' Forbidden', 404: ' Not Found', 429: ' Rate limited', 500: ' Server Error' }
    row.append(dot, String(label) + (names[label] || ''), amount, percent)
    breakdown.append(row)
  }
}

let current = []
let p95 = 0
function plot(pointer) {
  const { ctx, width, height } = surface(line)
  tooltip.hidden = true
  if (!current.length) {
    ctx.font = '14px Figtree, sans-serif'
    ctx.fillStyle = color('muted')
    ctx.textAlign = 'center'
    ctx.fillText('No requests measured yet', width / 2, height / 2)
    return
  }
  const max = Math.max(.04, ...current.map(s => s.ms))
  const unit = 10 ** Math.floor(Math.log10(max / 4))
  const step = [1, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10].find(n => n * unit * 4 >= max) * unit
  ctx.font = '11px Plex, monospace'
  ctx.fillStyle = color('muted')
  const left = ctx.measureText(round(step * 4) + ' ms').width + 13
  const right = width - 13
  const bottom = height - 27
  const last = Math.max(2, ...current.map(s => s.id))
  const x = id => left + (right - left) * (id - 1) / (last - 1)
  const y = ms => bottom - (bottom - 10) * ms / (4 * step)
  ctx.textAlign = 'right'
  ctx.textBaseline = 'middle'
  ctx.strokeStyle = color('border')
  ctx.setLineDash([3, 4])
  for (let i = 0; i <= 4; i++) {
    const level = y(i * step)
    ctx.fillText(round(i * step) + ' ms', left - 12, level)
    ctx.beginPath()
    ctx.moveTo(left, level)
    ctx.lineTo(right, level)
    ctx.stroke()
  }
  ctx.textAlign = 'center'
  const ticks = Math.min(last - 1, width > 540 ? 10 : 5)
  for (let i = 0; i <= ticks; i++) {
    const id = last <= ticks + 1 ? i + 1 : Math.max(1, Math.round(last * i / ticks))
    ctx.fillText(id, x(id), height - 7)
  }
  ctx.setLineDash([])
  area(ctx, current.map(s => [x(s.id), y(s.ms)]), color('line'), bottom, 2.4)
  ctx.setLineDash([6, 5])
  ctx.strokeStyle = color('amber')
  ctx.lineWidth = 1.4
  ctx.beginPath()
  ctx.moveTo(left, y(p95))
  ctx.lineTo(right, y(p95))
  ctx.stroke()
  ctx.setLineDash([])
  const selected = pointer === undefined ? current.at(-1) :
    current.reduce((a, b) => Math.abs(x(a.id) - pointer) < Math.abs(x(b.id) - pointer) ? a : b)
  const px = x(selected.id)
  const py = y(selected.ms)
  ctx.beginPath()
  ctx.arc(px, py, 4, 0, Math.PI * 2)
  ctx.fillStyle = color('line')
  ctx.fill()
  ctx.strokeStyle = color('panel')
  ctx.stroke()
  if (pointer !== undefined) {
    tooltip.textContent = `#${selected.id} · ${round(selected.ms)} ms · ${selected.status || selected.error}`
    tooltip.hidden = false
    tooltip.style.left = Math.max(0, Math.min(px - 25, width - tooltip.offsetWidth)) + 'px'
    tooltip.style.top = Math.max(0, py - 46) + 'px'
  }
}

line.onpointermove = event => plot(event.offsetX)
line.onpointerleave = () => plot()

export function draw(samples) {
  if (!donut.clientWidth) return
  current = samples.toSorted((a, b) => a.id - b.id)
  const values = stats(samples)
  p95 = values[1]
  const trend = []
  const stride = Math.max(1, Math.floor(samples.length / 26))
  for (let end = samples.length; end > 0; end -= stride) {
    const start = Math.max(0, end - 5)
    trend.unshift(stats(samples.slice(start, end), samples[start - 1]?.elapsed || 0))
  }
  metrics.forEach((section, index) => {
    const value = values[index]
    section.querySelector('strong').textContent = round(value)
    const ink = getComputedStyle(section).getPropertyValue('--series').trim()
    sparkline(section.querySelector('canvas'), trend.map(row => row[index]), ink)
  })
  statusChart(samples)
  plot()
}
