[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# xml

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast declarative XML serializer and builder with attributes, CDATA, XML declaration, indentation, and entity escaping

## Install & Import

```bash
cap add xml
```

```cp
import { writeIndent } from "xml";
```

## Core Exported API

- `export error XmlError { ElementClosed, OutOfMemory }`
- `export class Attr`
- `export class DeclarationOptions`
- `export class XmlOptions`
- `export enum XmlNodeKind`
- `export class XmlNode`
- `export class XmlElement`
- `export fn writeIndent(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), indent: &[]u8, depth: usize): !void;`
- `export fn writeAttribute(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), attr: Attr): !void;`
- `export fn writeDeclaration(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), decl: DeclarationOptions, has_indent: bool): !void;`
- `export fn isSingleInlineChild(node: XmlNode): bool;`
- `export fn hasAnyContent(node: XmlNode): bool;`
- `export fn formatNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node: XmlNode, indent: &[]u8, depth: usize, is_last_top: bool): !void;`
- `export fn xml(alloc: std.mem.Allocator, nodes: &[]XmlNode, opts: XmlOptions): ![]u8;`
- `export fn xmlOne(alloc: std.mem.Allocator, node: XmlNode, opts: XmlOptions): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`xml@1.0.1`) (https://github.com/dylang/node-xml), License: MIT
