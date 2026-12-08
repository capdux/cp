[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# no-std-compat

> 版本：`0.4.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

no_std compatibility prelude and core/alloc module re-exports in pure CP (1:1 port of crates.io/no-std-compat)

## 安装与导入

```bash
cap add no-std-compat
```

```cp
import { Vec } from "no-std-compat";
```

## 核心导出 API

- `export fn Vec(comptime T: type): type;`
- `export fn Box(comptime T: type): type;`
- `export fn Arc(comptime T: type): type;`
- `export fn noopPrint(msg: &[]u8);`
- `export fn dbgValue(comptime T: type, val: T): T;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`no-std-compat@0.4.1`)，许可证：MIT
