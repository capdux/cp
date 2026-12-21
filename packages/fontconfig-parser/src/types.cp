// packages/fontconfig-parser/src/types.cp — Fontconfig DOM types: Dir, Alias, Config, SelectFont, MatchRule
// 1:1 port of crates.io/fontconfig-parser@0.5.9 `src/types/{alias,config,dir,match_,selectfont}.rs`

import { IntOrRange, Property } from "./value.cp";

const std = @import("std");

/// `<alias>` element mapping a font family to preferred, accepted, and default fallback families.
pub struct Alias {
    alias: []const u8 = "";
    prefer: []const []const u8 = [];
    accept: []const []const u8 = [];
    default_families: []const []const u8 = [];
}

/// `<config>` element containing `<rescan>` intervals and `<blank>` codepoint ranges.
pub struct Config {
    rescans: []const u32 = [];
    blanks: []const IntOrRange = [];
}

/// `prefix` attribute on `<dir>`, `<cachedir>`, `<include>`, and `<remap-dir>`.
pub enum DirPrefix {
    Default,
    Cwd,
    Xdg,
    Relative,

    pub static fn fromStr(s: []const u8): DirPrefix? {
        if (std.mem.eql(u8, s, "default")) return DirPrefix.Default;
        if (std.mem.eql(u8, s, "cwd")) return DirPrefix.Cwd;
        if (std.mem.eql(u8, s, "xdg")) return DirPrefix.Xdg;
        if (std.mem.eql(u8, s, "relative")) return DirPrefix.Relative;
        return null;
    }
}

/// Effective path resolution behavior for a directory prefix.
pub enum PrefixBehavior {
    Config,
    Cwd,
    Xdg,
    Relative,
}

fn nonEmptyEnv(key: []const u8): ([]const u8)? {
    if (key.len == 0 || key.len >= 255) return null;
    let zbuf: [256]u8 = undefined;
    let i: usize = 0;
    while (i < key.len) : (i += 1) {
        zbuf[i] = key[i];
    }
    zbuf[key.len] = 0;
    const raw = std.c.getenv(zbuf[0..key.len :0].ptr) ?? return null;
    const val = std.mem.span(raw);
    if (val.len == 0) return null;
    return val;
}

fn joinPaths(alloc: std.mem.Allocator, base: []const u8, child: []const u8): ![]const u8 {
    if (child.len == 0) return try unsafe { alloc.dupe(u8, base) };
    if (base.len == 0) return try unsafe { alloc.dupe(u8, child) };
    const has_slash = base[base.len - 1] == '/';
    const total = base.len + child.len + (if (has_slash) 0 as usize else 1 as usize);
    let out = try unsafe { alloc.alloc(u8, total) };
    let pos: usize = 0;
    let i: usize = 0;
    while (i < base.len) : (i += 1) {
        out[pos] = base[i];
        pos += 1;
    }
    if (!has_slash) {
        out[pos] = '/';
        pos += 1;
    }
    let j: usize = 0;
    while (j < child.len) : (j += 1) {
        out[pos] = child[j];
        pos += 1;
    }
    return out;
}

fn expandTilde(alloc: std.mem.Allocator, p: []const u8): ![]const u8 {
    if (p.len >= 1 && p[0] == '~' && (p.len == 1 || p[1] == '/')) {
        const home = nonEmptyEnv("HOME") ?? "/";
        const rest = if (p.len > 2) p[2..] else "";
        return joinPaths(alloc, home, rest);
    }
    return try unsafe { alloc.dupe(u8, p) };
}

fn parentDir(p: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, p, '/')) {
        if (idx == 0) return "/";
        return p[0..idx];
    }
    return ".";
}

fn resolveDirPath(
    alloc: std.mem.Allocator,
    raw_path: []const u8,
    prefix: DirPrefix,
    default_behavior: PrefixBehavior,
    xdg_env: []const u8,
    xdg_fallback: []const u8,
    config_file_path: []const u8,
): ![]const u8 {
    const expanded = try expandTilde(alloc, raw_path);
    if (expanded.len > 0 && expanded[0] == '/') {
        return expanded;
    }
    const behavior = switch (prefix) {
        .Default => default_behavior,
        .Cwd => PrefixBehavior.Cwd,
        .Xdg => PrefixBehavior.Xdg,
        .Relative => PrefixBehavior.Relative,
    };
    return switch (behavior) {
        .Config => blk: {
            const fc_base = nonEmptyEnv("FONTCONFIG_PATH") ?? "/etc/fonts";
            break :blk try joinPaths(alloc, fc_base, expanded);
        },
        .Cwd => try joinPaths(alloc, ".", expanded),
        .Relative => try joinPaths(alloc, parentDir(config_file_path), expanded),
        .Xdg => blk: {
            let base: []const u8 = "";
            if (ev := nonEmptyEnv(xdg_env)) {
                const ev_exp = try expandTilde(alloc, ev);
                if (ev_exp.len > 0 && ev_exp[0] == '/') {
                    base = ev_exp;
                }
            }
            if (base.len == 0) {
                base = try expandTilde(alloc, xdg_fallback);
            }
            break :blk try joinPaths(alloc, base, expanded);
        },
    };
}

/// `<dir>` element specifying a font directory.
pub struct Dir {
    prefix: DirPrefix = DirPrefix.Default;
    salt: []const u8 = "";
    path: []const u8 = "";

    pub const XDG_ENV: []const u8 = "XDG_DATA_HOME";
    pub const XDG_FALLBACK_PATH: []const u8 = "~/.local/share";

    pub fn calculatePath(alloc: std.mem.Allocator, config_file_path: []const u8): ![]const u8 {
        return resolveDirPath(alloc, _.path, _.prefix, PrefixBehavior.Cwd, Dir.XDG_ENV, Dir.XDG_FALLBACK_PATH, config_file_path);
    }
}

/// `<cachedir>` element specifying a font cache directory.
pub struct CacheDir {
    prefix: DirPrefix = DirPrefix.Default;
    path: []const u8 = "";

    pub const XDG_ENV: []const u8 = "XDG_CACHE_HOME";
    pub const XDG_FALLBACK_PATH: []const u8 = "~/.cache";

    pub fn calculatePath(alloc: std.mem.Allocator, config_file_path: []const u8): ![]const u8 {
        return resolveDirPath(alloc, _.path, _.prefix, PrefixBehavior.Cwd, CacheDir.XDG_ENV, CacheDir.XDG_FALLBACK_PATH, config_file_path);
    }
}

/// `<include>` element referencing an additional configuration file or directory.
pub struct Include {
    prefix: DirPrefix = DirPrefix.Default;
    ignore_missing: bool = false;
    path: []const u8 = "";

    pub const XDG_ENV: []const u8 = "XDG_CONFIG_HOME";
    pub const XDG_FALLBACK_PATH: []const u8 = "~/.config";

    pub fn calculatePath(alloc: std.mem.Allocator, config_file_path: []const u8): ![]const u8 {
        return resolveDirPath(alloc, _.path, _.prefix, PrefixBehavior.Config, Include.XDG_ENV, Include.XDG_FALLBACK_PATH, config_file_path);
    }
}

/// `<remap-dir>` element mapping a directory path to `as-path` in cached information.
pub struct RemapDir {
    prefix: DirPrefix = DirPrefix.Default;
    as_path: []const u8 = "";
    salt: []const u8 = "";
    path: []const u8 = "";

    pub const XDG_ENV: []const u8 = "XDG_CONFIG_HOME";
    pub const XDG_FALLBACK_PATH: []const u8 = "~/.config";

    pub fn calculatePath(alloc: std.mem.Allocator, config_file_path: []const u8): ![]const u8 {
        return resolveDirPath(alloc, _.path, _.prefix, PrefixBehavior.Cwd, RemapDir.XDG_ENV, RemapDir.XDG_FALLBACK_PATH, config_file_path);
    }
}

/// Resolved directory entry stored in `FontConfig.dirs`.
pub struct DirData {
    path: []const u8 = "";
    salt: []const u8 = "";
}

/// Resolved remapped directory entry stored in `FontConfig.remap_dirs`.
pub struct RemapDirData {
    path: []const u8 = "";
    salt: []const u8 = "";
    as_path: []const u8 = "";
}

/// Match predicate inside `<acceptfont>` / `<rejectfont>`: either `<pattern>` or `<glob>`.
pub enum FontMatchKind {
    Pattern,
    Glob,
}

pub struct FontMatch {
    kind: FontMatchKind = FontMatchKind.Glob;
    pattern: []const Property = [];
    glob: []const u8 = "";
}

/// `<selectfont>` element containing accepted and rejected font match lists.
pub struct SelectFont {
    accepts: []const FontMatch = [];
    rejects: []const FontMatch = [];
}

/// `target` attribute of `<match>`.
pub enum MatchTarget {
    Pattern,
    Font,
    Scan,

    pub static fn fromStr(s: []const u8): MatchTarget? {
        if (std.mem.eql(u8, s, "pattern")) return MatchTarget.Pattern;
        if (std.mem.eql(u8, s, "font")) return MatchTarget.Font;
        if (std.mem.eql(u8, s, "scan")) return MatchTarget.Scan;
        return null;
    }
}

/// `target` attribute of `<test>`.
pub enum TestTarget {
    Default,
    Pattern,
    Font,
    Scan,

    pub static fn fromStr(s: []const u8): TestTarget? {
        if (std.mem.eql(u8, s, "default")) return TestTarget.Default;
        if (std.mem.eql(u8, s, "pattern")) return TestTarget.Pattern;
        if (std.mem.eql(u8, s, "font")) return TestTarget.Font;
        if (std.mem.eql(u8, s, "scan")) return TestTarget.Scan;
        return null;
    }
}

/// `compare` attribute of `<test>`.
pub enum TestCompare {
    Eq,
    NotEq,
    Less,
    LessEq,
    More,
    MoreEq,
    Contains,
    NotContains,

    pub static fn fromStr(s: []const u8): TestCompare? {
        if (std.mem.eql(u8, s, "eq")) return TestCompare.Eq;
        if (std.mem.eql(u8, s, "not_eq")) return TestCompare.NotEq;
        if (std.mem.eql(u8, s, "less")) return TestCompare.Less;
        if (std.mem.eql(u8, s, "less_eq")) return TestCompare.LessEq;
        if (std.mem.eql(u8, s, "more")) return TestCompare.More;
        if (std.mem.eql(u8, s, "more_eq")) return TestCompare.MoreEq;
        if (std.mem.eql(u8, s, "contains")) return TestCompare.Contains;
        if (std.mem.eql(u8, s, "not_contains")) return TestCompare.NotContains;
        return null;
    }
}

/// `qual` attribute of `<test>`.
pub enum TestQual {
    Any,
    All,

    pub static fn fromStr(s: []const u8): TestQual? {
        if (std.mem.eql(u8, s, "any")) return TestQual.Any;
        if (std.mem.eql(u8, s, "all")) return TestQual.All;
        return null;
    }
}

/// `<test>` element inside `<match>`.
pub struct TestRule {
    qual: TestQual = TestQual.Any;
    target: TestTarget = TestTarget.Default;
    compare: TestCompare = TestCompare.Eq;
    value: Property = Property.default();
}

/// `binding` attribute of `<edit>`.
pub enum EditBinding {
    Strong,
    Weak,
    Same,

    pub static fn fromStr(s: []const u8): EditBinding? {
        if (std.mem.eql(u8, s, "strong")) return EditBinding.Strong;
        if (std.mem.eql(u8, s, "weak")) return EditBinding.Weak;
        if (std.mem.eql(u8, s, "same")) return EditBinding.Same;
        return null;
    }
}

/// `mode` attribute of `<edit>`.
pub enum EditMode {
    Assign,
    AssignReplace,
    Prepend,
    PrependFirst,
    Append,
    AppendLast,
    Delete,
    DeleteAll,

    pub static fn fromStr(s: []const u8): EditMode? {
        if (std.mem.eql(u8, s, "assign")) return EditMode.Assign;
        if (std.mem.eql(u8, s, "assign_replace")) return EditMode.AssignReplace;
        if (std.mem.eql(u8, s, "prepend")) return EditMode.Prepend;
        if (std.mem.eql(u8, s, "prepend_first")) return EditMode.PrependFirst;
        if (std.mem.eql(u8, s, "append")) return EditMode.Append;
        if (std.mem.eql(u8, s, "append_last")) return EditMode.AppendLast;
        if (std.mem.eql(u8, s, "delete")) return EditMode.Delete;
        if (std.mem.eql(u8, s, "delete_all")) return EditMode.DeleteAll;
        return null;
    }
}

/// `<edit>` element inside `<match>`.
pub struct EditRule {
    mode: EditMode = EditMode.Assign;
    binding: EditBinding = EditBinding.Weak;
    value: Property = Property.default();
}

/// `<match>` element containing tests and edits.
pub struct MatchRule {
    target: MatchTarget = MatchTarget.Pattern;
    tests: []const TestRule = [];
    edits: []const EditRule = [];
}

/// Discriminant for top-level children of `<fontconfig>`.
pub enum ConfigPartKind {
    Description,
    SelectFont,
    Dir,
    CacheDir,
    Include,
    Match,
    Config,
    Alias,
    RemapDir,
    ResetDirs,
}

/// A parsed top-level `<fontconfig>` directive (`fontconfig_parser::ConfigPart`).
pub struct ConfigPart {
    kind: ConfigPartKind = ConfigPartKind.ResetDirs;
    description: []const u8 = "";
    select_font: SelectFont = SelectFont{},
    dir: Dir = Dir{},
    cache_dir: CacheDir = CacheDir{},
    include: Include = Include{},
    match_rule: MatchRule = MatchRule{},
    config: Config = Config{},
    alias: Alias = Alias{},
    remap_dir: RemapDir = RemapDir{},
}
