[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# url-parse

> 版本：`1.5.10` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Small footprint URL parser that works seamlessly across Node.js and browser environments (url-parse 1:1 port in pure CP)

## 安装与导入

```bash
cap add url-parse
```

```cp
import { trimLeft } from "url-parse";
```

## 核心导出 API

- `export enum UrlPart`
- `export fn trimLeft(str: &[]u8): &[]u8;`
- `export fn stripCrHtLf(allocator: std.mem.Allocator, str: &[]u8): !&[]u8;`
- `export fn isSpecial(scheme: &[]u8): bool;`
- `export fn isAlpha(c: u8): bool;`
- `export fn isSchemeChar(c: u8): bool;`
- `export fn isWindowsDriveLetter(s: &[]u8): bool;`
- `export fn hasSlashesPrefix(href: &[]u8): bool;`
- `export fn toLowerAlloc(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;`
- `export fn replaceBackslashes(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;`
- `export fn encodeComponentAlloc(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;`
- `export fn decodeThenEncodeAlloc(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;`
- `export fn parsePortU16(port_str: &[]u8): u16;`
- `export fn isPortRequiredStr(port_str: &[]u8, protocol: &[]u8): bool;`
- `export fn hasTrailingPort(s: &[]u8): usize?;`
- `export fn hasNonEmptyTrailingPort(s: &[]u8): usize?;`
- `export fn extractProtocol(allocator: std.mem.Allocator, raw_address: &[]u8, base_protocol: &[]u8): !ProtocolExtract;`
- `export fn resolvePath(allocator: std.mem.Allocator, relative: &[]u8, base: &[]u8): !&[]u8;`
- `export fn parse(allocator: std.mem.Allocator, address: &[]u8): !Url;`
- `export fn parseWithBase(allocator: std.mem.Allocator, address: &[]u8, base: &Url): !Url;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`url-parse@1.5.10`)，许可证：MIT
