[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# if-chain

> Version: `1.0.3` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Structured conditional and optional-binding chain combinators mirroring Rust's if_chain! macro

## Install & Import

```bash
cap add if-chain
```

```cp
import { chainMap } from "if-chain";
```

## Core Exported API

- `export enum ChainOutcome`
- `export class Chain`
- `export class GuardChain`
- `export enum ClauseKind`
- `export class ChainClause`
- `export fn chainMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U): Chain<U>;`
- `export fn chainFlatMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U?): Chain<U>;`
- `export fn matchesAny(comptime T: type, val: T, patterns: &[]T): bool;`
- `export fn allGuards(guards: &[]bool): bool;`
- `export fn evalClauses(clauses: &[]ChainClause): ChainOutcome;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`if_chain@1.0.3`) (https://github.com/lambda-fairy/if_chain), License: MIT/Apache-2.0
