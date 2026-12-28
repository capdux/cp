# @cap/ui

Pure Safe CP Strict-RAII native desktop GPU UI framework ported from Blood `pkg/ui` (MIT, `anomalyco/blood`, commit `302a713fa5f2`), with CP's native **`@agent/a2ui` v1.0 GPU Renderer** bridge.

- **Zero FFI / Zero `unsafe` / Zero manual heap allocations** (`cpc brief --strict-raii` 0 violations across every module).
- **2-Layer 6-Band GPU Frame ABI** (`src/gpu/`): `@c struct` Quads (rounded/squircle/glass/frost/gradient), Tris, Images (with `ImageId.external` for zero-copy `CapSurf`/`CapEDA` textures), Strokes, Icons, Glyphs, and `ClipIndex`.
- **Retained 4-Stage Slab Engine & Layout** (`src/slab/`, `src/motion/`, `src/view/`): Fenwick tree virtual list (`VList`), memoized layout, `@cap/motion` closed-form springs, and headless `FakeShell`/`Tape`/`LayoutLint`.
- **Single-Line Text & Editing** (`src/text/`, `src/field/`): UTF-8 caret offsets, undo/redo history, IME preedit, password masking, and horizontal scroll reveal.
- **All 25 Production Kit Widgets** (`src/kit/`):
  - **Controls (`controls.cp`)**: `button`, `iconButton`, `checkbox`, `radioRow`, `radioGroup`, `segments`, `segmentsOf`, `field`, `slider` (+ `SliderMotion`), `switchControl`, `switchCompact` (+ `SwitchPose`/`SwitchClock`/`SwitchTrack`).
  - **Overlays (`overlays.cp`)**: `dialogBegin`/`dialogEnd`, `drawerBegin`/`drawerEnd`, `popoverBegin`/`popoverEnd` (+ `PopoverState`), `tooltipWith` (+ `TooltipState` delay/cooldown FSM), `menuWith` (+ `MenuState` keyboard/typeahead FSM).
  - **Navigation & Containers (`navigation.cp`)**: `KitTree` (layout & GPU emission), `dividerH`/`dividerV`/`dividerOriented`, `sectionHeading`, `cardBegin`/`panelBegin`, `cardTonedBegin`/`cardTitledBegin`, `accordionBegin`/`accordionSectionBegin` (+ 64-bit `AccordionState`), `select`, `menu`, `tabs`.
  - **Feedback & Data Display (`feedback.cp`)**: `avatarInitials`, `avatarImage`, `badge`, `kbd`, `callout`, `toast`, `emptyState`, `tooltip`, `progressBar`, `meter`, `spinner`, `rollingNumber` (backed by `@cap/motion` `Odometer`), `skeleton`, `skeletonLines`, `ToastQueue` & `toastStack`.
- **Native `@agent/a2ui` v1.0 GPU Renderer** (`src/a2uiRenderer.cp`): Directly consumes `@agent/a2ui` JSONL streams, `SurfaceGroupModel`, `DataModel` RFC 6901 `@path` bindings, `NodeResolver` templates, URL security validation, and `ActionDispatcher` v1.0 `userAction` round-trips.

## Quick Example

```cp
import { KitTree, button, ButtonStyle, ButtonKind, rollingNumber, NumberType } from "@cap/ui";
import { ThemeKind, Rect, FrameBuffers } from "@cap/ui";
import { Odometer } from "@cap/motion";
```

## License

MIT (upstream port of `anomalyco/blood/pkg/ui`, commit `302a713fa5f2`).
