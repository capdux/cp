[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sanitize-filename

> 版本：`1.6.5` | 许可证：`WTFPL OR ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sanitize a string to be safe for use as a filename by removing directory paths and invalid characters

## 安装与导入

```bash
cap add sanitize-filename
```

```cp
import { isIllegalChar } from "sanitize-filename";
```

## 核心导出 API

- `export fn isIllegalChar(ch: u8): bool;`
- `export fn isOnlyDots(s: &[]u8): bool;`
- `export fn isWindowsReserved(s: &[]u8): bool;`
- `export fn replaceTrailingDotsAndSpaces(allocator: std.mem.Allocator, str: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn sanitizeOnce(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn sanitize(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
