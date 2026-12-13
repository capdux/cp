[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tsconfck

> Version: `3.1.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utility to find and parse tsconfig.json files with JSONC conversion, extends chains, ${configDir}, references, and caching

## Install & Import

```bash
cap add tsconfck
```

```cp
import { getGlobalIo } from "tsconfck";
```

## Core Exported API

- `export class CachedParseEntry`
- `export class OptPath`
- `export class TSConfckCache`
- `export class TSConfckFindOptions`
- `export class TSConfckFindAllOptions`
- `export class TSConfckParseOptions`
- `export class TSConfckExtendedEntry`
- `export class TSConfckParseResult`
- `export fn getGlobalIo(): std.Io;`
- `export fn findTsConfig(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckFindOptions): !OptPath;`
- `export fn find(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckFindOptions): !OptPath;`
- `export fn findNative(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckFindOptions): !OptPath;`
- `export fn matchesConfigName(name: &[]u8, config_names: &[]&[]u8): bool;`
- `export fn walkDir(allocator: std.mem.Allocator, dir_path: &[]u8, options: TSConfckFindAllOptions, files: &mut std.ArrayList([]u8)): !void;`
- `export fn findAll(allocator: std.mem.Allocator, dir: &[]u8, options: TSConfckFindAllOptions): ![][]u8;`
- `export fn emptyObject(): JsonValue;`
- `export fn isInList(list: &[]&[]u8, key: &[]u8): bool;`
- `export fn isJSConfig(config_file: &[]u8): bool;`
- `export fn applyJsConfigDefaults(allocator: std.mem.Allocator, tsconfig: JsonValue, config_file: &[]u8): !JsonValue;`
- `export fn normalizeTSConfig(allocator: std.mem.Allocator, tsconfig: JsonValue, dir: &[]u8): !JsonValue;`
- `export fn rebasePath(allocator: std.mem.Allocator, value: &[]u8, prepend_path: &[]u8): !&[]u8;`
- `export fn rebaseValue(allocator: std.mem.Allocator, key: &[]u8, value: JsonValue, prepend_path: &[]u8): !JsonValue;`
- `export fn extendTSConfig(allocator: std.mem.Allocator, extending_file: &[]u8, extending_cfg: JsonValue, extended_file: &[]u8, extended_cfg: JsonValue): !JsonValue;`
- `export fn checkCandidateFile(allocator: std.mem.Allocator, candidate: &[]u8): !OptPath;`
- `export fn resolveExtends(allocator: std.mem.Allocator, raw_extended: &[]u8, from_file: &[]u8): ![]u8;`
- `export fn parseFileRaw(allocator: std.mem.Allocator, tsconfig_file: &[]u8): !TSConfckExtendedEntry;`
- `export fn resolveExtendsList(allocator: std.mem.Allocator, ext_val: JsonValue, from_file: &[]u8): ![][]u8;`
- `export fn containsPath(paths: &[]&[]u8, target: &[]u8): bool;`
- `export fn parseExtends(allocator: std.mem.Allocator, result: &mut TSConfckParseResult): !void;`
- `export fn resolveReferencedTSConfigFiles(allocator: std.mem.Allocator, result: TSConfckParseResult, config_name: &[]u8): ![][]u8;`
- `export fn collectStringArray(allocator: std.mem.Allocator, val: JsonValue?): ![]&[]u8;`
- `export fn isIncluded(allocator: std.mem.Allocator, filename: &[]u8, result: TSConfckParseResult): !bool;`
- `export fn resolveSolutionTSConfig(allocator: std.mem.Allocator, filename: &[]u8, result: TSConfckParseResult): !TSConfckParseResult;`
- `export fn parseReferences(allocator: std.mem.Allocator, result: &mut TSConfckParseResult, options: TSConfckParseOptions): !void;`
- `export fn parseTsConfig(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;`
- `export fn parse(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;`
- `export fn parseNative(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;`
