const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FormatterId, ProcessOutput } from "./types.cp";

pub struct FormatterDef {
    pub id: FormatterId,
    pub name: []const u8,
    pub command: []const u8,
    pub package_name: []const u8,
    pub is_package_command: bool,
    pub differences_code: i32,
    pub package_key: ([]const u8)?,
}

pub const FORMATTERS: [5]FormatterDef = [
    FormatterDef{
        id: FormatterId.Biome,
        name: "biome",
        command: "biome",
        package_name: "@biomejs/biome",
        is_package_command: true,
        differences_code: 1,
        package_key: null,
    },
    FormatterDef{
        id: FormatterId.Deno,
        name: "deno",
        command: "deno",
        package_name: "deno",
        is_package_command: false,
        differences_code: 1,
        package_key: null,
    },
    FormatterDef{
        id: FormatterId.Dprint,
        name: "dprint",
        command: "dprint",
        package_name: "dprint",
        is_package_command: true,
        differences_code: 20,
        package_key: null,
    },
    FormatterDef{
        id: FormatterId.Oxfmt,
        name: "oxfmt",
        command: "oxfmt",
        package_name: "oxfmt",
        is_package_command: true,
        differences_code: 1,
        package_key: null,
    },
    FormatterDef{
        id: FormatterId.Prettier,
        name: "prettier",
        command: "prettier",
        package_name: "prettier",
        is_package_command: true,
        differences_code: 1,
        package_key: "prettier",
    },
];

pub fn findFormatterByName(name: []const u8): FormatterDef? {
    for (f of FORMATTERS) {
        if (std.mem.eql(u8, f.name, name)) return f;
    }
    return null;
}

fn isWordOrDash(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

fn containsStandaloneToken(haystack: []const u8, token: []const u8): bool {
    let pos: usize = 0;
    while (pos + token.len <= haystack.len) {
        const found = std.mem.indexOfPos(u8, haystack, pos, token) ?? return false;
        const left_ok = found == 0 || !isWordOrDash(haystack[found - 1]);
        const right_pos = found + token.len;
        const right_ok = right_pos == haystack.len || !isWordOrDash(haystack[right_pos]);
        if (left_ok && right_ok) return true;
        pos = found + 1;
    }
    return false;
}

fn containsTokenFollowedByAny(haystack: []const u8, token: []const u8, subcmds: []const []const u8): bool {
    let pos: usize = 0;
    while (pos + token.len <= haystack.len) {
        const found = std.mem.indexOfPos(u8, haystack, pos, token) ?? return false;
        const left_ok = found == 0 || !isWordOrDash(haystack[found - 1]);
        let idx = found + token.len;
        if (left_ok && idx < haystack.len && (haystack[idx] == ' ' || haystack[idx] == '\t')) {
            while (idx < haystack.len && (haystack[idx] == ' ' || haystack[idx] == '\t')) idx += 1;
            for (sub of subcmds) {
                if (std.mem.startsWith(u8, haystack[idx..], sub)) {
                    const after = idx + sub.len;
                    if (after == haystack.len || !isWordOrDash(haystack[after])) return true;
                }
            }
        }
        pos = found + 1;
    }
    return false;
}

pub fn matchesConfigFile(id: FormatterId, filename: []const u8): bool {
    return switch (id) {
        FormatterId.Biome =>
            std.mem.eql(u8, filename, "biome.json") ||
            std.mem.eql(u8, filename, "biome.jsonc") ||
            std.mem.eql(u8, filename, ".biome.json") ||
            std.mem.eql(u8, filename, ".biome.jsonc"),
        FormatterId.Deno =>
            std.mem.eql(u8, filename, "deno.json") ||
            std.mem.eql(u8, filename, "deno.jsonc"),
        FormatterId.Dprint =>
            std.mem.eql(u8, filename, "dprint.json") ||
            std.mem.eql(u8, filename, "dprint.jsonc") ||
            std.mem.eql(u8, filename, ".dprint.json") ||
            std.mem.eql(u8, filename, ".dprint.jsonc"),
        FormatterId.Oxfmt =>
            std.mem.eql(u8, filename, ".oxfmtrc.json") ||
            std.mem.eql(u8, filename, ".oxfmtrc.jsonc") ||
            std.mem.eql(u8, filename, "oxfmt.config.ts") ||
            std.mem.eql(u8, filename, "oxfmt.config.mts"),
        FormatterId.Prettier => matchesPrettierConfig(filename),
    };
}

fn matchesPrettierConfig(filename: []const u8): bool {
    const exact: [15][]const u8 = [
        ".prettierrc", ".prettierrc.json", ".prettierrc.json5", ".prettierrc.toml",
        ".prettierrc.yaml", ".prettierrc.yml", ".prettierrc.js", ".prettierrc.cjs",
        ".prettierrc.mjs", ".prettierrc.ts", ".prettierrc.cts", ".prettierrc.mts",
        "prettier.config.js", "prettier.config.cjs", "prettier.config.mjs",
    ];
    for (e of exact) {
        if (std.mem.eql(u8, filename, e)) return true;
    }
    return std.mem.eql(u8, filename, "prettier.config.ts") ||
        std.mem.eql(u8, filename, "prettier.config.cts") ||
        std.mem.eql(u8, filename, "prettier.config.mts");
}

pub fn matchesFormatScript(id: FormatterId, script: []const u8): bool {
    const biome_subs: [3][]const u8 = [ "check", "ci", "format" ];
    const deno_subs: [1][]const u8 = [ "fmt" ];
    const dprint_subs: [2][]const u8 = [ "check", "fmt" ];
    return switch (id) {
        FormatterId.Biome => containsTokenFollowedByAny(script, "biome", &biome_subs),
        FormatterId.Deno => containsTokenFollowedByAny(script, "deno", &deno_subs),
        FormatterId.Dprint => containsTokenFollowedByAny(script, "dprint", &dprint_subs),
        FormatterId.Oxfmt => containsStandaloneToken(script, "oxfmt"),
        FormatterId.Prettier => containsStandaloneToken(script, "prettier"),
    };
}

pub fn matchesScript(id: FormatterId, script: []const u8): bool {
    return switch (id) {
        FormatterId.Biome => containsStandaloneToken(script, "biome"),
        FormatterId.Deno => containsStandaloneToken(script, "deno"),
        FormatterId.Dprint => containsStandaloneToken(script, "dprint"),
        FormatterId.Oxfmt => containsStandaloneToken(script, "oxfmt"),
        FormatterId.Prettier => containsStandaloneToken(script, "prettier"),
    };
}

pub fn stripAnsiVt(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b && i + 1 < input.len && input[i + 1] == '[') {
            i += 2;
            while (i < input.len && (input[i] < 0x40 || input[i] > 0x7e)) i += 1;
            if (i < input.len) i += 1;
        } else {
            try out.appendByte(input[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

pub fn parseLines(allocator: std.mem.Allocator, text: []const u8): !std.ArrayList([]const u8) {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw_line := it.next()) {
        const trimmed = std.mem.trim(u8, raw_line, " \t\r");
        if (trimmed.len > 0) try out.append(allocator, try unsafe { allocator.dupe(u8, trimmed) });
    }
    return out;
}

pub fn parseCheckChangedFiles(allocator: std.mem.Allocator, id: FormatterId, output: ProcessOutput): !std.ArrayList([]const u8) {
    if (id == FormatterId.Dprint || id == FormatterId.Oxfmt || id == FormatterId.Prettier) {
        return parseLines(allocator, output.stdout);
    }
    let out: std.ArrayList([]const u8) = .empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    if (id == FormatterId.Biome) {
        const prefix = "::error title=format,file=";
        let it = std.mem.splitScalar(u8, output.stdout, '\n');
        while (line := it.next()) {
            const trimmed = std.mem.trim(u8, line, "\r");
            if (std.mem.startsWith(u8, trimmed, prefix)) {
                const rest = trimmed[prefix.len..];
                const comma = std.mem.indexOfScalar(u8, rest, ',') ?? rest.len;
                if (comma > 0) try out.append(allocator, try unsafe { allocator.dupe(u8, rest[0..comma]) });
            }
        }
        return out;
    }
    // Deno: "^from (.+):$" on ANSI-stripped stderr
    const stripped = try stripAnsiVt(allocator, output.stderr);
    defer { unsafe { allocator.free(stripped); } }
    let it = std.mem.splitScalar(u8, stripped, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trim(u8, line, "\r");
        if (std.mem.startsWith(u8, trimmed, "from ") && trimmed.len > 6 && trimmed[trimmed.len - 1] == ':') {
            try out.append(allocator, try unsafe { allocator.dupe(u8, trimmed[5 .. trimmed.len - 1]) });
        }
    }
    return out;
}

pub fn buildRunArgs(allocator: std.mem.Allocator, id: FormatterId, patterns: []const []const u8): !std.ArrayList([]const u8) {
    let args: std.ArrayList([]const u8) = .empty;
    errdefer {
        for (a of args.items) unsafe { allocator.free(a); }
        args.deinit(allocator);
    }
    switch (id) {
        FormatterId.Biome => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "format") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--no-errors-on-unmatched") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--write") });
        },
        FormatterId.Deno => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "fmt") });
        },
        FormatterId.Dprint => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "fmt") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--allow-no-files") });
        },
        FormatterId.Oxfmt => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--no-error-on-unmatched-pattern") });
        },
        FormatterId.Prettier => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--ignore-unknown") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--write") });
        },
    }
    for (p of patterns) {
        try args.append(allocator, try unsafe { allocator.dupe(u8, p) });
    }
    return args;
}

pub fn buildCheckArgs(allocator: std.mem.Allocator, id: FormatterId, file_paths: []const []const u8): !std.ArrayList([]const u8) {
    let args: std.ArrayList([]const u8) = .empty;
    errdefer {
        for (a of args.items) unsafe { allocator.free(a); }
        args.deinit(allocator);
    }
    switch (id) {
        FormatterId.Biome => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "format") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--no-errors-on-unmatched") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--reporter=github") });
        },
        FormatterId.Deno => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "fmt") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--check") });
        },
        FormatterId.Dprint => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "check") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--allow-no-files") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--list-different") });
        },
        FormatterId.Oxfmt => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--list-different") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--no-error-on-unmatched-pattern") });
        },
        FormatterId.Prettier => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--ignore-unknown") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--list-different") });
        },
    }
    for (p of file_paths) {
        try args.append(allocator, try unsafe { allocator.dupe(u8, p) });
    }
    return args;
}

pub fn buildFormatTextArgs(allocator: std.mem.Allocator, id: FormatterId, file_path: []const u8): !std.ArrayList([]const u8) {
    let args: std.ArrayList([]const u8) = .empty;
    errdefer {
        for (a of args.items) unsafe { allocator.free(a); }
        args.deinit(allocator);
    }
    switch (id) {
        FormatterId.Biome => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "format") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--stdin-file-path") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, file_path) });
        },
        FormatterId.Deno => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "fmt") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "-") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--ext") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, inferDenoExt(file_path)) });
        },
        FormatterId.Dprint => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "fmt") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--stdin") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, file_path) });
        },
        FormatterId.Oxfmt => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--stdin-filepath") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, file_path) });
        },
        FormatterId.Prettier => {
            try args.append(allocator, try unsafe { allocator.dupe(u8, "--stdin-filepath") });
            try args.append(allocator, try unsafe { allocator.dupe(u8, file_path) });
        },
    }
    return args;
}

fn inferDenoExt(file_path: []const u8): []const u8 {
    const dot = std.mem.lastIndexOfScalar(u8, file_path, '.') ?? return "ts";
    if (dot + 1 >= file_path.len) return "ts";
    return file_path[dot + 1 ..];
}
