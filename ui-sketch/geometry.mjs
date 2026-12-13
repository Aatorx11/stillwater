// The host supplies canvas-local CSS pixels and premeasured text boxes.
// Board coordinates stay unchanged when the view moves or zooms.
const clamp = (value, min, max) => Math.max(min, Math.min(max, value))

export function fit(stage, board) {
  const zoom = Math.max(0.08, Math.min(
    1,
    (stage.width - 90) / board.width,
    (stage.height - 130) / board.height,
  ))
  return {
    zoom,
    offset: {
      x: (stage.width - board.width * zoom) / 2,
      y: (stage.height - board.height * zoom) / 2 - 10,
    },
  }
}

export function worldPoint({ zoom, offset }, point) {
  return {
    x: (point.x - offset.x) / zoom,
    y: (point.y - offset.y) / zoom,
  }
}

export function zoomAt(view, requestedZoom, point) {
  const anchor = worldPoint(view, point)
  const zoom = clamp(requestedZoom, 0.08, 4)
  return {
    zoom,
    offset: {
      x: point.x - anchor.x * zoom,
      y: point.y - anchor.y * zoom,
    },
  }
}

function bounds({ x, y, w, h }) {
  // A drag can go left or up. Preserve the original endpoint order for arrows.
  return { x: Math.min(x, x + w), y: Math.min(y, y + h), w: Math.abs(w), h: Math.abs(h) }
}

function segmentDistance(point, a, b) {
  const dx = b.x - a.x
  const dy = b.y - a.y
  const dot = (point.x - a.x) * dx + (point.y - a.y) * dy
  const squaredLength = dx * dx + dy * dy
  const t = squaredLength === 0 ? 0 : clamp(dot / squaredLength, 0, 1)
  return Math.hypot(point.x - a.x - t * dx, point.y - a.y - t * dy)
}

function hit(element, point, zoom) {
  const { x, y, w, h, type, lineWidth, points } = element
  const tolerance = Math.max(5 / zoom, lineWidth / 2 + 2)
  if (type === 'line' || type === 'arrow') {
    return segmentDistance(point, { x, y }, { x: x + w, y: y + h }) < tolerance
  }
  if (type === 'pen') {
    // Freehand vertices are relative to the stroke's origin.
    const vertex = ([dx, dy]) => ({ x: x + dx, y: y + dy })
    for (let i = 1; i < points.length; i++) {
      if (segmentDistance(point, vertex(points[i]), vertex(points[i - 1])) < tolerance) {
        return true
      }
    }
    return false
  }
  const box = bounds(element)
  return point.x >= box.x - tolerance && point.x <= box.x + box.w + tolerance &&
    point.y >= box.y - tolerance && point.y <= box.y + box.h + tolerance
}

function handles(element) {
  if (element.type === 'line' || element.type === 'arrow') {
    const { x, y, w, h } = element
    return [{ key: 'start', x, y }, { key: 'end', x: x + w, y: y + h }]
  }
  const { x, y, w, h } = bounds(element)
  return [
    { key: 'nw', x, y }, { key: 'ne', x: x + w, y },
    { key: 'sw', x, y: y + h }, { key: 'se', x: x + w, y: y + h },
  ]
}

// Elements are in paint order. A selected handle takes priority over later layers.
export function pick(view, elements, point, selectedId = null) {
  const p = worldPoint(view, point)
  const selected = elements.find(element => element.id === selectedId)
  if (selected) {
    const handle = handles(selected).find(h => Math.hypot(h.x - p.x, h.y - p.y) < 10 / view.zoom)
    if (handle) return { kind: 'resize', id: selected.id, key: handle.key }
  }
  for (let i = elements.length - 1; i >= 0; i--) {
    if (hit(elements[i], p, view.zoom)) return { kind: 'move', id: elements[i].id }
  }
  return null
}
