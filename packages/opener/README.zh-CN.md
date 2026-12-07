[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# opener

> 版本：`1.5.2` | 许可证：`WTFPL OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cross-platform command builder to open files and URLs using the OS default application (migrated from npm/opener@1.5.2)

## 安装与导入

```bash
cap add opener
```

```cp
import { detectPlatform } from "opener";
```

## 核心导出 API

- `export fn detectPlatform(options: OpenerOptions): &[]u8;`
- `export fn escapeWindowsArg(allocator: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn buildCommand(allocator: std.mem.Allocator, raw_args: &[]&[]u8, options: OpenerOptions): !OpenerCommand;`
