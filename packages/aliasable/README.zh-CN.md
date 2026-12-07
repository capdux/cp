[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# aliasable

> 版本：`0.1.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Basic aliasable (non-Unique) pointer, Box, Vec, and String types — 1:1 port of crates.io/aliasable

## 安装与导入

```bash
cap add aliasable
```

```cp
import { Pin } from "aliasable";
```

## 核心导出 API

- `export fn Pin(comptime P: type): type;`
- `export fn AliasableMut(comptime T: type): type;`
- `export fn UniqueBox(comptime T: type): type;`
- `export fn AliasableBox(comptime T: type): type;`
- `export fn UniqueVec(comptime T: type): type;`
- `export fn AliasableVec(comptime T: type): type;`
- `export fn isStableDeref(comptime T: type): bool;`
- `export fn isAliasableDeref(comptime T: type): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`aliasable@0.1.3`)，许可证：MIT
