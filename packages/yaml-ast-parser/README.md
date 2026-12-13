[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# yaml-ast-parser

> Version: `0.0.43` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

YAML 1.2 AST parser with source offsets, scalar/mapping/sequence/anchor/alias nodes, scalar inference, and dumper

## Install & Import

```bash
cap add yaml-ast-parser
```

```cp
import { parse } from "yaml-ast-parser";
```

## Core Exported API

- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !(&mut YAMLNode)?;`
- `export fn parseSafe(allocator: std.mem.Allocator, input: &[]u8): !(&mut YAMLNode)?;`
- `export fn parseAll(allocator: std.mem.Allocator, input: &[]u8): ![]&mut YAMLNode;`
- `export fn parseSafeAll(allocator: std.mem.Allocator, input: &[]u8): ![]&mut YAMLNode;`
- `export fn stringify(allocator: std.mem.Allocator, node: &YAMLNode): ![]u8;`
- `export fn stringifySafe(allocator: std.mem.Allocator, node: &YAMLNode): ![]u8;`
- `export fn stringifyAll(allocator: std.mem.Allocator, docs: &[]&mut YAMLNode): ![]u8;`
- `export fn inferScalarType(node: (&mut YAMLNode)?): ScalarType;`
- `export fn parseBool(s: &[]u8): !bool;`
- `export fn parseInt(s: &[]u8): !i64;`
- `export fn parseFloat(s: &[]u8): !f64;`
- `export fn parseIsoTimestamp(s: &[]u8): !YamlTimestamp;`
- `export fn decodeYamlBinary(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn encodeYamlBinary(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn nodeAtOffset(root: &mut YAMLNode, offset: i64): (&mut YAMLNode)?;`
- `export fn lookupByPath(root: &mut YAMLNode, path: &[]&[]u8): (&mut YAMLNode)?;`
- `export fn cloneAst(allocator: std.mem.Allocator, src: &YAMLNode): !&mut YAMLNode;`
- `export fn equalAst(a: &YAMLNode, b: &YAMLNode): bool;`
- `export fn checkOffsets(root: &YAMLNode, input_len: usize): bool;`
- `export fn mergeKeys(allocator: std.mem.Allocator, map_node: &YAMLNode): !&mut YAMLNode;`
- `export fn parseRegExp(data: &[]u8): !ParsedRegExp;`
- `export fn formatInt(allocator: std.mem.Allocator, val: i64, style: IntFormatStyle): ![]u8;`
- `export fn formatTimestamp(allocator: std.mem.Allocator, ts: YamlTimestamp): ![]u8;`
- `export fn astToJson(allocator: std.mem.Allocator, root: &mut YAMLNode): ![]u8;`
- `export fn astToPrettyJson(allocator: std.mem.Allocator, root: &mut YAMLNode, indent_spaces: usize): ![]u8;`
- `export fn formatDiagnostics(allocator: std.mem.Allocator, root: &YAMLNode, compact: bool): ![]u8;`
