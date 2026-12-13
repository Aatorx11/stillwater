import assert from 'node:assert/strict'
import test from 'node:test'
import { fit, pick, worldPoint, zoomAt } from './geometry.mjs'

const identity = { zoom: 1, offset: { x: 0, y: 0 } }
const box = { id: 'panel', type: 'rect', x: 40, y: 20, w: 100, h: 60, lineWidth: 2 }

test('fit reserves the tool margins and caps the initial zoom at 100%', () => {
  const page = { width: 960, height: 540 }
  assert.deepEqual(fit({ width: 570, height: 400 }, page), {
    zoom: 0.5, offset: { x: 45, y: 55 },
  })
  assert.equal(fit({ width: 2000, height: 1600 }, page).zoom, 1)
})

test('zoom preserves the point under the cursor, even at either limit', () => {
  const view = { zoom: 0.5, offset: { x: 45, y: 55 } }
  const cursor = { x: 80, y: 75 }
  const target = worldPoint(view, cursor)
  for (const [request, expected] of [[0, 0.08], [1.5, 1.5], [8, 4]]) {
    const next = zoomAt(view, request, cursor)
    const actual = worldPoint(next, cursor)
    assert.equal(next.zoom, expected)
    assert.ok(Math.hypot(actual.x - target.x, actual.y - target.y) < 1e-9)
    assert.deepEqual(pick(next, [box], cursor), { kind: 'move', id: 'panel' })
  }
})

test('topmost content wins unless the selected shape has a handle under the pointer', () => {
  const reversed = { ...box, x: 140, y: 80, w: -100, h: -60 }
  const label = { ...box, type: 'text', id: 'label' }
  const layers = [reversed, label]
  const point = { x: 41, y: 19 }
  assert.deepEqual(pick(identity, layers, point), { kind: 'move', id: 'label' })
  assert.deepEqual(pick(identity, layers, point, 'panel'), { kind: 'resize', id: 'panel', key: 'nw' })
  assert.deepEqual(layers.map(e => e.id), ['panel', 'label'])
})

test('arrow endpoints retain direction and the shaft stops at its ends', () => {
  const arrow = { ...box, type: 'arrow', x: 100, y: 30, w: -80, h: 0 }
  const handle = x => pick(identity, [arrow], { x, y: 30 }, arrow.id).key
  assert.equal(handle(100), 'start')
  assert.equal(handle(20), 'end')
  assert.equal(pick(identity, [arrow], { x: 10, y: 30 }), null)
  assert.equal(pick(identity, [{ ...arrow, w: 0 }], { x: 100, y: 30 }).id, arrow.id)
})

test('a thin line remains selectable within five screen pixels when zoomed out', () => {
  const line = { ...box, type: 'line', x: 0, y: 0, w: 500, h: 0 }
  const view = { ...identity, zoom: 0.25 }
  assert.equal(pick(view, [line], { x: 30, y: 4 }).id, line.id)
  assert.equal(pick(view, [line], { x: 30, y: 5 }), null)
})

test('a freehand stroke selects along its translated segments, not its empty centre', () => {
  const stroke = { ...box, type: 'pen', points: [[0, 0], [0, 60], [100, 60]] }
  assert.equal(pick(identity, [stroke], { x: 90, y: 79 }).id, stroke.id)
  assert.equal(pick(identity, [stroke], { x: 90, y: 50 }), null)
})

test('ellipses keep the editor’s original bounding-box selection behaviour', () => {
  const oval = { ...box, type: 'ellipse' }
  assert.equal(pick(identity, [oval], { x: 41, y: 21 }).id, oval.id)
  assert.equal(pick(identity, [oval], { x: 35, y: 15 }).id, oval.id)
  assert.equal(pick(identity, [oval], { x: 34, y: 15 }), null)
})
