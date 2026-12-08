[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# as-slice

> 版本：`0.2.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generic AsSlice and AsMutSlice slice view adapters for arrays, slices, and pointers in CP (1:1 port of crates.io/as-slice)

## 安装与导入

```bash
cap add as-slice
```

```cp
import { Element } from "as-slice";
```

## 核心导出 API

- `export fn Element(comptime T: type): type;`
- `export fn isSliceable(comptime T: type): bool;`
- `export fn isMutSliceable(comptime T: type): bool;`
- `export fn asSlice(value: auto): &[]Element(@TypeOf(value));`
- `export fn asMutSlice(value: auto): []Element(@TypeOf(value));`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`as-slice@0.2.1`)，许可证：MIT OR Apache-2.0
