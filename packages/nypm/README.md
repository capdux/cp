[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nypm

> Version: `0.6.12` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unified Package Manager for Node.js — auto-detect npm, yarn, pnpm, bun, deno, aube, nub, upm and build commands

## Install & Import

```bash
cap add nypm
```

```cp
import { findPackageManager } from "nypm";
```

## Core Exported API

- `export class PackageManager`
- `export class ParsedPmField`
- `export class DetectOptions`
- `export class WorkspaceOptions`
- `export class CommandSpec`
- `export class DlxOptions`
- `export class InstallCmdOptions`
- `export class AddCmdOptions`
- `export fn findPackageManager(name: &[]u8): PackageManager?;`
- `export fn isValidPmName(name: &[]u8): bool;`
- `export fn isValidPmSegment(seg: &[]u8): bool;`
- `export fn sanitizeWordChars(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parsePackageManagerField(allocator: std.mem.Allocator, field: &[]u8): !ParsedPmField;`
- `export fn findJsonField(fields: []JsonField, key: &[]u8): JsonValue?;`
- `export fn parseDevEnginesPackageManager(allocator: std.mem.Allocator, dev_engines: JsonValue): !ParsedPmField?;`
- `export fn firstDigits(s: &[]u8): (&[]u8)?;`
- `export fn joinPathBuf(dir: &[]u8, file: &[]u8, buf: []u8): &[]u8;`
- `export fn detectPackageManager(allocator: std.mem.Allocator, cwd: &[]u8, opts: DetectOptions): !PackageManager?;`
- `export fn appendWorkspaceArgs(out: &mut std.ArrayList([]const u8), allocator: std.mem.Allocator, pm_name: &[]u8, opts: WorkspaceOptions): !void;`
- `export fn fmtCommand(allocator: std.mem.Allocator, parts: &[]&[]u8): ![]u8;`
- `export fn dlxArgs(allocator: std.mem.Allocator, pm_name: &[]u8, pkg_name: &[]u8, opts: DlxOptions): ![][]u8;`
- `export fn installDependenciesCommand(allocator: std.mem.Allocator, pm_name: &[]u8, opts: InstallCmdOptions): ![]u8;`
- `export fn needsDenoPrefix(name: &[]u8): bool;`
- `export fn addDependencyCommand(allocator: std.mem.Allocator, pm_name: &[]u8, names: &[]&[]u8, opts: AddCmdOptions): ![]u8;`
- `export fn removeDependencyCommand(allocator: std.mem.Allocator, pm_name: &[]u8, names: &[]&[]u8, opts: AddCmdOptions): ![]u8;`
- `export fn runScriptCommand(allocator: std.mem.Allocator, pm_name: &[]u8, script_name: &[]u8, args: &[]&[]u8): ![]u8;`
- `export fn dlxCommand(allocator: std.mem.Allocator, pm_name: &[]u8, pkg_name: &[]u8, opts: DlxOptions): ![]u8;`
- `export fn doesDependencyExist(cwd: &[]u8, pkg_name: &[]u8): bool;`
- `export fn isDedupeSupported(pm_name: &[]u8): bool;`
- `export fn dedupeCommand(allocator: std.mem.Allocator, pm_name: &[]u8, yarn_v1: bool): ![]u8;`
- `export fn removeLockfiles(cwd: &[]u8, pm: PackageManager);`
