[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# maybe-rayon

> 版本：`0.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Either acts as rayon or creates a single-threaded facade with ThreadPool, Scope, join, and parallel iterator/slice adapters

## 安装与导入

```bash
cap add maybe-rayon
```

```cp
import { scope } from "maybe-rayon";
```

## 核心导出 API

- `export fn scope(comptime R: type, op: (&mut Scope) => R): R;`
- `export fn scopeWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: (&mut Scope, Ctx) => R): R;`
- `export fn parForEach(comptime T: type, slice: &[]T, f: (T) => void);`
- `export fn parMap(comptime T: type, comptime U: type, slice: &[]T, out: []U, f: (T) => U): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`maybe-rayon@0.1.1`)，许可证：MIT
