const std = @import("std");
import { endsWith, startsWith, strEq, trim } from "cap:ascii";
import { exists } from "cap:fs";
import { ChromeLauncherError, Platform, getEnv, getPlatform, getWSLLocalAppDataPath, toWSLPath } from "./utils.cp";

pub enum MatchKind {
    exact,
    prefix,
    suffix,
    contains,
}

pub struct PriorityRule {
    pub pattern: []const u8,
    pub kind: MatchKind,
    pub weight: i32,
}

pub struct WeightedPath {
    pub path: []const u8,
    pub weight: i32,
}

pub fn matchesRule(candidate: []const u8, rule: PriorityRule): bool {
    return switch (rule.kind) {
        .exact => strEq(candidate, rule.pattern),
        .prefix => startsWith(candidate, rule.pattern),
        .suffix => endsWith(candidate, rule.pattern),
        .contains => std.mem.indexOf(u8, candidate, rule.pattern) != null,
    };
}

pub fn canAccess(file_path: ([]const u8)?): bool {
    const p = file_path orelse return false;
    if (p.len == 0) return false;
    return exists(p);
}

pub fn resolveChromePath(): ([]const u8)? {
    if (env_path := getEnv("CHROME_PATH")) {
        if (canAccess(env_path)) return env_path;
    }
    if (lh_path := getEnv("LIGHTHOUSE_CHROMIUM_PATH")) {
        if (canAccess(lh_path)) return lh_path;
    }
    return null;
}

pub fn uniqPaths(allocator: std.mem.Allocator, paths: []const []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    for (p of paths) {
        if (p.len == 0) continue;
        let seen = false;
        for (existing of out.items) {
            if (strEq(existing, p)) {
                seen = true;
                break;
            }
        }
        if (!seen) try out.append(allocator, p);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn sortInstallations(allocator: std.mem.Allocator, installations: []const []const u8, priorities: []const PriorityRule): ![][]const u8 {
    const default_weight: i32 = 10;
    let weighted: std.ArrayList(WeightedPath) = .empty;
    defer weighted.deinit(allocator);

    for (inst of installations) {
        let w = default_weight;
        for (rule of priorities) {
            if (matchesRule(inst, rule)) {
                w = rule.weight;
                break;
            }
        }
        try weighted.append(allocator, WeightedPath{ path: inst, weight: w });
    }

    // Stable insertion sort by weight descending (preserves upstream ordering on ties)
    let i: usize = 1;
    while (i < weighted.items.len) {
        const key = weighted.items[i];
        let j = i;
        while (j > 0 && weighted.items[j - 1].weight < key.weight) {
            weighted.items[j] = weighted.items[j - 1];
            j -= 1;
        }
        weighted.items[j] = key;
        i += 1;
    }

    let out = try allocator.alloc([]const u8, weighted.items.len);
    let k: usize = 0;
    while (k < weighted.items.len) {
        out[k] = weighted.items[k].path;
        k += 1;
    }
    return out;
}

pub fn parseDesktopExecLine(line: []const u8): ([]const u8)? {
    const trimmed = trim(line);
    if (!startsWith(trimmed, "Exec=")) return null;
    const after = trim(trimmed[5..]);
    if (after.len == 0) return null;
    // Strip arguments after first whitespace
    let end: usize = 0;
    while (end < after.len && after[end] != ' ' && after[end] != '\t') {
        end += 1;
    }
    const exec_path = after[0..end];
    if (std.mem.indexOf(u8, exec_path, "google-chrome") != null ||
        std.mem.indexOf(u8, exec_path, "chrome") != null ||
        std.mem.indexOf(u8, exec_path, "chromium") != null)
    {
        return exec_path;
    }
    return null;
}

pub fn darwinFast(): ([]const u8)? {
    if (p := getEnv("CHROME_PATH")) {
        if (canAccess(p)) return p;
    }
    if (p := getEnv("LIGHTHOUSE_CHROMIUM_PATH")) {
        if (canAccess(p)) return p;
    }
    const defaults_arr: [2][]const u8 = .{
        "/Applications/Google Chrome Canary.app/Contents/MacOS/Google Chrome Canary",
        "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    };
    for (candidate of defaults_arr) {
        if (canAccess(candidate)) return candidate;
    }
    return null;
}

pub fn darwin(allocator: std.mem.Allocator): ![][]const u8 {
    let found: std.ArrayList([]const u8) = .empty;
    defer found.deinit(allocator);

    if (custom := resolveChromePath()) {
        try found.append(allocator, custom);
    }
    const known: [2][]const u8 = .{
        "/Applications/Google Chrome Canary.app/Contents/MacOS/Google Chrome Canary",
        "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    };
    for (p of known) {
        if (canAccess(p)) try found.append(allocator, p);
    }

    let rules: std.ArrayList(PriorityRule) = .empty;
    defer rules.deinit(allocator);
    if (cp := getEnv("CHROME_PATH")) {
        try rules.append(allocator, PriorityRule{ pattern: cp, kind: .contains, weight: 151 });
    }
    if (lp := getEnv("LIGHTHOUSE_CHROMIUM_PATH")) {
        try rules.append(allocator, PriorityRule{ pattern: lp, kind: .contains, weight: 150 });
    }
    try rules.append(allocator, PriorityRule{ pattern: "/Applications/Google Chrome Canary.app", kind: .prefix, weight: 101 });
    try rules.append(allocator, PriorityRule{ pattern: "/Applications/Google Chrome.app", kind: .prefix, weight: 100 });
    try rules.append(allocator, PriorityRule{ pattern: "/Volumes/", kind: .prefix, weight: -1 });

    const dedup = try uniqPaths(allocator, found.items);
    defer allocator.free(dedup);
    return try sortInstallations(allocator, dedup, rules.items);
}

fn findInPath(allocator: std.mem.Allocator, exe_name: []const u8): !([]u8)? {
    const path_env = getEnv("PATH") orelse return null;
    let start: usize = 0;
    while (start <= path_env.len) {
        let end = start;
        while (end < path_env.len && path_env[end] != ':') end += 1;
        const dir = path_env[start..end];
        if (dir.len > 0) {
            const full = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, exe_name });
            if (canAccess(full)) return full;
            allocator.free(full);
        }
        if (end >= path_env.len) break;
        start = end + 1;
    }
    return null;
}

pub fn linux(allocator: std.mem.Allocator): ![][]const u8 {
    let found: std.ArrayList([]const u8) = .empty;
    defer found.deinit(allocator);

    if (custom := resolveChromePath()) {
        try found.append(allocator, custom);
    }

    const executables: [4][]const u8 = .{
        "google-chrome-stable",
        "google-chrome",
        "chromium-browser",
        "chromium",
    };
    for (exe of executables) {
        if (resolved := try findInPath(allocator, exe)) {
            try found.append(allocator, resolved);
        }
    }

    if (found.items.len == 0) {
        return error.ChromePathNotSet;
    }

    let rules: std.ArrayList(PriorityRule) = .empty;
    defer rules.deinit(allocator);
    if (cp := getEnv("CHROME_PATH")) {
        try rules.append(allocator, PriorityRule{ pattern: cp, kind: .contains, weight: 101 });
    }
    if (lp := getEnv("LIGHTHOUSE_CHROMIUM_PATH")) {
        try rules.append(allocator, PriorityRule{ pattern: lp, kind: .contains, weight: 100 });
    }
    try rules.append(allocator, PriorityRule{ pattern: "chrome-wrapper", kind: .suffix, weight: 51 });
    try rules.append(allocator, PriorityRule{ pattern: "google-chrome-stable", kind: .suffix, weight: 50 });
    try rules.append(allocator, PriorityRule{ pattern: "google-chrome", kind: .suffix, weight: 49 });
    try rules.append(allocator, PriorityRule{ pattern: "chromium-browser", kind: .suffix, weight: 48 });
    try rules.append(allocator, PriorityRule{ pattern: "chromium", kind: .suffix, weight: 47 });

    const dedup = try uniqPaths(allocator, found.items);
    defer allocator.free(dedup);
    return try sortInstallations(allocator, dedup, rules.items);
}

pub fn win32(allocator: std.mem.Allocator): ![][]const u8 {
    let found: std.ArrayList([]const u8) = .empty;
    defer found.deinit(allocator);
    if (custom := resolveChromePath()) {
        try found.append(allocator, custom);
    }
    const suffixes: [2][]const u8 = .{
        "\\Google\\Chrome SxS\\Application\\chrome.exe",
        "\\Google\\Chrome\\Application\\chrome.exe",
    };
    const prefixes: [3]([]const u8)? = .{ getEnv("LOCALAPPDATA"), getEnv("PROGRAMFILES"), getEnv("PROGRAMFILES(X86)") };
    for (p_opt of prefixes) {
        if (prefix := p_opt) {
            for (suf of suffixes) {
                const full = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, suf });
                if (canAccess(full)) {
                    try found.append(allocator, full);
                } else {
                    allocator.free(full);
                }
            }
        }
    }
    return try found.toOwnedSlice(allocator);
}

pub fn wsl(allocator: std.mem.Allocator): ![][]const u8 {
    const path_env = getEnv("PATH") orelse "";
    const local_app = try getWSLLocalAppDataPath(allocator, path_env);
    defer allocator.free(local_app);
    const pf = try toWSLPath(allocator, "C:/Program Files", "/mnt/c/Program Files");
    defer allocator.free(pf);
    const pf86 = try toWSLPath(allocator, "C:/Program Files (x86)", "/mnt/c/Program Files (x86)");
    defer allocator.free(pf86);
    let found: std.ArrayList([]const u8) = .empty;
    defer found.deinit(allocator);
    if (custom := resolveChromePath()) try found.append(allocator, custom);
    const prefixes: [3][]const u8 = .{ local_app, pf, pf86 };
    const suffixes: [2][]const u8 = .{
        "/Google/Chrome SxS/Application/chrome.exe",
        "/Google/Chrome/Application/chrome.exe",
    };
    for (prefix of prefixes) {
        for (suf of suffixes) {
            const full = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, suf });
            if (canAccess(full)) try found.append(allocator, full) else allocator.free(full);
        }
    }
    return try found.toOwnedSlice(allocator);
}

pub fn findInstallationsForPlatform(allocator: std.mem.Allocator, plat: Platform): ![][]const u8 {
    return switch (plat) {
        .darwin => try darwin(allocator),
        .linux => try linux(allocator),
        .win32 => try win32(allocator),
        .wsl => try wsl(allocator),
        .other => error.UnsupportedPlatform,
    };
}
