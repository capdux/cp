[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cross-env

> Version: `10.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Run scripts that set and use environment variables across platforms (npm cross-env 1:1 port in pure CP)

## Install & Import

```bash
cap add cross-env
```

```cp
import { isWindows } from "cross-env";
```

## Core Exported API

- `export class EnvEntry`
- `export class CrossEnvOptions`
- `export class ParsedCommand`
- `export class CrossEnvPlan`
- `export class VarRef`
- `export fn isWindows(): bool;`
- `export fn isWordChar(c: u8): bool;`
- `export fn isPathLikeVar(name: &[]u8): bool;`
- `export fn scanVarRef(s: &[]u8, dollar_pos: usize): VarRef?;`
- `export fn replaceListDelimiters(alloc: std.mem.Allocator, var_value: &[]u8, var_name: &[]u8, win: bool): ![]u8;`
- `export fn resolveEnvVars(alloc: std.mem.Allocator, var_value: &[]u8, env: &std.StringHashMap([]const u8)): ![]u8;`
- `export fn varValueConvert(alloc: std.mem.Allocator, original_value: &[]u8, original_name: &[]u8, env: &std.StringHashMap([]const u8), win: bool): ![]u8;`
- `export fn normalizeWindowsPath(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn commandConvert(alloc: std.mem.Allocator, command: &[]u8, env: &std.StringHashMap([]const u8), normalize: bool, win: bool): ![]u8;`
- `export fn unescapeArg(alloc: std.mem.Allocator, a: &[]u8): ![]u8;`
- `export fn parseCommand(alloc: std.mem.Allocator, args: &[]&[]u8): !ParsedCommand;`
- `export fn normalizeExitCode(code: i32?, signal: (&[]u8)?): i32;`
- `export fn buildCrossEnv(alloc: std.mem.Allocator, args: &[]&[]u8, base_env: &std.StringHashMap([]const u8), opts: CrossEnvOptions): !CrossEnvPlan;`
