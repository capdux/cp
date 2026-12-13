[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-module

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if a JavaScript source string contains ES6 module import/export syntax

## Install & Import

```bash
cap add is-module
```

```cp
import { isWs } from "is-module";
```

## Core Exported API

- `export fn isWs(c: u8): bool;`
- `export fn isBoundaryChar(c: u8): bool;`
- `export fn isIdentStart(c: u8): bool;`
- `export fn isIdentContinue(c: u8): bool;`
- `export fn skipSpaces(src: &[]u8, start: usize): usize;`
- `export fn matchesImportStmt(src: &[]u8, pos: usize): bool;`
- `export fn matchesExportStmt(src: &[]u8, pos: usize): bool;`
- `export fn isModule(source: &[]u8): bool;`
