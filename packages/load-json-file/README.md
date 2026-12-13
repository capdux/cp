[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# load-json-file

> Version: `7.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Read and parse a JSON file with UTF-8 BOM stripping

## Install & Import

```bash
cap add load-json-file
```

```cp
import { parseJsonBuffer } from "load-json-file";
```

## Core Exported API

- `export class LoadJsonOptions`
- `export fn parseJsonBuffer(allocator: std.mem.Allocator, raw: &[]u8, options: LoadJsonOptions): !JsonValue;`
- `export fn loadJsonFileSync(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;`
- `export fn loadJsonFile(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;`
