[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# escape8259

> 版本：`0.5.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

RFC 8259 compliant JSON string escaping and unescaping — 1:1 pure CP port of crates.io/escape8259

## 安装与导入

```bash
cap add escape8259
```

```cp
import { unescapeErrorMessage } from "escape8259";
```

## 核心导出 API

- `export error UnescapeError { FailedRfc8259Unescape, OutOfMemory }`
- `export class CowStr`
- `export class UnescapeState`
- `export fn unescapeErrorMessage(): &[]u8;`
- `export fn isSafeChar(cp: u21): bool;`
- `export fn isSafeByte(b: u8): bool;`
- `export fn findFirstUnsafe(s: &[]u8): usize?;`
- `export fn appendCodepoint(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;`
- `export fn hexDigitValue(b: u8): u16?;`
- `export fn parseU16(s: &[]u8, pos: &mut usize): !u16;`
- `export fn nextUtf8Scalar(s: &[]u8, pos: &mut usize): !u21;`
- `export fn unescapeInner(state: &mut UnescapeState, s: &[]u8): ![]u8;`
- `export fn unescape(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn unescapeStr(allocator: std.mem.Allocator, s: &[]u8): !CowStr;`
- `export fn unescapeString(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn forceEscapeByte(b: u8, out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;`
- `export fn escape(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeStr(allocator: std.mem.Allocator, s: &[]u8): !CowStr;`
- `export fn escapeString(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`escape8259@0.5.4`)（https://github.com/ericseppanen/escape8259），许可证：MIT
