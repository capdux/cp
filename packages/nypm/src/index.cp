// Source: npm/nypm@0.6.12 (https://github.com/unjs/nypm, MIT) | Upstream LOC: 534 -> CP LOC: 625 (117.0%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { exists, readFileSync, remove } from "cap:fs";
import { joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField } from "cap:json";
import { strEq, startsWith } from "cap:ascii";

pub const NO_PACKAGE_MANAGER_DETECTED_ERROR_MSG: []const u8 = "No package manager auto-detected.";

pub struct PackageManager {
    pub name: []const u8,
    pub command: []const u8,
    pub version: ([]const u8)? = null,
    pub major_version: ([]const u8)? = null,
    pub build_meta: ([]const u8)? = null,
    pub lock_files: []const []const u8 = [],
    pub extra_files: []const []const u8 = [],
    pub warning: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (w := _.warning) unsafe { allocator.free(w); }
    }
}

const NPM_LOCKS: [1][]const u8 = ["package-lock.json"];
const AUBE_LOCKS: [1][]const u8 = ["aube-lock.yaml"];
const NUB_LOCKS: [1][]const u8 = ["nub.lock"];
const UPM_LOCKS: [1][]const u8 = ["upm.lock"];
const PNPM_LOCKS: [1][]const u8 = ["pnpm-lock.yaml"];
const PNPM_FILES: [1][]const u8 = ["pnpm-workspace.yaml"];
const BUN_LOCKS: [2][]const u8 = ["bun.lockb", "bun.lock"];
const YARN_LOCKS: [1][]const u8 = ["yarn.lock"];
const YARN_FILES: [1][]const u8 = [".yarnrc.yml"];
const DENO_LOCKS: [1][]const u8 = ["deno.lock"];
const DENO_FILES: [1][]const u8 = ["deno.json"];

pub const PACKAGE_MANAGERS: [8]PackageManager = [
    PackageManager{ name: "npm", command: "npm", lock_files: &NPM_LOCKS },
    PackageManager{ name: "aube", command: "aube", lock_files: &AUBE_LOCKS },
    PackageManager{ name: "nub", command: "nub", lock_files: &NUB_LOCKS },
    PackageManager{ name: "upm", command: "upm", lock_files: &UPM_LOCKS },
    PackageManager{ name: "pnpm", command: "pnpm", lock_files: &PNPM_LOCKS, extra_files: &PNPM_FILES },
    PackageManager{ name: "bun", command: "bun", lock_files: &BUN_LOCKS },
    PackageManager{ name: "yarn", command: "yarn", lock_files: &YARN_LOCKS, extra_files: &YARN_FILES },
    PackageManager{ name: "deno", command: "deno", lock_files: &DENO_LOCKS, extra_files: &DENO_FILES },
];

pub fn findPackageManager(name: []const u8): PackageManager? {
    for (i of 0..PACKAGE_MANAGERS.len) {
        if (strEq(PACKAGE_MANAGERS[i].name, name)) return PACKAGE_MANAGERS[i];
    }
    return null;
}

pub fn isValidPmName(name: []const u8): bool {
    if (name.len == 0 || strEq(name, "-")) return false;
    let start: usize = 0;
    if (name[0] == '@') {
        const slash = std.mem.indexOfScalar(u8, name, '/') orelse return false;
        if (slash <= 1 || slash + 1 >= name.len) return false;
        if (!isValidPmSegment(name[1..slash])) return false;
        start = slash + 1;
    }
    return isValidPmSegment(name[start..]);
}

fn isValidPmSegment(seg: []const u8): bool {
    if (seg.len == 0) return false;
    const c0 = seg[0];
    const ok0 = (c0 >= 'a' && c0 <= 'z') || (c0 >= '0' && c0 <= '9') || c0 == '-' || c0 == '~';
    if (!ok0) return false;
    for (i of 1..seg.len) {
        const c = seg[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '.' || c == '_' || c == '~';
        if (!ok) return false;
    }
    return true;
}

fn sanitizeWordChars(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (i of 0..input.len) {
        const c = input[i];
        const is_word = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_';
        if (is_word) try out.appendByte(c);
    }
    return try out.toOwnedSlice();
}

pub struct ParsedPmField {
    pub name: []u8,
    pub version: ([]const u8)? = null,
    pub build_meta: ([]const u8)? = null,
    pub warning: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (w := _.warning) unsafe { allocator.free(w); }
    }
}

pub fn parsePackageManagerField(allocator: std.mem.Allocator, field: []const u8): !ParsedPmField {
    const at = std.mem.indexOfScalar(u8, field, '@');
    const raw_name = if (idx := at) field[0..idx] else field;
    const ver_part = if (idx := at) field[(idx + 1)..] else "";
    let version: ([]const u8)? = null;
    let build_meta: ([]const u8)? = null;
    if (ver_part.len > 0) {
        if (plus := std.mem.indexOfScalar(u8, ver_part, '+')) {
            version = ver_part[0..plus];
            build_meta = ver_part[(plus + 1)..];
        } else {
            version = ver_part;
        }
    }
    if (isValidPmName(raw_name)) {
        return ParsedPmField{
            name: try unsafe { allocator.dupe(u8, raw_name) },
            version: version,
            build_meta: build_meta,
        };
    }
    const sanitized = try sanitizeWordChars(allocator, raw_name);
    const warn = try std.fmt.allocPrint(
        allocator,
        "Abnormal characters found in `packageManager` field, sanitizing from `{s}` to `{s}`",
        .{ raw_name, sanitized },
    );
    return ParsedPmField{
        name: sanitized,
        version: version,
        build_meta: build_meta,
        warning: warn,
    };
}

fn findJsonField(fields: []JsonField, key: []const u8): JsonValue? {
    for (i of 0..fields.len) {
        if (strEq(fields[i].key, key)) return fields[i].value;
    }
    return null;
}

pub fn parseDevEnginesPackageManager(allocator: std.mem.Allocator, dev_engines: JsonValue): !ParsedPmField? {
    if (dev_engines.tag != .Object) return null;
    const pm_val = findJsonField(dev_engines.obj_val, "packageManager") orelse return null;
    let entry = pm_val;
    if (entry.tag == .Array) {
        if (entry.arr_val.len == 0) return null;
        entry = entry.arr_val[0];
    }
    if (entry.tag != .Object) return null;
    const name_val = findJsonField(entry.obj_val, "name") orelse return null;
    if (name_val.tag != .String || name_val.str_val.len == 0) return null;
    const raw_name = name_val.str_val;
    let version: ([]const u8)? = null;
    if (ver_val := findJsonField(entry.obj_val, "version")) {
        if (ver_val.tag == .String) version = ver_val.str_val;
    }
    if (isValidPmName(raw_name)) {
        return ParsedPmField{
            name: try unsafe { allocator.dupe(u8, raw_name) },
            version: version,
        };
    }
    const sanitized = try sanitizeWordChars(allocator, raw_name);
    const warn = try std.fmt.allocPrint(
        allocator,
        "Abnormal characters found in `devEngines.packageManager` field, sanitizing from `{s}` to `{s}`",
        .{ raw_name, sanitized },
    );
    return ParsedPmField{ name: sanitized, version: version, warning: warn };
}

fn firstDigits(s: []const u8): ([]const u8)? {
    let start: usize = 0;
    while (start < s.len && (s[start] < '0' || s[start] > '9')) start += 1;
    if (start >= s.len) return null;
    let end = start;
    while (end < s.len && s[end] >= '0' && s[end] <= '9') end += 1;
    return s[start..end];
}

fn joinPathBuf(dir: []const u8, file: []const u8, buf: []u8): []const u8 {
    const parts: [2][]const u8 = [dir, file];
    return joinPosix(parts[0..], buf);
}

pub struct DetectOptions {
    pub include_parent_dirs: bool = true,
    pub ignore_lock_file: bool = false,
    pub ignore_package_json: bool = false,
    pub ignore_argv: bool = false,
    pub argv1: ([]const u8)? = null,
}

pub fn detectPackageManager(allocator: std.mem.Allocator, cwd: []const u8, opts: DetectOptions): !PackageManager? {
    let dir = if (cwd.len == 0) "." else cwd;
    let path_buf: [4096]u8 = undefined;

    while (true) {
        if (!opts.ignore_package_json) {
            const pkg_path = joinPathBuf(dir, "package.json", path_buf[0..]);
            if (exists(pkg_path)) {
                const raw = readFileSync(pkg_path);
                if (parsed_json := JSON.parse(allocator, raw) catch null) {
                    if (parsed_json.tag == .Object) {
                        if (pm_val := findJsonField(parsed_json.obj_val, "packageManager")) {
                            if (pm_val.tag == .String && pm_val.str_val.len > 0) {
                                let pf = try parsePackageManagerField(allocator, pm_val.str_val);
                                const ver = pf.version orelse "0.0.0";
                                const dot = std.mem.indexOfScalar(u8, ver, '.') orelse ver.len;
                                const major = ver[0..dot];
                                const base = findPackageManager(pf.name);
                                return PackageManager{
                                    name: pf.name,
                                    command: pf.name,
                                    version: ver,
                                    major_version: major,
                                    build_meta: pf.build_meta,
                                    lock_files: if (b := base) b.lock_files else [],
                                    extra_files: if (b := base) b.extra_files else [],
                                    warning: pf.warning,
                                };
                            }
                        }
                        if (de_val := findJsonField(parsed_json.obj_val, "devEngines")) {
                            if (pf_opt := try parseDevEnginesPackageManager(allocator, de_val)) {
                                const major = if (v := pf_opt.version) firstDigits(v) else null;
                                const base = findPackageManager(pf_opt.name);
                                return PackageManager{
                                    name: pf_opt.name,
                                    command: pf_opt.name,
                                    version: pf_opt.version,
                                    major_version: major,
                                    lock_files: if (b := base) b.lock_files else [],
                                    extra_files: if (b := base) b.extra_files else [],
                                    warning: pf_opt.warning,
                                };
                            }
                        }
                    }
                }
            }
            const deno_path = joinPathBuf(dir, "deno.json", path_buf[0..]);
            if (exists(deno_path)) return findPackageManager("deno");
        }

        if (!opts.ignore_lock_file) {
            for (i of 0..PACKAGE_MANAGERS.len) {
                const pm = PACKAGE_MANAGERS[i];
                for (li of 0..pm.lock_files.len) {
                    const candidate = joinPathBuf(dir, pm.lock_files[li], path_buf[0..]);
                    if (exists(candidate)) return pm;
                }
                for (fi of 0..pm.extra_files.len) {
                    const candidate = joinPathBuf(dir, pm.extra_files[fi], path_buf[0..]);
                    if (exists(candidate)) return pm;
                }
            }
        }

        if (!opts.include_parent_dirs) break;
        const parent = std.fs.path.dirname(dir) orelse dir;
        if (strEq(parent, dir)) break;
        dir = parent;
    }

    if (!opts.ignore_argv) {
        if (arg := opts.argv1) {
            for (i of 0..PACKAGE_MANAGERS.len) {
                const pm = PACKAGE_MANAGERS[i];
                let needle_buf: [64]u8 = undefined;
                const needle = std.fmt.bufPrint(&needle_buf, "/{s}", .{pm.command}) catch continue;
                if (std.mem.indexOf(u8, arg, needle) != null) return pm;
                const dot_needle = std.fmt.bufPrint(&needle_buf, "/.{s}", .{pm.command}) catch continue;
                if (std.mem.indexOf(u8, arg, dot_needle) != null) return pm;
            }
        }
    }
    return null;
}

pub struct WorkspaceOptions {
    pub workspace: bool = false,
    pub workspace_pkg: ([]const u8)? = null,
    pub yarn_berry: bool = false,
}

pub fn appendWorkspaceArgs(out: *std.ArrayList([]const u8), allocator: std.mem.Allocator, pm_name: []const u8, opts: WorkspaceOptions): !void {
    if (!opts.workspace && opts.workspace_pkg == null) return;
    let pkg: ([]const u8)? = null;
    if (p := opts.workspace_pkg) {
        if (p.len > 0) pkg = p;
    }

    if (strEq(pm_name, "pnpm") || strEq(pm_name, "aube") || strEq(pm_name, "nub")) {
        if (p := pkg) {
            try out.append(allocator, "--filter");
            try out.append(allocator, p);
        } else {
            try out.append(allocator, "--workspace-root");
        }
    } else if (strEq(pm_name, "npm")) {
        if (p := pkg) {
            try out.append(allocator, "-w");
            try out.append(allocator, p);
        } else {
            try out.append(allocator, "--workspaces");
        }
    } else if (strEq(pm_name, "upm")) {
        if (p := pkg) {
            try out.append(allocator, "-w");
            try out.append(allocator, p);
        }
    } else if (strEq(pm_name, "yarn")) {
        if (opts.yarn_berry) {
            if (p := pkg) {
                try out.append(allocator, "workspace");
                try out.append(allocator, p);
            }
        } else {
            if (p := pkg) {
                try out.append(allocator, "--cwd");
                try out.append(allocator, p);
            } else {
                try out.append(allocator, "-W");
            }
        }
    }
}

pub struct CommandSpec {
    pub command: []const u8,
    pub args: [][]const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.args); }
    }
}

pub fn fmtCommand(allocator: std.mem.Allocator, parts: []const []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let count: usize = 0;
    for (i of 0..parts.len) {
        const arg = parts[i];
        if (arg.len == 0) continue;
        if (count > 0) try out.appendByte(' ');
        if (count > 0 && std.mem.indexOfScalar(u8, arg, ' ') != null) {
            try out.appendByte('"');
            try out.appendSlice(arg);
            try out.appendByte('"');
        } else {
            try out.appendSlice(arg);
        }
        count += 1;
    }
    return try out.toOwnedSlice();
}

pub struct DlxOptions {
    pub args: []const []const u8 = [],
    pub packages: []const []const u8 = [],
    pub short: bool = false,
}

pub fn dlxArgs(allocator: std.mem.Allocator, pm_name: []const u8, pkg_name: []const u8, opts: DlxOptions): ![][]u8 {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { allocator.free(out.items[i]); }
        out.deinit(allocator);
    }

    if (strEq(pm_name, "npm")) {
        if (opts.short) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "npx") });
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "npm") });
            try out.append(allocator, try unsafe { allocator.dupe(u8, "exec") });
        }
    } else if (strEq(pm_name, "yarn")) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, "yarn") });
        try out.append(allocator, try unsafe { allocator.dupe(u8, "dlx") });
    } else if (strEq(pm_name, "pnpm")) {
        if (opts.short) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "pnpx") });
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "pnpm") });
            try out.append(allocator, try unsafe { allocator.dupe(u8, "dlx") });
        }
    } else if (strEq(pm_name, "bun")) {
        if (opts.short) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "bunx") });
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "bun") });
            try out.append(allocator, try unsafe { allocator.dupe(u8, "x") });
        }
    } else if (strEq(pm_name, "deno")) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, "deno") });
        try out.append(allocator, try unsafe { allocator.dupe(u8, "run") });
        try out.append(allocator, try unsafe { allocator.dupe(u8, "-A") });
    } else if (strEq(pm_name, "aube")) {
        if (opts.short) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "aubx") });
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "aube") });
            try out.append(allocator, try unsafe { allocator.dupe(u8, "dlx") });
        }
    } else if (strEq(pm_name, "nub")) {
        if (opts.short) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "nubx") });
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "nub") });
            try out.append(allocator, try unsafe { allocator.dupe(u8, "dlx") });
        }
    } else {
        if (opts.short) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "upx") });
        } else {
            try out.append(allocator, try unsafe { allocator.dupe(u8, "upm") });
            try out.append(allocator, try unsafe { allocator.dupe(u8, "exec") });
        }
    }

    const is_deno = strEq(pm_name, "deno");
    if (!is_deno && opts.packages.len > 0) {
        const flag = if (opts.short && (strEq(pm_name, "npm") || strEq(pm_name, "yarn"))) "-p" else "--package";
        for (i of 0..opts.packages.len) {
            try out.append(allocator, try std.fmt.allocPrint(allocator, "{s}={s}", .{ flag, opts.packages[i] }));
        }
    }

    if (is_deno && !startsWith(pkg_name, "npm:")) {
        try out.append(allocator, try std.fmt.allocPrint(allocator, "npm:{s}", .{pkg_name}));
    } else {
        try out.append(allocator, try unsafe { allocator.dupe(u8, pkg_name) });
    }

    if (strEq(pm_name, "npm") && !opts.short && opts.args.len > 0) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, "--") });
    }
    for (i of 0..opts.args.len) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, opts.args[i]) });
    }
    return try out.toOwnedSlice(allocator);
}

pub struct InstallCmdOptions {
    pub frozen_lock_file: bool = false,
    pub short: bool = false,
    pub ignore_workspace: bool = false,
}

pub fn installDependenciesCommand(allocator: std.mem.Allocator, pm_name: []const u8, opts: InstallCmdOptions): ![]u8 {
    let parts = ManagedVec<[]const u8>.init(allocator);
    try parts.push(pm_name);
    const install_cmd = if (opts.short && !strEq(pm_name, "aube")) "i" else "install";
    if (opts.frozen_lock_file) {
        if (strEq(pm_name, "npm")) {
            try parts.push("ci");
        } else if (strEq(pm_name, "yarn")) {
            try parts.push(install_cmd);
            try parts.push("--immutable");
        } else if (strEq(pm_name, "deno")) {
            try parts.push(install_cmd);
            try parts.push("--frozen");
        } else {
            try parts.push(install_cmd);
            try parts.push("--frozen-lockfile");
        }
    } else {
        try parts.push(install_cmd);
    }
    if (opts.ignore_workspace && strEq(pm_name, "pnpm")) {
        try parts.push("--ignore-workspace");
    }
    return try fmtCommand(allocator, parts.items);
}

pub struct AddCmdOptions {
    pub dev: bool = false,
    pub global: bool = false,
    pub short: bool = false,
    pub workspace: bool = false,
    pub workspace_pkg: ([]const u8)? = null,
    pub yarn_berry: bool = false,
}

fn needsDenoPrefix(name: []const u8): bool {
    return !startsWith(name, "npm:") && !startsWith(name, "jsr:") && !startsWith(name, "file:");
}

pub fn addDependencyCommand(allocator: std.mem.Allocator, pm_name: []const u8, names: []const []const u8, opts: AddCmdOptions): ![]u8 {
    let parts: std.ArrayList([]const u8) = .empty;
    defer parts.deinit(allocator);
    let owned_deno = ManagedVec<[]u8>.init(allocator);
    defer {
        for (i of 0..owned_deno.items.len) unsafe { allocator.free(owned_deno.items[i]); }
        owned_deno.deinit();
    }

    try parts.append(allocator, pm_name);
    const ws = WorkspaceOptions{
        workspace: opts.workspace,
        workspace_pkg: opts.workspace_pkg,
        yarn_berry: opts.yarn_berry,
    };

    if (strEq(pm_name, "yarn")) {
        try appendWorkspaceArgs(&parts, allocator, pm_name, ws);
        if (opts.global && !opts.yarn_berry) try parts.append(allocator, "global");
        try parts.append(allocator, "add");
        if (opts.dev) try parts.append(allocator, if (opts.short) "-D" else "--dev");
    } else {
        const verb = if (strEq(pm_name, "npm")) (if (opts.short) "i" else "install") else "add";
        try parts.append(allocator, verb);
        try appendWorkspaceArgs(&parts, allocator, pm_name, ws);
        if (opts.dev) {
            if (opts.short) {
                try parts.append(allocator, "-D");
            } else if (strEq(pm_name, "npm") || strEq(pm_name, "pnpm") || strEq(pm_name, "aube") || strEq(pm_name, "nub")) {
                try parts.append(allocator, "--save-dev");
            } else {
                try parts.append(allocator, "--dev");
            }
        }
        if (opts.global) try parts.append(allocator, "-g");
    }

    const is_deno = strEq(pm_name, "deno");
    for (i of 0..names.len) {
        if (is_deno && needsDenoPrefix(names[i])) {
            const pref = try std.fmt.allocPrint(allocator, "npm:{s}", .{names[i]});
            try owned_deno.push(pref);
            try parts.append(allocator, pref);
        } else {
            try parts.append(allocator, names[i]);
        }
    }
    return try fmtCommand(allocator, parts.items);
}

pub fn removeDependencyCommand(allocator: std.mem.Allocator, pm_name: []const u8, names: []const []const u8, opts: AddCmdOptions): ![]u8 {
    let parts: std.ArrayList([]const u8) = .empty;
    defer parts.deinit(allocator);
    try parts.append(allocator, pm_name);
    const ws = WorkspaceOptions{
        workspace: opts.workspace,
        workspace_pkg: opts.workspace_pkg,
        yarn_berry: opts.yarn_berry,
    };
    if (strEq(pm_name, "yarn")) {
        if (opts.global && !opts.yarn_berry) try parts.append(allocator, "global");
        try appendWorkspaceArgs(&parts, allocator, pm_name, ws);
        try parts.append(allocator, "remove");
        if (opts.dev) try parts.append(allocator, "-D");
        if (opts.global) try parts.append(allocator, "-g");
    } else {
        try parts.append(allocator, if (strEq(pm_name, "npm")) "uninstall" else "remove");
        try appendWorkspaceArgs(&parts, allocator, pm_name, ws);
        if (opts.dev && !strEq(pm_name, "upm")) try parts.append(allocator, "-D");
        if (opts.global) try parts.append(allocator, "-g");
    }
    for (i of 0..names.len) try parts.append(allocator, names[i]);
    return try fmtCommand(allocator, parts.items);
}

pub fn runScriptCommand(allocator: std.mem.Allocator, pm_name: []const u8, script_name: []const u8, args: []const []const u8): ![]u8 {
    let parts = ManagedVec<[]const u8>.init(allocator);
    try parts.push(pm_name);
    try parts.push(if (strEq(pm_name, "deno")) "task" else "run");
    try parts.push(script_name);
    for (i of 0..args.len) try parts.push(args[i]);
    return try fmtCommand(allocator, parts.items);
}

pub fn dlxCommand(allocator: std.mem.Allocator, pm_name: []const u8, pkg_name: []const u8, opts: DlxOptions): ![]u8 {
    const owned = try dlxArgs(allocator, pm_name, pkg_name, opts);
    defer {
        for (i of 0..owned.len) unsafe { allocator.free(owned[i]); }
        unsafe { allocator.free(owned); }
    }
    let slices = ManagedVec<[]const u8>.init(allocator);
    for (i of 0..owned.len) try slices.push(owned[i]);
    return try fmtCommand(allocator, slices.items);
}

pub fn doesDependencyExist(cwd: []const u8, pkg_name: []const u8): bool {
    let buf: [4096]u8 = undefined;
    const parts: [3][]const u8 = [cwd, "node_modules", pkg_name];
    const candidate = joinPosix(parts[0..], buf[0..]);
    return exists(candidate);
}

pub fn isDedupeSupported(pm_name: []const u8): bool {
    return !strEq(pm_name, "bun") && !strEq(pm_name, "deno");
}

pub fn dedupeCommand(allocator: std.mem.Allocator, pm_name: []const u8, yarn_v1: bool): ![]u8 {
    if (!isDedupeSupported(pm_name)) {
        return try installDependenciesCommand(allocator, pm_name, InstallCmdOptions{});
    }
    const sub = if (strEq(pm_name, "yarn") && yarn_v1) "install" else "dedupe";
    const parts: [2][]const u8 = [pm_name, sub];
    return try fmtCommand(allocator, &parts);
}

pub fn removeLockfiles(cwd: []const u8, pm: PackageManager) {
    let buf: [4096]u8 = undefined;
    for (i of 0..pm.lock_files.len) {
        const p = joinPathBuf(cwd, pm.lock_files[i], buf[0..]);
        if (exists(p)) remove(p);
    }
    if (strEq(pm.name, "upm")) {
        const p = joinPathBuf(cwd, "node_modules/.upm.lock", buf[0..]);
        if (exists(p)) remove(p);
    }
}
