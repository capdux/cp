[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# file-uri-to-path

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert a file: URI to a file path (npm file-uri-to-path 1:1 port in pure CP)

## 安装与导入

```bash
cap add file-uri-to-path
```

```cp
import { hexVal } from "file-uri-to-path";
```

## 核心导出 API

- `export fn hexVal(ch: u8): u8?;`
- `export fn isUriReserved(b: u8): bool;`
- `export fn decodeUri(allocator: std.mem.Allocator, input: &[]u8): []u8 ! FileUriError;`
- `export fn findLastOnFirstLine(s: &[]u8, needle: u8): usize?;`
- `export fn hasWindowsDriveColon(s: &[]u8): bool;`
- `export fn fileUriToPathWithSep(allocator: std.mem.Allocator, uri: &[]u8, sep: u8): []u8 ! FileUriError;`
- `export fn fileUriToPath(allocator: std.mem.Allocator, uri: &[]u8): []u8 ! FileUriError;`
