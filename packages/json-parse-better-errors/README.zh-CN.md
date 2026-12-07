[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# json-parse-better-errors

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JSON.parse with context information on error

## 安装与导入

```bash
cap add json-parse-better-errors
```

```cp
import { formatNonStringError } from "json-parse-better-errors";
```

## 核心导出 API

- `export fn formatNonStringError(allocator: std.mem.Allocator, is_empty_array: bool, repr: &[]u8): ![]u8;`
- `export fn asciiStartsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn extractErrorIndex(err_msg: &[]u8, txt_len: usize): usize?;`
- `export fn formatContextMessage(allocator: std.mem.Allocator, base_message: &[]u8, txt: &[]u8, err_idx: usize?, context_opt: usize?): ![]u8;`
- `export fn locateJsonError(allocator: std.mem.Allocator, txt: &[]u8): LocatedError;`
- `export fn parseJson(allocator: std.mem.Allocator, txt: &[]u8, context: usize?): !ParseOutcome;`
