const std = @import("std");
import { endsWith, startsWith, strEq, trim } from "cap:ascii";

pub struct CommandInfo {
    pub command: []u8,
    pub name: []u8,
    pub prefix_color: []u8,
    pub cwd: ([]u8)? = null,
    pub raw: bool = false,
    pub hide: bool = false,

    pub static fn init(allocator: std.mem.Allocator, command: []const u8, name: []const u8, prefix_color: []const u8): !CommandInfo {
        return CommandInfo{
            command: try unsafe { allocator.dupe(u8, command) },
            name: try unsafe { allocator.dupe(u8, name) },
            prefix_color: try unsafe { allocator.dupe(u8, prefix_color) },
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !CommandInfo {
        return CommandInfo{
            command: try unsafe { allocator.dupe(u8, _.command) },
            name: try unsafe { allocator.dupe(u8, _.name) },
            prefix_color: try unsafe { allocator.dupe(u8, _.prefix_color) },
            cwd: if (c := _.cwd) try unsafe { allocator.dupe(u8, c) } else null,
            raw: _.raw,
            hide: _.hide,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.command); }
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.prefix_color); }
        if (c := _.cwd) unsafe { allocator.free(c); }
    }
}

// Strip matching outer single or double quotes from command strings.
pub fn stripOuterQuotes(allocator: std.mem.Allocator, cmd: []const u8): ![]u8 {
    if (cmd.len >= 2) {
        if ((cmd[0] == '"' && cmd[cmd.len - 1] == '"') || (cmd[0] == '\'' && cmd[cmd.len - 1] == '\'')) {
            return try unsafe { allocator.dupe(u8, cmd[1 .. cmd.len - 1]) };
        }
    }
    return try unsafe { allocator.dupe(u8, cmd) };
}

// Mirrors dist/lib/command-parser/expand-shortcut.js
// Expands `npm:foo`, `yarn:foo`, `pnpm:foo`, `bun:foo`, `node:foo`, `deno:foo`
pub fn expandShortcut(allocator: std.mem.Allocator, info: CommandInfo): !CommandInfo {
    const prefixes: [6][]const u8 = .{ "npm:", "yarn:", "pnpm:", "bun:", "node:", "deno:" };
    const expansions: [6][]const u8 = .{ "npm run ", "yarn run ", "pnpm run ", "bun run ", "node --run ", "deno task " };

    let idx: usize = 0;
    while (idx < prefixes.len) {
        const pre = prefixes[idx];
        if (startsWith(info.command, pre)) {
            const rest = info.command[pre.len..];
            // First token is script name
            let sp: usize = 0;
            while (sp < rest.len && rest[sp] != ' ' && rest[sp] != '\t') sp += 1;
            const script_name = rest[0..sp];
            const new_cmd = try std.fmt.allocPrint(allocator, "{s}{s}", .{ expansions[idx], rest });
            errdefer { unsafe { allocator.free(new_cmd); } }
            const new_name = if (info.name.len > 0)
                try unsafe { allocator.dupe(u8, info.name) }
            else
                try unsafe { allocator.dupe(u8, script_name) };
            errdefer { unsafe { allocator.free(new_name); } }
            return CommandInfo{
                command: new_cmd,
                name: new_name,
                prefix_color: try unsafe { allocator.dupe(u8, info.prefix_color) },
                cwd: if (c := info.cwd) try unsafe { allocator.dupe(u8, c) } else null,
                raw: info.raw,
                hide: info.hide,
            };
        }
        idx += 1;
    }
    return try info.clone(allocator);
}

fn matchWildcard(script: []const u8, pre: []const u8, post: []const u8): ([]const u8)? {
    if (script.len < pre.len + post.len) return null;
    if (!startsWith(script, pre)) return null;
    if (!endsWith(script, post)) return null;
    return script[pre.len .. script.len - post.len];
}

// Mirrors dist/lib/command-parser/expand-wildcard.js
// Expands `npm run watch-*(!*-test)` against available scripts list.
pub fn expandWildcard(allocator: std.mem.Allocator, info: CommandInfo, available_scripts: []const []const u8): ![]CommandInfo {
    const runners: [6][]const u8 = .{ "npm run ", "yarn run ", "pnpm run ", "bun run ", "node --run ", "deno task " };
    let matched_runner: ([]const u8)? = null;
    for (r of runners) {
        if (startsWith(info.command, r)) {
            matched_runner = r;
            break;
        }
    }
    const runner = matched_runner orelse {
        let single = try unsafe { allocator.alloc(CommandInfo, 1) };
        single[0] = try info.clone(allocator);
        return single;
    };

    const rest = info.command[runner.len..];
    let sp: usize = 0;
    while (sp < rest.len && rest[sp] != ' ' && rest[sp] != '\t' && rest[sp] != '&') sp += 1;
    const script_glob = rest[0..sp];
    const trailing_args = rest[sp..];

    const star_pos = std.mem.indexOfScalar(u8, script_glob, '*') orelse {
        let single = try unsafe { allocator.alloc(CommandInfo, 1) };
        single[0] = try info.clone(allocator);
        return single;
    };

    // Check for omission pattern `(!omit)`
    let omission: ([]const u8)? = null;
    let glob_clean: []u8 = undefined;
    if (om_start := std.mem.indexOf(u8, script_glob, "(!")) {
        if (om_end := std.mem.indexOfScalarPos(u8, script_glob, om_start + 2, ')')) {
            omission = script_glob[om_start + 2 .. om_end];
            glob_clean = try std.fmt.allocPrint(allocator, "{s}{s}", .{ script_glob[0..om_start], script_glob[om_end + 1 ..] });
        } else {
            glob_clean = try unsafe { allocator.dupe(u8, script_glob) };
        }
    } else {
        glob_clean = try unsafe { allocator.dupe(u8, script_glob) };
    }
    defer { unsafe { allocator.free(glob_clean); } }

    const clean_star = std.mem.indexOfScalar(u8, glob_clean, '*') orelse star_pos;
    const pre = glob_clean[0..clean_star];
    const post = glob_clean[clean_star + 1 ..];
    const custom_prefix: []const u8 = if (!strEq(info.name, script_glob)) info.name else "";

    let out: std.ArrayList(CommandInfo) = .empty;
    errdefer {
        for (*item of out.items) item.deinit(allocator);
        out.deinit(allocator);
    }

    for (script of available_scripts) {
        if (om := omission) {
            if (om_star := std.mem.indexOfScalar(u8, om, '*')) {
                if (matchWildcard(script, om[0..om_star], om[om_star + 1 ..]) != null) continue;
            } else if (std.mem.indexOf(u8, script, om) != null) {
                continue;
            }
        }
        if (captured := matchWildcard(script, pre, post)) {
            const new_cmd = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ runner, script, trailing_args });
            errdefer { unsafe { allocator.free(new_cmd); } }
            const new_name = try std.fmt.allocPrint(allocator, "{s}{s}", .{ custom_prefix, captured });
            errdefer { unsafe { allocator.free(new_name); } }
            try out.append(allocator, CommandInfo{
                command: new_cmd,
                name: new_name,
                prefix_color: try unsafe { allocator.dupe(u8, info.prefix_color) },
                cwd: if (c := info.cwd) try unsafe { allocator.dupe(u8, c) } else null,
                raw: info.raw,
                hide: info.hide,
            });
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn quoteArg(allocator: std.mem.Allocator, arg: []const u8): ![]u8 {
    let needs_quote = arg.len == 0;
    for (c of arg) {
        if (c == ' ' || c == '\t' || c == '"' || c == '\'' || c == '\\') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) return try unsafe { allocator.dupe(u8, arg) };
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '\'');
    for (c of arg) {
        if (c == '\'') {
            try out.appendSlice(allocator, "'\\''");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '\'');
    return try out.toOwnedSlice(allocator);
}

// Mirrors dist/lib/command-parser/expand-arguments.js
// Expands `{1}`, `{2}`, `{@}` (quoted), `{*}` (joined), and `\{` escaped braces.
pub fn expandArguments(allocator: std.mem.Allocator, info: CommandInfo, additional_args: []const []const u8): !CommandInfo {
    if (additional_args.len == 0) return try info.clone(allocator);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    const cmd = info.command;
    let i: usize = 0;
    while (i < cmd.len) {
        if (cmd[i] == '\\' && i + 1 < cmd.len && cmd[i + 1] == '{') {
            try out.append(allocator, '{');
            i += 2;
            continue;
        }
        if (cmd[i] == '{') {
            if (close := std.mem.indexOfScalarPos(u8, cmd, i + 1, '}')) {
                const placeholder = cmd[i + 1 .. close];
                if (strEq(placeholder, "@")) {
                    let k: usize = 0;
                    for (arg of additional_args) {
                        if (k > 0) try out.append(allocator, ' ');
                        k += 1;
                        const q = try quoteArg(allocator, arg);
                        defer { unsafe { allocator.free(q); } }
                        try out.appendSlice(allocator, q);
                    }
                    i = close + 1;
                    continue;
                }
                if (strEq(placeholder, "*")) {
                    let k: usize = 0;
                    for (arg of additional_args) {
                        if (k > 0) try out.append(allocator, ' ');
                        k += 1;
                        try out.appendSlice(allocator, arg);
                    }
                    i = close + 1;
                    continue;
                }
                const parsed_idx = std.fmt.parseInt(usize, placeholder, 10) catch 0;
                if (parsed_idx >= 1) {
                    if (parsed_idx <= additional_args.len) {
                        const q = try quoteArg(allocator, additional_args[parsed_idx - 1]);
                        defer { unsafe { allocator.free(q); } }
                        try out.appendSlice(allocator, q);
                    }
                    i = close + 1;
                    continue;
                }
            }
        }
        try out.append(allocator, cmd[i]);
        i += 1;
    }

    return CommandInfo{
        command: try out.toOwnedSlice(allocator),
        name: try unsafe { allocator.dupe(u8, info.name) },
        prefix_color: try unsafe { allocator.dupe(u8, info.prefix_color) },
        cwd: if (c := info.cwd) try unsafe { allocator.dupe(u8, c) } else null,
        raw: info.raw,
        hide: info.hide,
    };
}
