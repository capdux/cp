[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/usvg

> 版本：`1.0.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

usvg native Rust SVG parser & simplifier C-ABI bindings for CP

## 安装与导入

```bash
cap add @cap/usvg
```

```cp
import { version } from "@cap/usvg";
```

## 核心导出 API

- `export error UsvgError { ParseFailed, OutOfMemory }`
- `export class SvgSize`
- `export fn version(): &[]u8;`
- `export fn simplify(alloc: std.mem.Allocator, svg: &[]u8): ![]u8;`
- `export fn getSize(svg: &[]u8): !SvgSize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`usvg@0.51.0`)（https://github.com/linebender/resvg），许可证：Apache-2.0 OR MIT
