[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# find-up-simple

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Find a file or directory by walking up parent directories

## Install & Import

```bash
cap add find-up-simple
```

```cp
import { toPath } from "find-up-simple";
```

## Core Exported API

- `export enum EntryType`
- `export class FindUpOptions`
- `export fn toPath(url_or_path: &[]u8): &[]u8;`
- `export fn pathRoot(directory: &[]u8): &[]u8;`
- `export fn matchesEntry(file_path: &[]u8, entry_type: EntryType): bool;`
- `export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;`
- `export fn findUp(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;`
