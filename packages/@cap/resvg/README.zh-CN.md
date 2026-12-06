[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/resvg

> 版本：`1.0.0` | 许可证：`MPL-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

resvg native Rust C-ABI bindings (SVG-to-PNG renderer) & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/resvg
```

```cp
import { version } from "@cap/resvg";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn renderPng(alloc: std.mem.Allocator, svg: &[]u8, width: u32, height: u32): ![]u8;`
- `export fn svgToPngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn svgToPngPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`resvg@1.0.0`)，许可证：MPL-2.0
