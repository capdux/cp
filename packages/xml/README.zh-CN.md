[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# xml

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast declarative XML serializer and builder with attributes, CDATA, XML declaration, indentation, and entity escaping

## 安装与导入

```bash
cap add xml
```

```cp
import { writeIndent } from "xml";
```

## 核心导出 API

- `export enum XmlNodeKind`
- `export fn writeIndent(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), indent: &[]u8, depth: usize): !void;`
- `export fn writeAttribute(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), attr: Attr): !void;`
- `export fn writeDeclaration(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), decl: DeclarationOptions, has_indent: bool): !void;`
- `export fn isSingleInlineChild(node: XmlNode): bool;`
- `export fn hasAnyContent(node: XmlNode): bool;`
- `export fn formatNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node: XmlNode, indent: &[]u8, depth: usize, is_last_top: bool): !void;`
- `export fn xml(alloc: std.mem.Allocator, nodes: &[]XmlNode, opts: XmlOptions): ![]u8;`
- `export fn xmlOne(alloc: std.mem.Allocator, node: XmlNode, opts: XmlOptions): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`xml@1.0.1`)，许可证：MIT
