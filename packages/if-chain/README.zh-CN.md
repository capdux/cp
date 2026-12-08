[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# if-chain

> 版本：`1.0.3` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Structured conditional and optional-binding chain combinators mirroring Rust's if_chain! macro

## 安装与导入

```bash
cap add if-chain
```

```cp
import { chainMap } from "if-chain";
```

## 核心导出 API

- `export enum ChainOutcome`
- `export enum ClauseKind`
- `export fn chainMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U): Chain<U>;`
- `export fn chainFlatMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U?): Chain<U>;`
- `export fn matchesAny(comptime T: type, val: T, patterns: &[]T): bool;`
- `export fn allGuards(guards: &[]bool): bool;`
- `export fn evalClauses(clauses: &[]ChainClause): ChainOutcome;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`if_chain@1.0.3`)，许可证：MIT/Apache-2.0
