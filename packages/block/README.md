[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# block

> Version: `0.1.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Apple C Blocks ABI runtime representation (Block, ConcreteBlock, RcBlock) in pure CP (1:1 port of crates.io/block)

## Install & Import

```bash
cap add block
```

```cp
import { stackBlockIsa } from "block";
```

## Core Exported API

- `export fn stackBlockIsa(): &anyopaque;`
- `export fn globalBlockIsa(): &anyopaque;`
- `export fn mallocBlockIsa(): &anyopaque;`
- `export fn ConcreteBlock(comptime Ctx: type, comptime Arg: type, comptime Ret: type): type;`
- `export fn RcBlock(comptime Ctx: type, comptime Arg: type, comptime Ret: type): type;`
- `export fn ZeroArgBlock(comptime Ctx: type, comptime Ret: type): type;`
- `export fn TwoArgBlock(comptime Ctx: type, comptime A: type, comptime B: type, comptime Ret: type): type;`
- `export fn ThreeArgBlock(comptime Ctx: type, comptime A: type, comptime B: type, comptime C: type, comptime Ret: type): type;`
- `export fn isMallocBlock(hdr: &BlockHeader): bool;`
- `export fn isStackBlock(hdr: &BlockHeader): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`block@0.1.6`) (http://github.com/SSheldon/rust-block), License: MIT
