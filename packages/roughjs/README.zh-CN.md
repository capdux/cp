[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# roughjs

> 版本：`4.6.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sketchy hand-drawn graphics generator with deterministic PRNG, hachure/cross-hatch/zigzag/dashed/dots fillers, SVG path parser, RoughGenerator, and RoughSVG

## 安装与导入

```bash
cap add roughjs
```

```cp
import { opsToPath } from "roughjs";
```

## 核心导出 API

- `export fn opsToPath(alloc: std.mem.Allocator, drawing: OpSet, fixed_decimals: i32): ![]u8;`
