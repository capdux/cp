[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# warning

> 版本：`4.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A mirror of Facebook's Warning (formatted development-mode warning logger)

## 安装与导入

```bash
cap add warning
```

```cp
import { formatWarning } from "warning";
```

## 核心导出 API

- `export fn formatWarning(allocator: std.mem.Allocator, format: &[]u8, args: &[]&[]u8): []u8 ! WarningError;`
- `export fn checkWarning(allocator: std.mem.Allocator, condition: bool, format_opt: (&[]u8)?, args: &[]&[]u8, is_production: bool): ([]u8)? ! WarningError;`
- `export fn warning(allocator: std.mem.Allocator, condition: bool, format_opt: (&[]u8)?, args: &[]&[]u8): ([]u8)? ! WarningError;`
