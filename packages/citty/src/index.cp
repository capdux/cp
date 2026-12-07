// Source: npm/citty@0.2.2 (https://github.com/unjs/citty, MIT) | Upstream LOC: 425 -> CP LOC: 450 (105.9%)
const std = @import("std");
import { toLowerByte, toUpperByte, startsWith, findByte } from "cap:ascii";

pub const CLIError = error{
    MissingRequiredArg, MissingRequiredPositional, InvalidEnumValue,
    UnknownCommand, DefaultConflict, NoCommand, NoVersion, OutOfMemory,
};

pub enum ArgType: u8 { String = 0, Boolean = 1, Positional = 2, Enum = 3 }

pub struct ArgDef {
    pub name: []const u8,
    pub kind: ArgType = .String,
    pub description: []const u8 = "",
    pub default_val: ([]const u8)? = null,
    pub default_bool: bool? = null,
    pub required: bool = false,
    pub value_hint: []const u8 = "",
    pub aliases: []const []const u8 = &.{},
    pub options: []const []const u8 = &.{},
    pub negative_description: []const u8 = "",
}

pub struct CommandMeta {
    pub name: []const u8 = "",
    pub version: []const u8 = "",
    pub description: []const u8 = "",
    pub hidden: bool = false,
    pub aliases: []const []const u8 = &.{},
}

pub struct ParsedEntry { pub key: []u8, pub is_bool: bool, pub bool_val: bool, pub str_val: []const u8 }

pub struct ParsedArgs {
    pub alloc: std.mem.Allocator,
    pub positionals: std.ArrayList([]const u8),
    pub entries: std.ArrayList(ParsedEntry),

    pub static fn init(alloc: std.mem.Allocator): ParsedArgs {
        return ParsedArgs { alloc: alloc, positionals: std.ArrayList([]const u8).empty, entries: std.ArrayList(ParsedEntry).empty };
    }
    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) _.alloc.free(_.entries.items[i].key);
        _.entries.deinit(_.alloc);
        _.positionals.deinit(_.alloc);
    }
    pub fn setEntry(*_, key: []const u8, is_bool: bool, bval: bool, sval: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].is_bool = is_bool;
                _.entries.items[i].bool_val = bval;
                _.entries.items[i].str_val = sval;
                return;
            }
        }
        try _.entries.append(_.alloc, ParsedEntry { key: try _.alloc.dupe(u8, key), is_bool: is_bool, bool_val: bval, str_val: sval });
    }
    pub fn setString(*_, key: []const u8, val: []const u8): !void { try _.setEntry(key, false, false, val); }
    pub fn setBool(*_, key: []const u8, val: bool): !void { try _.setEntry(key, true, val, ""); }
    pub fn getString(key: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) if (std.mem.eql(u8, _.entries.items[i].key, key) && !_.entries.items[i].is_bool) return _.entries.items[i].str_val;
        return null;
    }
    pub fn getBool(key: []const u8): bool? {
        for (i of 0.._.entries.items.len) if (std.mem.eql(u8, _.entries.items[i].key, key) && _.entries.items[i].is_bool) return _.entries.items[i].bool_val;
        return null;
    }
    pub fn has(key: []const u8): bool {
        for (i of 0.._.entries.items.len) if (std.mem.eql(u8, _.entries.items[i].key, key)) return true;
        return false;
    }
}

pub struct CommandContext { pub raw_args: []const []const u8, pub args: *const ParsedArgs, pub cmd: *const CommandDef, pub data: usize = 0 }
pub type CommandRunFn = fn (*const CommandContext): i32;
pub type CommandHookFn = fn (*const CommandContext): void;
pub struct CittyPlugin { pub name: []const u8 = "", pub setup: CommandHookFn? = null, pub cleanup: CommandHookFn? = null }
pub struct SubCommandEntry { pub name: []const u8, pub cmd: *const CommandDef }
pub struct BuiltinFlags { pub help_long: bool = true, pub help_short: bool = true, pub version_long: bool = true, pub version_short: bool = true }
pub struct RunResult { pub exit_code: i32 = 0, pub output: ([]u8)? = null }
pub struct SubCommandResolution { pub cmd: *const CommandDef, pub parent: (*const CommandDef)? }

pub struct CommandDef {
    pub meta: CommandMeta = CommandMeta {},
    pub args: []const ArgDef = &.{},
    pub sub_commands: []const SubCommandEntry = &.{},
    pub default_sub: ([]const u8)? = null,
    pub plugins: []const CittyPlugin = &.{},
    pub setup: CommandHookFn? = null,
    pub run: CommandRunFn? = null,
    pub cleanup: CommandHookFn? = null,
}

fn isSplitter(c: u8): bool { return c == '-' || c == '_' || c == '/' || c == '.'; }

pub fn camelCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let cap_next = false;
    for (i of 0..input.len) {
        const c = input[i];
        if (isSplitter(c)) { if (out.items.len > 0) cap_next = true; continue; }
        if (out.items.len == 0) try out.append(alloc, toLowerByte(c))
        else if (cap_next) { try out.append(alloc, toUpperByte(c)); cap_next = false; }
        else try out.append(alloc, c);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn kebabCase(alloc: std.mem.Allocator, input: []const u8, joiner: u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    for (i of 0..input.len) {
        const c = input[i];
        if (isSplitter(c)) { if (out.items.len > 0 && out.items[out.items.len - 1] != joiner) try out.append(alloc, joiner); continue; }
        if (c >= 'A' && c <= 'Z' && out.items.len > 0 && out.items[out.items.len - 1] != joiner) {
            const prev = input[i - 1];
            if (!(prev >= 'A' && prev <= 'Z') && !isSplitter(prev)) try out.append(alloc, joiner);
        }
        try out.append(alloc, toLowerByte(c));
    }
    return try out.toOwnedSlice(alloc);
}

pub fn snakeCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 { return kebabCase(alloc, input, '_'); }

fn findArgByFlag(alloc: std.mem.Allocator, flag_name: []const u8, args_def: []const ArgDef): usize? {
    const norm_flag = camelCase(alloc, flag_name) catch return null;
    defer alloc.free(norm_flag);
    for (i of 0..args_def.len) {
        const def = args_def[i];
        if (def.kind == .Positional) continue;
        if (std.mem.eql(u8, def.name, flag_name)) return i;
        const norm_def = camelCase(alloc, def.name) catch continue;
        const eq = std.mem.eql(u8, norm_def, norm_flag);
        alloc.free(norm_def);
        if (eq) return i;
        for (j of 0..def.aliases.len) if (std.mem.eql(u8, def.aliases[j], flag_name)) return i;
    }
    return null;
}

fn storeAliases(alloc: std.mem.Allocator, parsed: *ParsedArgs, def: ArgDef, is_bool: bool, bval: bool, sval: []const u8): !void {
    try parsed.setEntry(def.name, is_bool, bval, sval);
    for (j of 0..def.aliases.len) try parsed.setEntry(def.aliases[j], is_bool, bval, sval);
    const cc = try camelCase(alloc, def.name);
    defer alloc.free(cc);
    if (!std.mem.eql(u8, cc, def.name)) try parsed.setEntry(cc, is_bool, bval, sval);
    const kc = try kebabCase(alloc, def.name, '-');
    defer alloc.free(kc);
    if (!std.mem.eql(u8, kc, def.name)) try parsed.setEntry(kc, is_bool, bval, sval);
}

pub fn parseArgs(alloc: std.mem.Allocator, raw_args: []const []const u8, args_def: []const ArgDef): !ParsedArgs {
    let parsed = ParsedArgs.init(alloc);
    errdefer parsed.deinit();
    for (i of 0..args_def.len) {
        const def = args_def[i];
        if (def.kind == .Boolean) { if (b := def.default_bool) try storeAliases(alloc, &parsed, def, true, b, ""); }
        else if (def.kind != .Positional) { if (s := def.default_val) try storeAliases(alloc, &parsed, def, false, false, s); }
    }
    let i: usize = 0;
    let passthrough = false;
    while (i < raw_args.len) {
        const arg = raw_args[i];
        if (passthrough) { try parsed.positionals.append(alloc, arg); i += 1; continue; }
        if (std.mem.eql(u8, arg, "--")) { passthrough = true; i += 1; continue; }
        if (startsWith(arg, "--no-") && arg.len > 5) {
            const flag_name = arg[5..];
            if (idx := findArgByFlag(alloc, flag_name, args_def)) try storeAliases(alloc, &parsed, args_def[idx], true, false, "")
            else try parsed.setBool(flag_name, false);
            i += 1;
            continue;
        }
        if (startsWith(arg, "--") && arg.len > 2) {
            const body = arg[2..];
            const eq_pos = findByte(body, '=', 0);
            const flag_name = if (eq_pos != null) body[0..eq_pos.?] else body;
            const inline_val: ([]const u8)? = if (eq_pos != null) body[(eq_pos.? + 1)..] else null;
            if (idx := findArgByFlag(alloc, flag_name, args_def)) {
                const def = args_def[idx];
                if (def.kind == .Boolean) {
                    const bval = if (iv := inline_val) !std.mem.eql(u8, iv, "false") else true;
                    try storeAliases(alloc, &parsed, def, true, bval, "");
                } else {
                    let sval: []const u8 = "";
                    if (iv := inline_val) { sval = iv; } else if (i + 1 < raw_args.len) { i += 1; sval = raw_args[i]; }
                    try storeAliases(alloc, &parsed, def, false, false, sval);
                }
            } else if (iv := inline_val) { try parsed.setString(flag_name, iv); } else { try parsed.setBool(flag_name, true); }
            i += 1;
            continue;
        }
        if (startsWith(arg, "-") && arg.len > 1) {
            const short_name = arg[1..];
            if (idx := findArgByFlag(alloc, short_name, args_def)) {
                const def = args_def[idx];
                if (def.kind == .Boolean) { try storeAliases(alloc, &parsed, def, true, true, ""); }
                else {
                    let sval: []const u8 = "";
                    if (i + 1 < raw_args.len) { i += 1; sval = raw_args[i]; }
                    try storeAliases(alloc, &parsed, def, false, false, sval);
                }
            } else { try parsed.setBool(short_name, true); }
            i += 1;
            continue;
        }
        try parsed.positionals.append(alloc, arg);
        i += 1;
    }
    let pos_idx: usize = 0;
    for (k of 0..args_def.len) {
        const def = args_def[k];
        if (def.kind == .Positional) {
            if (pos_idx < parsed.positionals.items.len) { try parsed.setString(def.name, parsed.positionals.items[pos_idx]); pos_idx += 1; }
            else if (def.default_val == null && def.required) return CLIError.MissingRequiredPositional
            else if (dv := def.default_val) try parsed.setString(def.name, dv);
        } else if (def.kind == .Enum) {
            if (val := parsed.getString(def.name)) {
                if (def.options.len > 0) {
                    let ok = false;
                    for (m of 0..def.options.len) if (std.mem.eql(u8, def.options[m], val)) { ok = true; break; }
                    if (!ok) return CLIError.InvalidEnumValue;
                }
            } else if (def.required) return CLIError.MissingRequiredArg;
        } else if (def.required && !parsed.has(def.name)) return CLIError.MissingRequiredArg;
    }
    return parsed;
}

pub fn findSubCommandIndex(alloc: std.mem.Allocator, raw_args: []const []const u8, args_def: []const ArgDef): usize? {
    let i: usize = 0;
    while (i < raw_args.len) {
        const arg = raw_args[i];
        if (std.mem.eql(u8, arg, "--")) return null;
        if (startsWith(arg, "-")) {
            if (findByte(arg, '=', 0) == null) {
                const name = if (startsWith(arg, "--")) arg[2..] else arg[1..];
                if (idx := findArgByFlag(alloc, name, args_def)) if (args_def[idx].kind == .String || args_def[idx].kind == .Enum) i += 1;
            }
            i += 1;
            continue;
        }
        return i;
    }
    return null;
}

fn appendStyled(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, code: []const u8, reset: []const u8, use_color: bool): !void {
    if (use_color) {
        try out.appendSlice(alloc, "\x1b["); try out.appendSlice(alloc, code); try out.append(alloc, 'm');
        try out.appendSlice(alloc, text);
        try out.appendSlice(alloc, "\x1b["); try out.appendSlice(alloc, reset); try out.append(alloc, 'm');
    } else try out.appendSlice(alloc, text);
}

pub fn formatLineColumns(alloc: std.mem.Allocator, left_cols: []const []const u8, right_cols: []const []const u8, prefix: []const u8): ![]u8 {
    let max_left: usize = 0;
    for (i of 0..left_cols.len) if (left_cols[i].len > max_left) max_left = left_cols[i].len;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    for (i of 0..left_cols.len) {
        if (i > 0) try out.append(alloc, '\n');
        try out.appendSlice(alloc, prefix);
        for (p of 0..(max_left - left_cols[i].len)) try out.append(alloc, ' ');
        try out.appendSlice(alloc, left_cols[i]);
        if (i < right_cols.len && right_cols[i].len > 0) { try out.appendSlice(alloc, "  "); try out.appendSlice(alloc, right_cols[i]); }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn renderValueHint(alloc: std.mem.Allocator, arg: ArgDef): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    if (arg.value_hint.len > 0) {
        try out.appendSlice(alloc, "=<"); try out.appendSlice(alloc, arg.value_hint); try out.append(alloc, '>');
        return try out.toOwnedSlice(alloc);
    }
    if (arg.kind == .Positional || arg.kind == .Boolean) return try out.toOwnedSlice(alloc);
    if (arg.kind == .Enum && arg.options.len > 0) {
        try out.appendSlice(alloc, "=<");
        for (i of 0..arg.options.len) { if (i > 0) try out.append(alloc, '|'); try out.appendSlice(alloc, arg.options[i]); }
        try out.append(alloc, '>');
        return try out.toOwnedSlice(alloc);
    }
    const sc = try snakeCase(alloc, arg.name);
    defer alloc.free(sc);
    try out.appendSlice(alloc, "=<"); try out.appendSlice(alloc, sc); try out.append(alloc, '>');
    return try out.toOwnedSlice(alloc);
}

pub fn renderUsage(alloc: std.mem.Allocator, cmd: *const CommandDef, parent: (*const CommandDef)?, use_color: bool): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let full_name = std.ArrayList(u8).empty;
    defer full_name.deinit(alloc);
    if (p := parent) if (p.meta.name.len > 0) { try full_name.appendSlice(alloc, p.meta.name); try full_name.append(alloc, ' '); }
    try full_name.appendSlice(alloc, if (cmd.meta.name.len > 0) cmd.meta.name else "cli");
    const ver = if (cmd.meta.version.len > 0) cmd.meta.version else if (p := parent) p.meta.version else "";
    if (cmd.meta.description.len > 0) {
        try out.appendSlice(alloc, cmd.meta.description);
        try out.appendSlice(alloc, " ("); try out.appendSlice(alloc, full_name.items);
        if (ver.len > 0) { try out.appendSlice(alloc, " v"); try out.appendSlice(alloc, ver); }
        try out.appendSlice(alloc, ")\n\n");
    }
    try appendStyled(alloc, &out, "USAGE", "1", "22", use_color);
    try out.append(alloc, ' '); try out.appendSlice(alloc, full_name.items);
    if (cmd.args.len > 0) try out.appendSlice(alloc, " [OPTIONS]");
    for (i of 0..cmd.args.len) {
        const arg = cmd.args[i];
        if (arg.kind == .Positional) {
            try out.append(alloc, ' ');
            const req = arg.required && arg.default_val == null;
            try out.append(alloc, if (req) '<' else '[');
            for (j of 0..arg.name.len) try out.append(alloc, toUpperByte(arg.name[j]));
            try out.append(alloc, if (req) '>' else ']');
        }
    }
    if (cmd.sub_commands.len > 0) {
        try out.append(alloc, ' ');
        let first = true;
        for (i of 0..cmd.sub_commands.len) {
            if (cmd.sub_commands[i].cmd.meta.hidden) continue;
            if (!first) try out.append(alloc, '|');
            try out.appendSlice(alloc, cmd.sub_commands[i].name);
            first = false;
        }
    }
    try out.append(alloc, '\n');
    if (cmd.args.len > 0) {
        try out.appendSlice(alloc, "\nOPTIONS\n\n");
        let lefts = std.ArrayList([]const u8).empty;
        defer { for (i of 0..lefts.items.len) alloc.free(lefts.items[i]); lefts.deinit(alloc); }
        let rights = std.ArrayList([]const u8).empty;
        defer rights.deinit(alloc);
        for (i of 0..cmd.args.len) {
            const arg = cmd.args[i];
            if (arg.kind == .Positional) continue;
            let label = std.ArrayList(u8).empty;
            for (a of 0..arg.aliases.len) { try label.append(alloc, '-'); try label.appendSlice(alloc, arg.aliases[a]); try label.appendSlice(alloc, ", "); }
            try label.appendSlice(alloc, "--"); try label.appendSlice(alloc, arg.name);
            const hint = try renderValueHint(alloc, arg);
            defer alloc.free(hint);
            try label.appendSlice(alloc, hint);
            try lefts.append(alloc, try label.toOwnedSlice(alloc));
            try rights.append(alloc, arg.description);
        }
        if (lefts.items.len > 0) {
            const cols = try formatLineColumns(alloc, lefts.items, rights.items, "  ");
            defer alloc.free(cols);
            try out.appendSlice(alloc, cols); try out.append(alloc, '\n');
        }
    }
    if (cmd.sub_commands.len > 0) {
        try out.appendSlice(alloc, "\nCOMMANDS\n\n");
        let lefts = std.ArrayList([]const u8).empty;
        defer lefts.deinit(alloc);
        let rights = std.ArrayList([]const u8).empty;
        defer rights.deinit(alloc);
        for (i of 0..cmd.sub_commands.len) {
            if (cmd.sub_commands[i].cmd.meta.hidden) continue;
            try lefts.append(alloc, cmd.sub_commands[i].name);
            try rights.append(alloc, cmd.sub_commands[i].cmd.meta.description);
        }
        const cols = try formatLineColumns(alloc, lefts.items, rights.items, "  ");
        defer alloc.free(cols);
        try out.appendSlice(alloc, cols); try out.append(alloc, '\n');
    }
    return try out.toOwnedSlice(alloc);
}

pub fn defineCommand(def: CommandDef): CommandDef { return def; }
pub fn defineCittyPlugin(plugin: CittyPlugin): CittyPlugin { return plugin; }

fn findSubCommandByName(cmd: *const CommandDef, name: []const u8): (*const CommandDef)? {
    for (i of 0..cmd.sub_commands.len) {
        const entry = cmd.sub_commands[i];
        if (std.mem.eql(u8, entry.name, name)) return entry.cmd;
        for (j of 0..entry.cmd.meta.aliases.len) if (std.mem.eql(u8, entry.cmd.meta.aliases[j], name)) return entry.cmd;
    }
    return null;
}

pub fn resolveSubCommand(alloc: std.mem.Allocator, cmd: *const CommandDef, raw_args: []const []const u8, parent: (*const CommandDef)?): SubCommandResolution {
    if (cmd.sub_commands.len > 0) {
        if (idx := findSubCommandIndex(alloc, raw_args, cmd.args)) {
            if (sub := findSubCommandByName(cmd, raw_args[idx])) return resolveSubCommand(alloc, sub, raw_args[(idx + 1)..], cmd);
        }
    }
    return SubCommandResolution { cmd: cmd, parent: parent };
}

pub fn resolveBuiltinFlags(cmd: *const CommandDef): BuiltinFlags {
    let flags = BuiltinFlags {};
    for (i of 0..cmd.args.len) {
        const def = cmd.args[i];
        if (std.mem.eql(u8, def.name, "help")) { flags.help_long = false; flags.help_short = false; }
        if (std.mem.eql(u8, def.name, "version")) { flags.version_long = false; flags.version_short = false; }
        for (j of 0..def.aliases.len) {
            if (std.mem.eql(u8, def.aliases[j], "h")) flags.help_short = false;
            if (std.mem.eql(u8, def.aliases[j], "v")) flags.version_short = false;
        }
    }
    return flags;
}

pub fn runCommand(alloc: std.mem.Allocator, cmd: *const CommandDef, raw_args: []const []const u8, data: usize): !i32 {
    let parsed = try parseArgs(alloc, raw_args, cmd.args);
    defer parsed.deinit();
    const ctx = CommandContext { raw_args: raw_args, args: &parsed, cmd: cmd, data: data };
    for (i of 0..cmd.plugins.len) if (setup_fn := cmd.plugins[i].setup) setup_fn(&ctx);
    if (setup_fn := cmd.setup) setup_fn(&ctx);
    defer {
        if (cleanup_fn := cmd.cleanup) cleanup_fn(&ctx);
        let k: usize = cmd.plugins.len;
        while (k > 0) { k -= 1; if (cleanup_fn := cmd.plugins[k].cleanup) cleanup_fn(&ctx); }
    }
    if (cmd.sub_commands.len > 0) {
        if (idx := findSubCommandIndex(alloc, raw_args, cmd.args)) {
            if (sub := findSubCommandByName(cmd, raw_args[idx])) return try runCommand(alloc, sub, raw_args[(idx + 1)..], data);
            return CLIError.UnknownCommand;
        } else if (def_sub := cmd.default_sub) {
            if (cmd.run != null) return CLIError.DefaultConflict;
            if (sub := findSubCommandByName(cmd, def_sub)) return try runCommand(alloc, sub, raw_args, data);
            return CLIError.UnknownCommand;
        } else if (cmd.run == null) return CLIError.NoCommand;
    }
    if (run_fn := cmd.run) return run_fn(&ctx);
    return 0;
}

pub fn runMain(alloc: std.mem.Allocator, cmd: *const CommandDef, raw_args: []const []const u8): !RunResult {
    const builtin = resolveBuiltinFlags(cmd);
    for (i of 0..raw_args.len) {
        const a = raw_args[i];
        if ((builtin.help_long && std.mem.eql(u8, a, "--help")) || (builtin.help_short && std.mem.eql(u8, a, "-h"))) {
            const resolved = resolveSubCommand(alloc, cmd, raw_args, null);
            return RunResult { exit_code: 0, output: try renderUsage(alloc, resolved.cmd, resolved.parent, false) };
        }
    }
    if (raw_args.len == 1) {
        const a = raw_args[0];
        if ((builtin.version_long && std.mem.eql(u8, a, "--version")) || (builtin.version_short && std.mem.eql(u8, a, "-v"))) {
            if (cmd.meta.version.len == 0) return CLIError.NoVersion;
            return RunResult { exit_code: 0, output: try alloc.dupe(u8, cmd.meta.version) };
        }
    }
    return RunResult { exit_code: try runCommand(alloc, cmd, raw_args, 0), output: null };
}
