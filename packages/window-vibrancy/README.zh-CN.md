[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# window-vibrancy

> 版本：`0.8.1` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cross-platform window vibrancy, blur, acrylic, Mica, Tabbed, and macOS Liquid Glass effect descriptors and platform dispatchers (migrated from crates.io/window-vibrancy)

## 安装与导入

```bash
cap add window-vibrancy
```

```cp
import { errorMessage } from "window-vibrancy";
```

## 核心导出 API

- `export enum WindowHandleKind`
- `export enum ActiveEffect`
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
