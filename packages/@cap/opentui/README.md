# @cap/opentui

Native C-ABI and Strict-RAII CP bindings for [OpenTUI](https://github.com/anomalyco/opentui) (`v0.9.19`, commit `56d3791`, MIT) — high-performance terminal UI engine with Yoga flex layout, retained scene graph, offscreen buffers, text/code editor buffers, and incremental CommonMark/GFM Markdown rendering.

## Architecture

`@cap/opentui` follows CP's strict two-layer `_`-prefix FFI isolation contract:

- **Private FFI Layer (`src/_sys.cp`, `src/_bridge.cp`)**: Complete Phase 1 C-ABI `pub @c` declarations (228 functions across all 8 core ABI groups + `runtime-abi.zig` diagnostics) and internal `unsafe` pointer marshaling. Uses `usize` opaque handles (`0 anyopaque`, `0 var`, `0 zig{}`).
- **Safe Strict-RAII Layer (`src/context.cp`, `src/scene.cp`, `src/textEditor.cp`, `src/markdown.cp`, `src/index.cp`)**: Zero FFI, zero `unsafe`, deterministic idempotent `~init()` / `deinit(*_)` auto-destruction of native handles, and `cap:col` `OwnedBytes`/`ManagedVec<T>` return containers (`0 raw_alloc`, `0 zig_unmanaged`).

## Modules & Key Types

- `context.cp`: `OtError`, `OtContext`, `OtSession`, `OtBuffer`, `OtTerminal`, `OtUnicode`, `otAbiVersion()`, `otArenaAllocatedBytes()`, `otBuildOptions()`, `otAllocatorStats()`
- `scene.cp`: `OtSceneNode`, `OtStyleProp`, `OtLayout`, `OtPaintOptions`, `OtScrollOptions`, `OtScrollState`, `OtFrameRequest`, `OtSceneStats`, `OtCursorState`
- `textEditor.cp`: `OtSyntaxStyle`, `OtTextBuffer`, `OtTextView`, `OtEditBuffer`, `OtEditorView`
- `markdown.cp`: `OtMarkdown`, `OtMarkdownOptions`, `OtMarkdownResult`, `OtMarkdownBlock`

## Quick Start

```cp
import { OtContext, OtSession, OtSceneNode, OtMarkdown, otAbiVersion } from "@cap/opentui";

let ctx = OtContext.create(64, 65536)?;
let session = OtSession.create(&ctx, 4096, 4, 16384)?;
session.attachRenderer(80, 24, true)?;

let root = OtSceneNode.createRoot(&ctx, &session, 1)?;
let box = OtSceneNode.createBox(&ctx, &session, 2)?;
box.setWidthPt(20.0)?;
box.setHeightPt(6.0)?;
box.moveTo(&root, 0)?;
```

## License

MIT (Upstream: `anomalyco/opentui`)
