[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/sass

> 版本：`0.13.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sass/SCSS native Rust compiler (undercoat / Dart Sass 1.93.2 + SourceMap v3) C-ABI bindings & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/sass
```

```cp
import { version } from "@cap/sass";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SassOutput;`
- `export fn compileFile(alloc: std.mem.Allocator, path: &[]u8, opts_json: &[]u8): !SassOutput;`
- `export fn sassVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn sassPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`undercoat@0.13.0`)，许可证：MIT
