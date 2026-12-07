[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fast-querystring

> 版本：`1.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A fast alternative to legacy querystring module

## 安装与导入

```bash
cap add fast-querystring
```

```cp
import { appendHexByte } from "fast-querystring";
```

## 核心导出 API

- `export enum PrimitiveKind`
- `export fn appendHexByte(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), byte: u8): !void;`
- `export fn encodeString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn fastDecode(allocator: std.mem.Allocator, input: &[]u8): !([]u8)?;`
- `export fn replacePlusWithSpace(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedQuery;`
- `export fn getAsPrimitive(allocator: std.mem.Allocator, value: PrimitiveValue): ![]u8;`
- `export fn stringify(allocator: std.mem.Allocator, entries: &[]QueryInputEntry): ![]u8;`
