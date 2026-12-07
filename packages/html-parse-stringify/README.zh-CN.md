[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# html-parse-stringify

> 版本：`4.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parses well-formed HTML (meaning all tags closed) into an AST and back. quickly.

## 安装与导入

```bash
cap add html-parse-stringify
```

```cp
import { isVoidElement } from "html-parse-stringify";
```

## 核心导出 API

- `export enum NodeType`
- `export fn isVoidElement(name: &[]u8): bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn isWhitespaceOnly(s: &[]u8): bool;`
- `export fn isTagStartChar(c: u8): bool;`
- `export fn isRawTextTag(name: &[]u8): bool;`
- `export fn sliceContainsName(list: &[]&[]u8, name: &[]u8): bool;`
- `export fn extractTagName(tag: &[]u8): (&[]u8)?;`
- `export fn isUnquotedAttrChar(c: u8): bool;`
- `export fn parseTag(allocator: std.mem.Allocator, tag: &[]u8): !&mut ASTNode;`
- `export fn findNextTagMatch(html: &[]u8, start_pos: usize): TagMatch?;`
- `export fn replaceSentinelInPlace(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn restoreSentinels(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): !bool;`
- `export fn countChar(s: &[]u8, ch: u8): usize;`
- `export fn isTagAllowed(name: &[]u8, options: ParseOptions): bool;`
- `export fn parse(allocator: std.mem.Allocator, html_input: &[]u8, options: ParseOptions): !Document;`
- `export fn appendAttrString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), attrs: &[]Attr): !bool;`
- `export fn appendStringifyNode(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), node: &ASTNode): !bool;`
- `export fn stringify(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): ![]u8;`
