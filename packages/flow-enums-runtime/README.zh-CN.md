[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# flow-enums-runtime

> 版本：`0.0.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Meta Flow Enums runtime: Mirrored, cast, isValid, members, getName

## 安装与导入

```bash
cap add flow-enums-runtime
```

```cp
import { createEnum } from "flow-enums-runtime";
```

## 核心导出 API

- `export fn createEnum(allocator: std.mem.Allocator, entries: &[]EnumEntry): !FlowEnum;`
- `export fn Mirrored(allocator: std.mem.Allocator, member_names: &[]&[]u8): !FlowEnum;`
