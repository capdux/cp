[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unty

> 版本：`0.0.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Explicitly type and downcast generic values at compile time in CP (1:1 port of crates.io/unty)

## 安装与导入

```bash
cap add unty
```

```cp
import { UntyResult } from "unty";
```

## 核心导出 API

- `export fn UntyResult(comptime Src: type, comptime Target: type): type;`
- `export fn typeEqual(comptime Src: type, comptime Target: type): bool;`
- `export fn typeName(comptime T: type): &[]u8;`
- `export fn typeId(comptime T: type): u64;`
- `export fn unty(comptime Src: type, comptime Target: type, x: Src): UntyResult(Src, Target);`
- `export fn untyOpt(comptime Target: type, x: auto): Target?;`
- `export fn isType(comptime Target: type, x: auto): bool;`
- `export fn untyRef(comptime Target: type, ptr: auto): (&Target)?;`
- `export fn untyMut(comptime Target: type, ptr: auto): (&mut Target)?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unty@0.0.5`)，许可证：MIT OR Apache-2.0
