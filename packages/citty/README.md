[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# citty

> Version: `0.2.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Elegant CLI command/arg definition, parser, usage renderer, and runner in pure CP (UnJS citty)

## Install & Import

```bash
cap add citty
```

```cp
import { isSplitter } from "citty";
```

## Core Exported API

- `export enum ArgType`
- `export class ArgDef`
- `export class CommandMeta`
- `export class ParsedEntry`
- `export class ParsedArgs`
- `export class CommandContext`
- `export class CittyPlugin`
- `export class SubCommandEntry`
- `export class BuiltinFlags`
- `export class RunResult`
- `export class SubCommandResolution`
- `export class CommandDef`
- `export fn isSplitter(c: u8): bool;`
- `export fn camelCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn kebabCase(alloc: std.mem.Allocator, input: &[]u8, joiner: u8): ![]u8;`
- `export fn snakeCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn findArgByFlag(alloc: std.mem.Allocator, flag_name: &[]u8, args_def: &[]ArgDef): usize?;`
- `export fn storeAliases(alloc: std.mem.Allocator, parsed: &mut ParsedArgs, def: ArgDef, is_bool: bool, bval: bool, sval: &[]u8): !void;`
- `export fn parseArgs(alloc: std.mem.Allocator, raw_args: &[]&[]u8, args_def: &[]ArgDef): !ParsedArgs;`
- `export fn findSubCommandIndex(alloc: std.mem.Allocator, raw_args: &[]&[]u8, args_def: &[]ArgDef): usize?;`
- `export fn appendStyled(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, code: &[]u8, reset: &[]u8, use_color: bool): !void;`
- `export fn formatLineColumns(alloc: std.mem.Allocator, left_cols: &[]&[]u8, right_cols: &[]&[]u8, prefix: &[]u8): ![]u8;`
- `export fn renderValueHint(alloc: std.mem.Allocator, arg: ArgDef): ![]u8;`
- `export fn renderUsage(alloc: std.mem.Allocator, cmd: &CommandDef, parent: (&CommandDef)?, use_color: bool): ![]u8;`
- `export fn defineCommand(def: CommandDef): CommandDef;`
- `export fn defineCittyPlugin(plugin: CittyPlugin): CittyPlugin;`
- `export fn findSubCommandByName(cmd: &CommandDef, name: &[]u8): (&CommandDef)?;`
- `export fn resolveSubCommand(alloc: std.mem.Allocator, cmd: &CommandDef, raw_args: &[]&[]u8, parent: (&CommandDef)?): SubCommandResolution;`
- `export fn resolveBuiltinFlags(cmd: &CommandDef): BuiltinFlags;`
- `export fn runCommand(alloc: std.mem.Allocator, cmd: &CommandDef, raw_args: &[]&[]u8, data: usize): !i32;`
- `export fn runMain(alloc: std.mem.Allocator, cmd: &CommandDef, raw_args: &[]&[]u8): !RunResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`citty@0.2.2`) (https://github.com/unjs/citty), License: MIT
