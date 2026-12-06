[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# stackframe

> 版本：`1.3.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JS Object representation of a stack frame (npm stackframe 1:1 port in pure CP)

## 安装与导入

```bash
cap add stackframe
```

```cp
import { isNumberString } from "stackframe";
```

## 核心导出 API

- `export fn isNumberString(s: &[]u8): bool;`
- `export fn capitalize(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn parseTrailingDigitsColon(s: &[]u8): TrailingColonMatch?;`
