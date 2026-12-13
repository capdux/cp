[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# interpret

> Version: `3.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A dictionary of file extensions and associated module loaders

## Install & Import

```bash
cap add interpret
```

```cp
import { endsInJsx } from "interpret";
```

## Core Exported API

- `export enum HookKind`
- `export enum ParserSyntax`
- `export fn endsInJsx(filename: &[]u8): bool;`
- `export fn endsInTs(filename: &[]u8): bool;`
- `export fn endsInTsx(filename: &[]u8): bool;`
- `export fn endsInBabelJs(filename: &[]u8): bool;`
- `export fn endsInBabelJsx(filename: &[]u8): bool;`
- `export fn endsInBabelTs(filename: &[]u8): bool;`
- `export fn endsInBabelTsx(filename: &[]u8): bool;`
- `export fn endsInEsbuildJs(filename: &[]u8): bool;`
- `export fn endsInEsbuildJsx(filename: &[]u8): bool;`
- `export fn endsInEsbuildTs(filename: &[]u8): bool;`
- `export fn endsInEsbuildTsx(filename: &[]u8): bool;`
- `export fn endsInSucraseJs(filename: &[]u8): bool;`
- `export fn endsInSucraseJsx(filename: &[]u8): bool;`
- `export fn endsInSucraseTs(filename: &[]u8): bool;`
- `export fn endsInSucraseTsx(filename: &[]u8): bool;`
- `export fn endsInSwcJs(filename: &[]u8): bool;`
- `export fn endsInSwcJsx(filename: &[]u8): bool;`
- `export fn endsInSwcTs(filename: &[]u8): bool;`
- `export fn endsInSwcTsx(filename: &[]u8): bool;`
- `export fn isNodeModules(cwd: &[]u8, file: &[]u8): bool;`
- `export fn buildEsbuildTarget(alloc: std.mem.Allocator, node_version: &[]u8): ![]u8;`
- `export fn allExtensions(): &[]ExtensionEntry;`
- `export fn allJsVariantExtensions(): &[]&[]u8;`
- `export fn lookupExtension(ext: &[]u8): ExtensionEntry?;`
- `export fn lookupJsVariant(ext: &[]u8): ExtensionEntry?;`
- `export fn isJsVariant(ext: &[]u8): bool;`
- `export fn matchExtensionForFile(filename: &[]u8): ExtensionEntry?;`
