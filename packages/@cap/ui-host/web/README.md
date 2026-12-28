# `@cap/ui-host/web`

Browser Canvas 2D / WebGPU + DOM Accessibility Host for `@cap/ui/web` WASM32 surfaces (MIT, ported from `anomalyco/blood` commit `302a713fa5f2`).

## Architecture

- **`packages/@cap/ui/src/web/surface.cp`**: Zero-import Pure Safe CP `WebSurface<Msg>` driving `Scene<Msg>` + headless `EncodeScratch`, producing the 128-byte (32-word) `WebFrameHeader` and 12 growable planes (`quads`, `tris`, `icons`, `runs`, `glyphs`, `strokes`, `images`, `clips`, `text`, `controls`, `names`, `surfaces`).
- **`packages/@cap/ui-host/web/`**:
  - `abi.js` — Wire constants, struct byte offsets (`HEADER`, `STRIDE`, `QUAD`, `TRI`, `ICON`, `IMAGE`, `RUN`, `STROKE`, `CLIP`, `A11Y`, `SURFACE`), `CAP_WEB_EXPORTS`, and `decodeWakeup`.
  - `abi_check.js` — Automated ABI drift checker verifying `abi.js` directly against `packages/@cap/ui/src/web/surface.cp`, `packages/@cap/ui/src/gpu/abi.cp`, `packages/@cap/ui/src/a11y.cp`, `packages/@cap/ui/src/field/textField.cp`, `packages/@cap/ui/src/window/coreEvents.cp`, and `cap_ui_types.h`.
  - `window.js` — Zero-import WASM loader (`openWindow`) wired to `cap_web_*` exports with lazy per-plane linear-memory growth.
  - `host.js` — Browser host lifecycle (`start`), overlay canvas stacking, pointer/wheel/keyboard/IME/resize dispatch, ARIA live regions, modal `inert` focus trapping, and `#access` / `#access-overlay` DOM mirror (`semantics`).
  - `render.js` — WebGPU + Canvas 2D 12-plane renderer (rounded quads, gradients, shadows, Bezier/line/arc strokes, triangles, images, icons, clipped text runs, and band-interleaved compositing).
  - `editor.js` — Hidden `<input>` UTF-16 ↔ UTF-8 grapheme-aligned IME & clipboard bridge (`bindEditor`).
  - `trap.js` — Freestanding wasm32 trap decoder (`__cap_last_trap_ptr`).

## Building a WASM32 Surface with `cap`

```bash
# Compile your CP UI application to a freestanding WASM32 library exporting `cap_web_*`
cap build app.cp --wasm=lib -o dist/surface.wasm
```

Mount in HTML with the host module:

```html
<div id="surface" data-height="auto">
  <canvas id="back"></canvas>
  <canvas id="labels"></canvas>
  <div id="access"></div>
</div>
<script type="module">
  import { start } from './packages/@cap/ui-host/web/host.js'
  const teardown = await start({ wasmUrl: './dist/surface.wasm' })
</script>
```

## Verifying ABI Sync

```bash
node packages/@cap/ui-host/web/abi_check.js
# or:
bun packages/@cap/ui-host/web/abi_check.js
```
