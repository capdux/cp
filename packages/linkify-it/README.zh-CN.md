[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# linkify-it

> 版本：`6.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Links recognition library with full Unicode support (linkify-it 1:1 port in pure CP)

## 安装与导入

```bash
cap add linkify-it
```

```cp
import { decodeUtf8At } from "linkify-it";
```

## 核心导出 API

- `export enum SchemaKind`
- `export fn decodeUtf8At(s: &[]u8, pos: usize): Utf8Char;`
- `export fn prevUtf8Char(s: &[]u8, pos: usize): Utf8Char;`
- `export fn isZCc(cp: u21): bool;`
- `export fn isZPCc(cp: u21): bool;`
- `export fn isTextSep(cp: u21): bool;`
- `export fn isPseudoLetter(cp: u21): bool;`
- `export fn isMailChar(c: u8): bool;`
- `export fn scanIpv4(s: &[]u8, start: usize): usize;`
- `export fn scanIpv6Bracketed(s: &[]u8, start: usize, mail_prefix: bool): usize;`
- `export fn scanAuth(s: &[]u8, start: usize): usize;`
- `export fn scanPort(s: &[]u8, start: usize): usize;`
- `export fn scanDomainLabel(s: &[]u8, start: usize): usize;`
- `export fn checkHostTerminator(s: &[]u8, pos: usize, triple_dash: bool): bool;`
- `export fn scanDomainHost(s: &[]u8, start: usize, min_dots: usize, max_dots: usize): struct { len: usize, last_label: []const u8 };`
- `export fn scanNestedPair(s: &[]u8, start: usize, open: u8, close: u8, depth: usize): usize;`
- `export fn scanPath(s: &[]u8, start: usize, max_len: usize, triple_dash: bool): usize;`
- `export fn scanMailName(s: &[]u8, start: usize): usize;`
- `export fn unpackDefaultTlds(alloc: std.mem.Allocator): ![][]u8;`
- `export fn linkifyit(alloc: std.mem.Allocator, opts: LinkifyOptions): !LinkifyIt;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`linkify-it@6.1.0`)，许可证：MIT
