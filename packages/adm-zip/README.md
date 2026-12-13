[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# adm-zip

> Version: `0.6.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pure CP implementation of ZIP archive creation, manipulation, encryption, and extraction

## Install & Import

```bash
cap add adm-zip
```

```cp
import { isZipBuffer } from "adm-zip";
```

## Core Exported API

- `export class AdmZipOptions`
- `export class AddFileOptions`
- `export class EntryInfo`
- `export class AdmZip`
- `export fn isZipBuffer(buf: &[]u8): bool;`
- `export fn isZipFile(allocator: std.mem.Allocator, path: &[]u8): bool;`
