// Type definitions for CP

import { toLowerByte, toUpperByte, startsWith, findByte } from "cap:ascii";
export enum ArgType {
    String = 0,
    Boolean = 1,
    Positional = 2,
    Enum = 3
}

export class ArgDef {
    name: &[]u8,
    kind: ArgType,
    description: &[]u8,
    default_val: (&[]u8)?,
    default_bool: bool?,
    required: bool,
    value_hint: &[]u8,
    aliases: &[]&[]u8,
    options: &[]&[]u8,
    negative_description: &[]u8,
}

export class CommandMeta {
    name: &[]u8,
    version: &[]u8,
    description: &[]u8,
    hidden: bool,
    aliases: &[]&[]u8,
}

export class ParsedEntry {
    key: []u8,
    is_bool: bool,
    bool_val: bool,
    str_val: &[]u8,
}

export class ParsedArgs {
    alloc: std.mem.Allocator,
    positionals: std.ArrayList([]const u8),
    entries: std.ArrayList(ParsedEntry),
    fn init(alloc: std.mem.Allocator): ParsedArgs;
    fn deinit(_: auto);
    fn setEntry(_: auto, key: &[]u8, is_bool: bool, bval: bool, sval: &[]u8): !void;
    fn setString(_: auto, key: &[]u8, val: &[]u8): !void;
    fn setBool(_: auto, key: &[]u8, val: bool): !void;
    fn getString(key: &[]u8): (&[]u8)?;
    fn getBool(key: &[]u8): bool?;
    fn has(key: &[]u8): bool;
}

export class CommandContext {
    raw_args: &[]&[]u8,
    args: &ParsedArgs,
    cmd: &CommandDef,
    data: usize,
}

export class CittyPlugin {
    name: &[]u8,
    setup: CommandHookFn?,
    cleanup: CommandHookFn?,
}

export class SubCommandEntry {
    name: &[]u8,
    cmd: &CommandDef,
}

export class BuiltinFlags {
    help_long: bool,
    help_short: bool,
    version_long: bool,
    version_short: bool,
}

export class RunResult {
    exit_code: i32,
    output: ([]u8)?,
}

export class SubCommandResolution {
    cmd: &CommandDef,
    parent: (&CommandDef)?,
}

export class CommandDef {
    meta: CommandMeta,
    args: &[]ArgDef,
    sub_commands: &[]SubCommandEntry,
    default_sub: (&[]u8)?,
    plugins: &[]CittyPlugin,
    setup: CommandHookFn?,
    run: CommandRunFn?,
    cleanup: CommandHookFn?,
}

export fn isSplitter(c: u8): bool;
export fn camelCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn kebabCase(alloc: std.mem.Allocator, input: &[]u8, joiner: u8): ![]u8;
export fn snakeCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn findArgByFlag(alloc: std.mem.Allocator, flag_name: &[]u8, args_def: &[]ArgDef): usize?;
export fn storeAliases(alloc: std.mem.Allocator, parsed: &mut ParsedArgs, def: ArgDef, is_bool: bool, bval: bool, sval: &[]u8): !void;
export fn parseArgs(alloc: std.mem.Allocator, raw_args: &[]&[]u8, args_def: &[]ArgDef): !ParsedArgs;
export fn findSubCommandIndex(alloc: std.mem.Allocator, raw_args: &[]&[]u8, args_def: &[]ArgDef): usize?;
export fn appendStyled(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8, code: &[]u8, reset: &[]u8, use_color: bool): !void;
export fn formatLineColumns(alloc: std.mem.Allocator, left_cols: &[]&[]u8, right_cols: &[]&[]u8, prefix: &[]u8): ![]u8;
export fn renderValueHint(alloc: std.mem.Allocator, arg: ArgDef): ![]u8;
export fn renderUsage(alloc: std.mem.Allocator, cmd: &CommandDef, parent: (&CommandDef)?, use_color: bool): ![]u8;
export fn defineCommand(def: CommandDef): CommandDef;
export fn defineCittyPlugin(plugin: CittyPlugin): CittyPlugin;
export fn findSubCommandByName(cmd: &CommandDef, name: &[]u8): (&CommandDef)?;
export fn resolveSubCommand(alloc: std.mem.Allocator, cmd: &CommandDef, raw_args: &[]&[]u8, parent: (&CommandDef)?): SubCommandResolution;
export fn resolveBuiltinFlags(cmd: &CommandDef): BuiltinFlags;
export fn runCommand(alloc: std.mem.Allocator, cmd: &CommandDef, raw_args: &[]&[]u8, data: usize): !i32;
export fn runMain(alloc: std.mem.Allocator, cmd: &CommandDef, raw_args: &[]&[]u8): !RunResult;
