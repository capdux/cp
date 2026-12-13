[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# load-tsconfig

> Version: `0.2.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Load tsconfig.json with JSONC stripping and extends resolution (npm load-tsconfig 1:1 port in pure CP)

## Install & Import

```bash
cap add load-tsconfig
```

```cp
import { emptyObject } from "load-tsconfig";
```

## Core Exported API

- `export class TsConfigResult`
- `export fn emptyObject(): JsonValue;`
- `export fn jsoncParse(allocator: std.mem.Allocator, raw: &[]u8): JsonValue;`
- `export fn joinDup(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ([]u8)?;`
- `export fn checkFileOrJson(allocator: std.mem.Allocator, candidate: &[]u8): ([]u8)?;`
- `export fn findUp(allocator: std.mem.Allocator, name: &[]u8, start_dir: &[]u8, stop_dir: (&[]u8)?): ([]u8)?;`
- `export fn resolveTsConfigFromFile(allocator: std.mem.Allocator, cwd: &[]u8, filename: &[]u8): ([]u8)?;`
- `export fn resolveTsConfigFromExtends(allocator: std.mem.Allocator, cwd: &[]u8, name: &[]u8): ([]u8)?;`
- `export fn findField(fields: []JsonField, key: &[]u8): JsonValue?;`
- `export fn mergeFields(allocator: std.mem.Allocator, base: []JsonField, over: []JsonField, drop_extends: bool): JsonValue;`
- `export fn mergeConfigs(allocator: std.mem.Allocator, base: JsonValue, over: JsonValue, drop_extends: bool): JsonValue;`
- `export fn resolveBaseUrl(allocator: std.mem.Allocator, data: JsonValue, config_dir: &[]u8): JsonValue;`
- `export fn loadTsConfigInternal(allocator: std.mem.Allocator, dir: &[]u8, name: &[]u8, is_extends: bool, depth: usize): TsConfigResult?;`
- `export fn loadTsConfig(allocator: std.mem.Allocator, dir: &[]u8, name: (&[]u8)?): TsConfigResult?;`
