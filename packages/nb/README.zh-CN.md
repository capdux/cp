[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nb

> 版本：`1.1.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minimal and reusable non-blocking I/O layer — 1:1 port of crates.io/nb

## 安装与导入

```bash
cap add nb
```

```cp
import { block } from "nb";
```

## 核心导出 API

- `export enum NbErrorKind`
- `export fn block(op: () => NbResult<T, E>): BlockingResult<T, E>;`
- `export fn blockWith(ctx: &mut Ctx, op: (&mut Ctx) => NbResult<T, E>): BlockingResult<T, E>;`
- `export fn blockWithLimit(ctx: &mut Ctx, max_polls: usize, op: (&mut Ctx) => NbResult<T, E>): NbResult<T, E>;`
