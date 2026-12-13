[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# c12

> Version: `4.0.0-rc.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Smart Config Loader with layered extends, .env interpolation, rc files, env overrides, and watching

## Install & Import

```bash
cap add c12
```

```cp
import { isGigetSource } from "c12";
```

## Core Exported API

- `export class ConfigLayer`
- `export class LoadConfigOptions`
- `export class ResolvedConfig`
- `export enum WatchEventKind`
- `export class UpdateConfigOptions`
- `export class UpdateConfigResult`
- `export fn isGigetSource(source: &[]u8): bool;`
- `export fn emptyConfigObject(): JsonValue;`
- `export fn getJsonField(val: JsonValue, key: &[]u8): JsonValue?;`
- `export fn mergeConfigValues(allocator: std.mem.Allocator, primary: JsonValue, defaults: JsonValue): !JsonValue;`
- `export fn parseConfigJsonc(allocator: std.mem.Allocator, raw: &[]u8): !JsonValue;`
- `export fn parseRcSource(allocator: std.mem.Allocator, raw: &[]u8): !JsonValue;`
- `export fn omitKey(allocator: std.mem.Allocator, obj: JsonValue, drop_key: &[]u8): !JsonValue;`
- `export fn omitDollarKeys(allocator: std.mem.Allocator, obj: JsonValue): !JsonValue;`
- `export fn applyEnvConfig(allocator: std.mem.Allocator, config: JsonValue, env_names: &[]&[]u8): !JsonValue;`
- `export fn joinTwo(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn joinThree(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;`
- `export fn resolveConfigFileCandidate(allocator: std.mem.Allocator, cwd: &[]u8, base_name: &[]u8): !([]u8)?;`
- `export fn hasSeen(seen: &[]&[]u8, path: &[]u8): bool;`
- `export fn loadLayerFromDir(allocator: std.mem.Allocator, dir: &[]u8, cfg_name: &[]u8, opts: LoadConfigOptions, seen: &mut std.ArrayList([]const u8)): !ConfigLayer?;`
- `export fn collectExtendedLayers(allocator: std.mem.Allocator, config: &mut JsonValue, base_dir: &[]u8, cfg_name: &[]u8, opts: LoadConfigOptions, seen: &mut std.ArrayList([]const u8), layers_out: &mut std.ArrayList(ConfigLayer)): !void;`
- `export fn loadConfig(allocator: std.mem.Allocator, opts: LoadConfigOptions): !ResolvedConfig;`
- `export fn mergeEventType(prev: WatchEventKind?, next: WatchEventKind): WatchEventKind?;`
- `export fn updateConfigFile(allocator: std.mem.Allocator, opts: UpdateConfigOptions, new_content: &[]u8): !UpdateConfigResult;`
