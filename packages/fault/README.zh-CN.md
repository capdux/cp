[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fault

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Create formatted errors with printf-like placeholders (pure CP 1:1 port of npm fault).

## 安装与导入

```bash
cap add fault
```

```cp
import { appendArg } from "fault";
```

## 核心导出 API

- `export fn appendArg(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, arg: FaultArg): !void;`
- `export fn formatMessage(alloc: std.mem.Allocator, fmt: (&[]u8)?, values: &[]FaultArg): ![]u8;`
- `export fn create(constructor_name: &[]u8): FaultFactory;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`fault@2.0.1`)，许可证：MIT
