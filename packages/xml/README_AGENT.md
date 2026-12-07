# xml@1.0.1 (Agent Quickref)

> Fast declarative XML serializer and builder with attributes, CDATA, XML declaration, indentation, and entity escaping | License: MIT
> Import: `import { ... } from "xml";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum XmlNodeKind`

## Functions
- `export fn writeIndent(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), indent: &[]u8, depth: usize): !void;`
- `export fn writeAttribute(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), attr: Attr): !void;`
- `export fn writeDeclaration(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), decl: DeclarationOptions, has_indent: bool): !void;`
- `export fn isSingleInlineChild(node: XmlNode): bool;`
- `export fn hasAnyContent(node: XmlNode): bool;`
- `export fn formatNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node: XmlNode, indent: &[]u8, depth: usize, is_last_top: bool): !void;`
- `export fn xml(alloc: std.mem.Allocator, nodes: &[]XmlNode, opts: XmlOptions): ![]u8;`
- `export fn xmlOne(alloc: std.mem.Allocator, node: XmlNode, opts: XmlOptions): ![]u8;`
