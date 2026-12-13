[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# macro-rules-attribute

> Version: `0.2.3` | License: `Apache-2.0 OR MIT OR Zlib` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Use declarative macro_rules! macros as #[apply(...)] attributes and #[derive(...)] helpers (migrated from crates.io/macro_rules_attribute)

## Install & Import

```bash
cap add macro-rules-attribute
```

```cp
import { expandApply } from "macro-rules-attribute";
```

## Core Exported API

- `export enum InvocationKind`
- `export class MacroTarget`
- `export class AttributeAlias`
- `export class AliasRegistry`
- `export class ParsedSourceAttr`
- `export fn expandApply(allocator: std.mem.Allocator, attr_args: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn expandMacroRulesAttribute(allocator: std.mem.Allocator, attr_args: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn expandDerive(allocator: std.mem.Allocator, derive_list: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn parseTargetList(allocator: std.mem.Allocator, raw: &[]u8): !std.ArrayListUnmanaged(MacroTarget);`
- `export fn expandApplyChain(allocator: std.mem.Allocator, macro_paths: &[]&[]u8, item_src: &[]u8): ![]u8;`
- `export fn parseLeadingMacroAttr(src: &[]u8): ParsedSourceAttr?;`
- `export fn isValidRustPath(path_str: &[]u8): bool;`
- `export fn stripTrailingBang(raw: &[]u8): &[]u8;`
- `export fn expandSource(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn hasMacroRulesAttr(src: &[]u8): bool;`
- `export fn countMacroInvocations(expanded: &[]u8): usize;`
- `export fn wrapInAnonymousConst(allocator: std.mem.Allocator, body: &[]u8): ![]u8;`
- `export fn generateReexport(allocator: std.mem.Allocator, macro_name: &[]u8): ![]u8;`
- `export fn validateMacroList(allocator: std.mem.Allocator, raw_list: &[]u8): bool;`
- `export fn isIdentChar(ch: u8): bool;`
- `export fn skipWs(s: &[]u8, start: usize): usize;`
- `export fn findClosingBracket(s: &[]u8, open_idx: usize): usize?;`
- `export fn formatApplyAttr(allocator: std.mem.Allocator, macro_path: &[]u8): ![]u8;`
- `export fn formatDeriveAttr(allocator: std.mem.Allocator, derive_list: &[]u8): ![]u8;`
- `export fn normalizeMacroPath(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn pathSegmentCount(path_str: &[]u8): usize;`
- `export fn macroBaseName(path_str: &[]u8): &[]u8;`
- `export fn isBuiltinAttrName(name: &[]u8): bool;`
- `export fn joinMacroList(allocator: std.mem.Allocator, names: &[]&[]u8): ![]u8;`
- `export fn hasDeriveExpansion(expanded: &[]u8, macro_name: &[]u8): bool;`
- `export fn hasExtraArgs(target: MacroTarget): bool;`
- `export fn applyAliasAndMacro(allocator: std.mem.Allocator, alias: AttributeAlias, macro_path: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn errorDescription(err_code: MacroAttrError): &[]u8;`
