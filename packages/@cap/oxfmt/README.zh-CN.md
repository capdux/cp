[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/oxfmt

> 版本：`0.81.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Official Oxc Formatter (oxfmt / oxc_formatter) native Rust C-ABI bindings & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/oxfmt
```

```cp
import { version } from "@cap/oxfmt";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn format(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn check(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !bool;`
- `export fn oxfmtVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxfmtPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`oxc_formatter@0.81.0`)，许可证：MIT
