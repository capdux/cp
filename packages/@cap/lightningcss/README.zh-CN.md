[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/lightningcss

> 版本：`1.0.0` | 许可证：`MPL-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

LightningCSS native Rust C-ABI bindings (CSS parser, transformer, bundler, minifier) & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/lightningcss
```

```cp
import { version } from "@cap/lightningcss";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !CssOutput;`
- `export fn bundle(alloc: std.mem.Allocator, entry_path: &[]u8, opts_json: &[]u8): !CssOutput;`
- `export fn lightningCssVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn lightningCssPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`lightningcss@1.0.0`)，许可证：MPL-2.0
