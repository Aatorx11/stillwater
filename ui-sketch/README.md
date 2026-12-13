# Fishing UI Sketch

When a designer zooms in to adjust a small control, the point under the cursor should stay put. The next click should still select the same control, even if it overlaps another layer.

I built a browser sketchpad with AI assistance to plan fishing interface layouts. This standalone sample covers the editor's viewport and selection logic. I separated the geometry from browser events so that pointer interactions can be tested with numbers alone.

## Try one interaction

Save this example next to [geometry.mjs](geometry.mjs) as `example.mjs` and run `node example.mjs`.

```js
import { fit, zoomAt, pick } from './geometry.mjs'

const view = fit({ width: 570, height: 400 }, { width: 960, height: 540 })
const panel = { id: 'panel', type: 'rect', x: 40, y: 20, w: 100, h: 60, lineWidth: 2 }
const pointer = { x: 80, y: 75 }
const closer = zoomAt(view, 2, pointer)
console.log(pick(closer, [panel], pointer))
console.log(pick(closer, [panel], { x: 20, y: 35 }, 'panel'))
```

The first click returns a move action for the panel. Once selected, clicking its upper-left handle returns a resize action with the key `nw`.

## How selection works

1. `fit` sets an initial zoom and offset. `zoomAt` converts the cursor to board coordinates, then adjusts the offset so the same board point remains under the cursor. Zoom ranges from 8% to 400%.
2. `pick` uses `worldPoint` to convert canvas-local CSS pixels to board coordinates. It checks the selected object's handles first, then searches from the last painted shape to the first.
3. Lines and arrows use the distance to a finite segment. Freehand strokes use adjacent pairs of points. Rectangles, ellipses and premeasured text use bounding boxes. This means even the empty corner of an ellipse's box selects it. Arrowheads have no separate hit region.

The extract retains the sketchpad's geometry and tolerance rules. The host now supplies the view, element list, pointer and text measurements explicitly. The module returns a selection decision, leaving dragging and rendering to the caller. It contains no saved layouts, browser storage or game runtime.

## Verification

Run `node --test geometry.test.mjs` with Node.js 24. All seven [tests](geometry.test.mjs) passed on Node.js 24.24.0 without external packages. They cover zoom limits, reversed drags, overlapping layers, segment endpoints, thin strokes, freehand paths and ellipse selection.
