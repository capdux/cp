[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# parse5-htmlparser2-tree-adapter

> Version: `8.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

htmlparser2 tree adapter for parse5 HTML parser (npm/parse5-htmlparser2-tree-adapter@8.0.2)

## Install & Import

```bash
cap add parse5-htmlparser2-tree-adapter
```

```cp
import { enquoteDoctypeId } from "parse5-htmlparser2-tree-adapter";
```

## Core Exported API

- `export enum DocumentMode`
- `export enum NodeKind`
- `export class Attr`
- `export class SourceLocation`
- `export class DomNode`
- `export fn enquoteDoctypeId(allocator: std.mem.Allocator, id: &[]u8): ![]u8;`
- `export fn serializeDoctypeContent(allocator: std.mem.Allocator, name: &[]u8, publicId: &[]u8, systemId: &[]u8): ![]u8;`
- `export fn isCommentNode(node: &DomNode): bool;`
- `export fn isElementNode(node: &DomNode): bool;`
- `export fn isTextNode(node: &DomNode): bool;`
- `export fn isDocumentTypeNode(node: &DomNode): bool;`
- `export fn createDocument(allocator: std.mem.Allocator): !&mut DomNode;`
- `export fn createDocumentFragment(allocator: std.mem.Allocator): !&mut DomNode;`
- `export fn createElement(allocator: std.mem.Allocator, tagName: &[]u8, namespaceURI: (&[]u8)?, attrs: &[]Attr): !&mut DomNode;`
- `export fn createCommentNode(allocator: std.mem.Allocator, data: &[]u8): !&mut DomNode;`
- `export fn createTextNode(allocator: std.mem.Allocator, value: &[]u8): !&mut DomNode;`
- `export fn appendChild(allocator: std.mem.Allocator, parentNode: &mut DomNode, newNode: &mut DomNode): !void;`
- `export fn insertBefore(allocator: std.mem.Allocator, parentNode: &mut DomNode, newNode: &mut DomNode, referenceNode: &mut DomNode): !void;`
- `export fn setTemplateContent(allocator: std.mem.Allocator, templateElement: &mut DomNode, contentElement: &mut DomNode): !void;`
- `export fn getTemplateContent(templateElement: &DomNode): (&mut DomNode)?;`
- `export fn setDocumentType(allocator: std.mem.Allocator, document: &mut DomNode, name: &[]u8, publicId: &[]u8, systemId: &[]u8): !void;`
- `export fn setDocumentMode(document: &mut DomNode, mode: DocumentMode);`
- `export fn getDocumentMode(document: &DomNode): DocumentMode;`
- `export fn detachNode(node: &mut DomNode);`
- `export fn insertText(allocator: std.mem.Allocator, parentNode: &mut DomNode, text: &[]u8): !void;`
- `export fn insertTextBefore(allocator: std.mem.Allocator, parentNode: &mut DomNode, text: &[]u8, referenceNode: &mut DomNode): !void;`
- `export fn adoptAttributes(allocator: std.mem.Allocator, recipient: &mut DomNode, attrs: &[]Attr): !void;`
- `export fn getFirstChild(node: &DomNode): (&mut DomNode)?;`
- `export fn getChildNodes(node: &DomNode): &[]&mut DomNode;`
- `export fn getParentNode(node: &DomNode): (&mut DomNode)?;`
- `export fn getAttrList(element: &DomNode): &[]Attr;`
- `export fn getTagName(element: &DomNode): &[]u8;`
- `export fn getNamespaceURI(element: &DomNode): (&[]u8)?;`
- `export fn getTextNodeContent(textNode: &DomNode): &[]u8;`
- `export fn getCommentNodeContent(commentNode: &DomNode): &[]u8;`
- `export fn getDocumentTypeNodeName(doctypeNode: &DomNode): &[]u8;`
- `export fn getDocumentTypeNodePublicId(doctypeNode: &DomNode): &[]u8;`
- `export fn getDocumentTypeNodeSystemId(doctypeNode: &DomNode): &[]u8;`
- `export fn setNodeSourceCodeLocation(node: &mut DomNode, location: SourceLocation?);`
- `export fn getNodeSourceCodeLocation(node: &DomNode): SourceLocation?;`
- `export fn updateNodeSourceCodeLocation(node: &mut DomNode, endLocation: SourceLocation);`
