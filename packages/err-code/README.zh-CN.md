[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# err-code

> 版本：`3.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Create an error with a code (npm err-code 1:1 port in pure CP)

## 安装与导入

```bash
cap add err-code
```

```cp
import { assign } from "err-code";
```

## 核心导出 API

- `export fn assign(allocator: std.mem.Allocator, obj: &mut CodedError, props: &[]PropEntry): &mut CodedError ! ErrCodeError;`
- `export fn createError(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, code: (&[]u8)?, props: &[]PropEntry): CodedError ! ErrCodeError;`
- `export fn createErrorWithCode(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, code: &[]u8): CodedError ! ErrCodeError;`
- `export fn createErrorWithProps(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, props: &[]PropEntry): CodedError ! ErrCodeError;`
- `export fn rejectStringError(raw: &[]u8): ErrCodeError;`
