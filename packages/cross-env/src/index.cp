// Source: npm/cross-env@10.1.0 (https://github.com/kentcdodds/cross-env, MIT) | Upstream LOC: 208 -> CP LOC: 243 (116.8%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const CrossEnvError = error{ MissingCommand, OutOfMemory };
pub struct EnvEntry { key: []const u8, value: []const u8 }
pub struct CrossEnvOptions { shell: bool = false, is_windows: bool = false }

pub struct ParsedCommand {
    env_setters: []EnvEntry,
    command: ([]const u8)?,
    command_args: [][]const u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.env_setters.len) { unsafe { alloc.free(_.env_setters[i].key); } unsafe { alloc.free(_.env_setters[i].value); } }
        unsafe { alloc.free(_.env_setters); }
        if (cmd := _.command) unsafe { alloc.free(cmd); }
        for (i of 0.._.command_args.len) unsafe { alloc.free(_.command_args[i]); }
        unsafe { alloc.free(_.command_args); }
    }
}

pub struct CrossEnvPlan {
    env: std.StringHashMap([]u8),
    command: ([]u8)?,
    command_args: [][]u8,
    shell: bool,
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.env.iterator();
        while (entry := it.next()) { unsafe { alloc.free(entry.key_ptr.*); } unsafe { alloc.free(entry.value_ptr.*); } }
        _.env.deinit();
        if (cmd := _.command) unsafe { alloc.free(cmd); }
        for (i of 0.._.command_args.len) unsafe { alloc.free(_.command_args[i]); }
        unsafe { alloc.free(_.command_args); }
    }
}

pub fn isWindows(): bool { return @import("builtin").os.tag == .windows; }
fn isWordChar(c: u8): bool { return std.ascii.isAlphanumeric(c) or c == '_'; }
fn isPathLikeVar(name: []const u8): bool { return std.mem.eql(u8, name, "PATH") or std.mem.eql(u8, name, "NODE_PATH"); }

struct VarRef { name: []const u8, end: usize }

fn scanVarRef(s: []const u8, dollar_pos: usize): VarRef? {
    if (dollar_pos >= s.len or s[dollar_pos] != '$') return null;
    if (dollar_pos + 1 < s.len and s[dollar_pos + 1] == '{') {
        let p = dollar_pos + 2;
        while (p < s.len and isWordChar(s[p])) p += 1;
        if (p > dollar_pos + 2 and p < s.len and s[p] == '}') return VarRef { name: s[dollar_pos + 2 .. p], end: p + 1 };
        return null;
    }
    let p = dollar_pos + 1;
    while (p < s.len and isWordChar(s[p])) p += 1;
    if (p > dollar_pos + 1) return VarRef { name: s[dollar_pos + 1 .. p], end: p };
    return null;
}

pub fn replaceListDelimiters(alloc: std.mem.Allocator, var_value: []const u8, var_name: []const u8, win: bool): []u8! {
    if (!isPathLikeVar(var_name)) return try unsafe { alloc.dupe(u8, var_value) };
    const sep: u8 = if (win) ';' else ':';
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < var_value.len) {
        if (var_value[i] == '\\') {
            let bs_end = i;
            while (bs_end < var_value.len and var_value[bs_end] == '\\') bs_end += 1;
            const bs_count = bs_end - i;
            if (bs_end < var_value.len and var_value[bs_end] == ':') {
                if (bs_count % 2 == 1) { try out.appendNTimes(alloc, '\\', bs_count - 1); try out.append(alloc, ':'); }
                else { try out.appendNTimes(alloc, '\\', bs_count); try out.append(alloc, sep); }
                i = bs_end + 1;
                continue;
            }
            try out.appendNTimes(alloc, '\\', bs_count);
            i = bs_end;
            continue;
        }
        try out.append(alloc, if (var_value[i] == ':') sep else var_value[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn resolveEnvVars(alloc: std.mem.Allocator, var_value: []const u8, env: *const std.StringHashMap([]const u8)): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < var_value.len) {
        let bs_end = i;
        while (bs_end < var_value.len and var_value[bs_end] == '\\') bs_end += 1;
        const bs_count = bs_end - i;
        if (vref := scanVarRef(var_value, bs_end)) {
            if (bs_count % 2 == 1) { try out.appendSlice(alloc, var_value[bs_end..vref.end]); }
            else { try out.appendNTimes(alloc, '\\', bs_count / 2); if (val := env.get(vref.name)) try out.appendSlice(alloc, val); }
            i = vref.end;
            continue;
        }
        if (bs_count > 0) { try out.appendNTimes(alloc, '\\', bs_count); i = bs_end; }
        else { try out.append(alloc, var_value[i]); i += 1; }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn varValueConvert(alloc: std.mem.Allocator, original_value: []const u8, original_name: []const u8, env: *const std.StringHashMap([]const u8), win: bool): []u8! {
    const step1 = try replaceListDelimiters(alloc, original_value, original_name, win);
    defer { unsafe { alloc.free(step1); } }
    return try resolveEnvVars(alloc, step1, env);
}

fn normalizeWindowsPath(alloc: std.mem.Allocator, input: []const u8): []u8! {
    let out = try unsafe { alloc.dupe(u8, input) };
    for (i of 0..out.len) { if (out[i] == '/') out[i] = '\\'; }
    if (out.len >= 2 and out[0] == '.' and out[1] == '\\') {
        const trimmed = try unsafe { alloc.dupe(u8, out[2..]) };
        unsafe { alloc.free(out); }
        return trimmed;
    }
    return out;
}

pub fn commandConvert(alloc: std.mem.Allocator, command: []const u8, env: *const std.StringHashMap([]const u8), normalize: bool, win: bool): []u8! {
    if (!win) return try unsafe { alloc.dupe(u8, command) };
    let pass1 = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < command.len) {
        if (i + 2 < command.len and command[i] == '$' and command[i + 1] == '{') {
            let p = i + 2;
            while (p < command.len and isWordChar(command[p])) p += 1;
            if (p > i + 2 and p + 2 < command.len and command[p] == ':' and command[p + 1] == '-') {
                if (close := std.mem.indexOfScalarPos(u8, command, p + 2, '}')) {
                    const vname = command[i + 2 .. p];
                    const def_val = command[p + 2 .. close];
                    let chosen = def_val;
                    if (ev := env.get(vname)) { if (ev.len > 0) chosen = ev; }
                    try pass1.appendSlice(chosen);
                    i = close + 1;
                    continue;
                }
            }
        }
        try pass1.appendByte(command[i]);
        i += 1;
    }
    let pass2 = OwnedBytes.init(alloc);
    const s = pass1.items;
    i = 0;
    while (i < s.len) {
        if (vref := scanVarRef(s, i)) {
            if (ev := env.get(vref.name)) { if (ev.len > 0) { try pass2.appendByte('%'); try pass2.appendSlice(vref.name); try pass2.appendByte('%'); } }
            i = vref.end;
            continue;
        }
        try pass2.appendByte(s[i]);
        i += 1;
    }
    const raw = try pass2.toOwnedSlice();
    if (!normalize) return raw;
    defer { unsafe { alloc.free(raw); } }
    return try normalizeWindowsPath(alloc, raw);
}

fn unescapeArg(alloc: std.mem.Allocator, a: []const u8): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] == '\\' and i + 1 < a.len) {
            const nxt = a[i + 1];
            if (nxt == '\\') { try out.append(alloc, '\\'); i += 2; continue; }
            if (nxt == '\'') { try out.append(alloc, '\''); i += 2; continue; }
            if (nxt == '$' or nxt == '"') { i += 1; continue; }
        } else if (a[i] == '\'') { i += 1; continue; }
        try out.append(alloc, a[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn parseCommand(alloc: std.mem.Allocator, args: []const []const u8): ParsedCommand! {
    let setters: std.ArrayList(EnvEntry) = .empty;
    let cmd: ([]const u8)? = null;
    let cmd_args: std.ArrayList([]const u8) = .empty;
    for (i of 0..args.len) {
        const arg = args[i];
        if (arg.len == 0) continue;
        let eq_pos: usize? = null;
        for (k of 0..arg.len) {
            if (arg[k] == '=') { eq_pos = k; break; }
            if (!isWordChar(arg[k])) break;
        }
        if (eq := eq_pos) {
            if (eq > 0) {
                let raw_val = arg[eq + 1 ..];
                if (raw_val.len >= 2 and ((raw_val[0] == '\'' and raw_val[raw_val.len - 1] == '\'') or (raw_val[0] == '"' and raw_val[raw_val.len - 1] == '"'))) {
                    raw_val = raw_val[1 .. raw_val.len - 1];
                }
                try setters.append(alloc, EnvEntry { key: try unsafe { alloc.dupe(u8, arg[0..eq]) }, value: try unsafe { alloc.dupe(u8, raw_val) } });
                continue;
            }
        }
        for (j of i..args.len) {
            const unesc = try unescapeArg(alloc, args[j]);
            if (j == i) {
                if (unesc.len == 0) { unsafe { alloc.free(unesc); } return CrossEnvError.MissingCommand; }
                cmd = unesc;
            } else if (unesc.len > 0) { try cmd_args.append(alloc, unesc); } else { unsafe { alloc.free(unesc); } }
        }
        break;
    }
    return ParsedCommand { env_setters: try setters.toOwnedSlice(alloc), command: cmd, command_args: try cmd_args.toOwnedSlice(alloc) };
}

pub fn normalizeExitCode(code: i32?, signal: ([]const u8)?): i32 {
    if (c := code) return c;
    if (sig := signal) { if (std.mem.eql(u8, sig, "SIGINT")) return 0; }
    return 1;
}

pub fn buildCrossEnv(alloc: std.mem.Allocator, args: []const []const u8, base_env: *const std.StringHashMap([]const u8), opts: CrossEnvOptions): CrossEnvPlan! {
    let parsed = try parseCommand(alloc, args);
    defer parsed.deinit(alloc);
    let env_map = std.StringHashMap([]u8).init(alloc);
    let env_view = std.StringHashMap([]const u8).init(alloc);
    defer env_view.deinit();
    let it = base_env.iterator();
    while (e := it.next()) { const k = try unsafe { alloc.dupe(u8, e.key_ptr.*) }; const v = try unsafe { alloc.dupe(u8, e.value_ptr.*) }; try env_map.put(k, v); try env_view.put(k, v); }
    for (i of 0..parsed.env_setters.len) {
        const setter = parsed.env_setters[i];
        const converted = try varValueConvert(alloc, setter.value, setter.key, base_env, opts.is_windows);
        if (old := env_map.fetchRemove(setter.key)) { unsafe { alloc.free(old.key); } unsafe { alloc.free(old.value); } }
        const k = try unsafe { alloc.dupe(u8, setter.key) };
        try env_map.put(k, converted); try env_view.put(k, converted);
    }
    let final_cmd: ([]u8)? = null;
    let final_args: std.ArrayList([]u8) = .empty;
    if (c := parsed.command) {
        final_cmd = try commandConvert(alloc, c, &env_view, true, opts.is_windows);
        for (i of 0..parsed.command_args.len) try final_args.append(alloc, try commandConvert(alloc, parsed.command_args[i], &env_view, false, opts.is_windows));
    }
    return CrossEnvPlan { env: env_map, command: final_cmd, command_args: try final_args.toOwnedSlice(alloc), shell: opts.shell };
}
