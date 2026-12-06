[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# mdurl

> 版本：`2.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

URL utilities for markdown-it: percent encode, decode, parse, and format (npm mdurl 1:1 port in pure CP)

## 安装与导入

```bash
cap add mdurl
```

```cp
import { isAsciiAlphaNum } from "mdurl";
```

## 核心导出 API

- `export fn isAsciiAlphaNum(ch: u8): bool;`
- `export fn isHexDigit(ch: u8): bool;`
- `export fn hexVal(ch: u8): u8;`
- `export fn toLowerAscii(ch: u8): u8;`
- `export fn isWhitespace(ch: u8): bool;`
- `export fn isProtoChar(ch: u8): bool;`
- `export fn isHostnamePartChar(ch: u8): bool;`
- `export fn containsByte(haystack: &[]u8, needle: u8): bool;`
- `export fn indexOfByte(haystack: &[]u8, needle: u8): usize?;`
- `export fn lastIndexOfByteUpTo(haystack: &[]u8, needle: u8, limit_inclusive: usize): usize?;`
- `export fn trimAsciiWhitespace(input: &[]u8): &[]u8;`
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn appendPercentByte(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), byte: u8): !void;`
- `export fn buildEncodeAllowTable(exclude: &[]u8): [128]bool;`
- `export fn encodeWith(allocator: std.mem.Allocator, input: &[]u8, exclude: &[]u8, keep_escaped: bool): ![]u8;`
- `export fn encode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn buildDecodeExcludeTable(exclude: &[]u8): [128]bool;`
- `export fn parseHexByte(hi: u8, lo: u8): u8;`
- `export fn decodeWith(allocator: std.mem.Allocator, input: &[]u8, exclude: &[]u8): ![]u8;`
- `export fn decode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn isHostlessProtocol(proto: &[]u8): bool;`
- `export fn isSlashedProtocol(proto: &[]u8): bool;`
- `export fn isSlashedProtocolIgnoreCase(proto: &[]u8): bool;`
- `export fn matchProtocol(rest: &[]u8): usize?;`
- `export fn matchesDoubleSlashAuth(rest: &[]u8): bool;`
- `export fn isValidHostnamePart(part: &[]u8, allow_non_ascii: bool): bool;`
- `export fn hostnamePartStartLen(part: &[]u8): usize;`
- `export fn tryParseSimplePath(u: &mut Url, rest: &[]u8): bool;`
- `export fn parse(allocator: std.mem.Allocator, url_str: &[]u8, slashes_denote_host: bool): !Url;`
- `export fn parseDefault(allocator: std.mem.Allocator, url_str: &[]u8): !Url;`
- `export fn format(allocator: std.mem.Allocator, url: Url): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`mdurl@2.1.0`)，许可证：MIT
