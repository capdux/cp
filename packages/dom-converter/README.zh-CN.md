[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dom-converter

> 版本：`0.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Converts bare objects and arrays into a DOM node tree and markup

## 安装与导入

```bash
cap add dom-converter
```

```cp
import { isNameStart } from "dom-converter";
```

## 核心导出 API

- `export enum DomNodeType`
- `export fn isNameStart(c: u8): bool;`
- `export fn isNameChar(c: u8): bool;`
- `export fn isValidName(s: &[]u8): bool;`
- `export fn numberToText(alloc: std.mem.Allocator, n: f64): ![]u8;`
- `export fn toNode(alloc: std.mem.Allocator, val: JsonValue): JsonValue ! AnyErr;`
- `export fn sanitize(alloc: std.mem.Allocator, val: JsonValue): JsonValue ! AnyErr;`
- `export fn parseTag(alloc: std.mem.Allocator, spec: &[]u8): !ParsedTag;`
- `export fn makeTextNode(alloc: std.mem.Allocator, text: &[]u8): !&mut DomNode;`
- `export fn convertArray(alloc: std.mem.Allocator, arr: &[]JsonValue, parent: (&mut DomNode)?): []&mut DomNode ! AnyErr;`
- `export fn saneObjectToDom(alloc: std.mem.Allocator, sane: JsonValue): ![]&mut DomNode;`
- `export fn objectToDom(alloc: std.mem.Allocator, obj: JsonValue): ![]&mut DomNode;`
- `export fn writeNodeMarkup(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node: &DomNode): void ! AnyErr;`
- `export fn domToMarkup(alloc: std.mem.Allocator, nodes: &[]&mut DomNode): ![]u8;`
- `export fn object2markup(alloc: std.mem.Allocator, obj: JsonValue): ![]u8;`
