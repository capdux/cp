[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/tailwind

> 版本：`4.3.5` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tailwind CSS v4 (native Rust compiler + tailwindcss-oxide scanner + lightningcss optimizer) C-ABI bindings & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/tailwind
```

```cp
import { version } from "@cap/tailwind";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, css: &[]u8, candidates: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn scanAndCompile(alloc: std.mem.Allocator, css: &[]u8, scan_dir: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn tailwindVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn tailwindPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`tailwind@4.3.5`)，许可证：MIT
