# window-vibrancy@0.8.1 (Agent Quickref)

> Cross-platform window vibrancy, blur, acrylic, Mica, Tabbed, and macOS Liquid Glass effect descriptors and platform dispatchers (migrated from crates.io/window-vibrancy) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "window-vibrancy";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum WindowHandleKind`
- `export enum ActiveEffect`

## Functions
- `export fn errorMessage(err_code: VibrancyError): &[]u8;`
- `export fn applyBlur(handle: RawWindowHandle, color: Color?): !void;`
- `export fn clearBlur(handle: RawWindowHandle): !void;`
- `export fn applyAcrylic(handle: RawWindowHandle, color: Color?): !void;`
- `export fn clearAcrylic(handle: RawWindowHandle): !void;`
- `export fn applyMica(handle: RawWindowHandle, dark: bool?): !void;`
- `export fn clearMica(handle: RawWindowHandle): !void;`
- `export fn applyTabbed(handle: RawWindowHandle, dark: bool?): !void;`
- `export fn clearTabbed(handle: RawWindowHandle): !void;`
- `export fn applyVibrancy(handle: RawWindowHandle, material: NSVisualEffectMaterial, state: NSVisualEffectState?, radius: f64?): !void;`
- `export fn clearVibrancy(handle: RawWindowHandle): !void;`
- `export fn applyLiquidGlass(handle: RawWindowHandle, opts: LiquidGlassOptions): !void;`
- `export fn clearLiquidGlass(handle: RawWindowHandle): !void;`
