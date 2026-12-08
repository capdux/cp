[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# block

> 版本：`0.1.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Apple C Blocks ABI runtime representation (Block, ConcreteBlock, RcBlock) in pure CP (1:1 port of crates.io/block)

## 安装与导入

```bash
cap add block
```

```cp
import { stackBlockIsa } from "block";
```

## 核心导出 API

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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`block@0.1.6`)，许可证：MIT
