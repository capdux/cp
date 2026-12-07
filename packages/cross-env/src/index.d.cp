// Type definitions for CP

import { isAlphanumeric } from "cap:ascii";
export class EnvEntry {
    key: &[]u8,
    value: &[]u8,
}

export class CrossEnvOptions {
    shell: bool,
    is_windows: bool,
}

export class ParsedCommand {
    env_setters: []EnvEntry,
    command: (&[]u8)?,
    command_args: []&[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CrossEnvPlan {
    env: std.StringHashMap([]u8),
    command: ([]u8)?,
    command_args: [][]u8,
    shell: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isWindows(): bool;
export fn isWordChar(c: u8): bool;
export fn isPathLikeVar(name: &[]u8): bool;
export class VarRef {
    name: &[]u8,
    end: usize,
}

export fn scanVarRef(s: &[]u8, dollar_pos: usize): VarRef?;
export fn replaceListDelimiters(alloc: std.mem.Allocator, var_value: &[]u8, var_name: &[]u8, win: bool): ![]u8;
export fn resolveEnvVars(alloc: std.mem.Allocator, var_value: &[]u8, env: &std.StringHashMap([]const u8)): ![]u8;
export fn varValueConvert(alloc: std.mem.Allocator, original_value: &[]u8, original_name: &[]u8, env: &std.StringHashMap([]const u8), win: bool): ![]u8;
export fn normalizeWindowsPath(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn commandConvert(alloc: std.mem.Allocator, command: &[]u8, env: &std.StringHashMap([]const u8), normalize: bool, win: bool): ![]u8;
export fn unescapeArg(alloc: std.mem.Allocator, a: &[]u8): ![]u8;
export fn parseCommand(alloc: std.mem.Allocator, args: &[]&[]u8): !ParsedCommand;
export fn normalizeExitCode(code: i32?, signal: (&[]u8)?): i32;
export fn buildCrossEnv(alloc: std.mem.Allocator, args: &[]&[]u8, base_env: &std.StringHashMap([]const u8), opts: CrossEnvOptions): !CrossEnvPlan;
