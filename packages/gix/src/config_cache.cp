// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Configuration cache initialization, git-config file parsing, overrides, env vars, includes, and cached accessors.
// Ported from `src/config/cache/{mod,init,access,incubate,util}.rs` and `src/config/overrides.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsReadFileSync } from "./types.cp";
import { Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ConfigKV,
    RepoConfigFlags,
    RepoPermissions,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
    envVar,
} from "./types.cp";
import {
    AutoCrlf,
    Eol,
    CheckStat,
    DisambiguateKind,
    DiffAlgorithm,
    DiffRenames,
    MergeConflictStyle,
    LogAllRefUpdates,
    ProtocolVersion,
    SshVariant,
    PushDefault,
    GpgFormat,
    UntrackedFilesMode,
    parseConfigBool,
    parseConfigInt,
    parseConfigUint,
    parseObjectHash,
    parseAbbrev,
    parseDisambiguate,
    parseAutoCrlf,
    parseEol,
    parseCheckStat,
    parseDiffAlgorithm,
    parseDiffRenames,
    parseMergeConflictStyle,
    parseLogAllRefUpdates,
    parseProtocolVersion,
    parseSshVariant,
    parsePushDefault,
    parseGpgFormat,
    parseUntrackedFilesMode,
} from "./config_tree.cp";

// ---------------------------------------------------------------------------
// Config Source Precedence
// ---------------------------------------------------------------------------

pub enum ConfigSourceKind {
    System,
    GitInstallation,
    UserGlobal,
    Local,
    Worktree,
    Env,
    Cli,
    Api,

    pub fn rank() -> u8 {
        return switch (_) {
            .System => 10,
            .GitInstallation => 20,
            .UserGlobal => 30,
            .Local => 40,
            .Worktree => 50,
            .Env => 60,
            .Cli => 70,
            .Api => 80,
        };
    }

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .System => "system",
            .GitInstallation => "git",
            .UserGlobal => "global",
            .Local => "local",
            .Worktree => "worktree",
            .Env => "env",
            .Cli => "cli",
            .Api => "api",
        };
    }
}

// ---------------------------------------------------------------------------
// Config Override Parsing (`section.key=value` / `section.sub.key=value`)
// ---------------------------------------------------------------------------

pub struct ParsedKeyParts {
    pub section: []const u8,
    pub subsection: ([]const u8)?,
    pub key: []const u8,
}

pub fn splitConfigKey(full_key: []const u8) -> ParsedKeyParts? {
    const trimmed = trimAsciiWhitespace(full_key);
    if (trimmed.len == 0) return null;
    const first_dot = std.mem.indexOfScalar(u8, trimmed, '.') orelse return null;
    const last_dot = std.mem.lastIndexOfScalar(u8, trimmed, '.') orelse return null;
    if (first_dot == 0 or last_dot + 1 >= trimmed.len) return null;
    const section = trimmed[0..first_dot];
    const key = trimmed[last_dot + 1 ..];
    let subsection: ([]const u8)? = null;
    if (last_dot > first_dot) {
        subsection = trimmed[first_dot + 1 .. last_dot];
    }
    return ParsedKeyParts{
        section: section,
        subsection: subsection,
        key: key,
    };
}

pub struct ConfigOverride {
    pub section: []const u8,
    pub subsection: ([]const u8)?,
    pub key: []const u8,
    pub value: []const u8,

    pub static fn parse(assignment: []const u8) -> ConfigOverride? {
        const eq_idx = std.mem.indexOfScalar(u8, assignment, '=');
        let key_part = assignment;
        let val_part: []const u8 = "true";
        if (idx := eq_idx) {
            key_part = assignment[0..idx];
            val_part = assignment[idx + 1 ..];
        }
        const parts = splitConfigKey(key_part) orelse return null;
        return ConfigOverride{
            section: parts.section,
            subsection: parts.subsection,
            key: parts.key,
            value: val_part,
        };
    }
}

// ---------------------------------------------------------------------------
// Git-Config File Parser (RFC / git-config(1) compatible)
// ---------------------------------------------------------------------------

pub fn unescapeConfigValue(allocator: std.mem.Allocator, raw: []const u8) -> ([]u8)? {
    let out = ByteBuf.empty();
    let in_quotes = false;
    let i: usize = 0;
    while (i < raw.len) {
        const ch = raw[i];
        if (!in_quotes and (ch == '#' or ch == ';')) {
            break;
        }
        if (ch == '"') {
            in_quotes = !in_quotes;
            i += 1;
            continue;
        }
        if (ch == '\\' and i + 1 < raw.len) {
            const next = raw[i + 1];
            const mapped: u8 = switch (next) {
                'n' => '\n',
                't' => '\t',
                'b' => 0x08,
                '"' => '"',
                '\\' => '\\',
                else => next,
            };
            if (!out.append(allocator, mapped)) {
                out.deinit(allocator);
                return null;
            }
            i += 2;
            continue;
        }
        if (!out.append(allocator, ch)) {
            out.deinit(allocator);
            return null;
        }
        i += 1;
    }
    const trimmed = trimAsciiWhitespace(out.slice());
    const result = dupBytes(allocator, trimmed);
    out.deinit(allocator);
    return result;
}

pub fn parseSectionHeader(line: []const u8) -> ConfigCacheSectionRes1? {
    const trimmed = trimAsciiWhitespace(line);
    if (trimmed.len < 3 or trimmed[0] != '[') return null;
    const close_idx = std.mem.lastIndexOfScalar(u8, trimmed, ']') orelse return null;
    const inner = trimAsciiWhitespace(trimmed[1..close_idx]);
    if (inner.len == 0) return null;
    // Check for `[section "subsection"]` or `[section.subsection]`
    if (quote_start := std.mem.indexOfScalar(u8, inner, '"')) {
        const sec = trimAsciiWhitespace(inner[0..quote_start]);
        if (sec.len == 0) return null;
        const rest = inner[quote_start + 1 ..];
        const quote_end = std.mem.lastIndexOfScalar(u8, rest, '"') orelse return null;
        return .{ section: sec, subsection: rest[0..quote_end] };
    }
    if (dot_idx := std.mem.indexOfScalar(u8, inner, '.')) {
        const sec = inner[0..dot_idx];
        const sub = inner[dot_idx + 1 ..];
        if (sec.len == 0) return null;
        return .{ section: sec, subsection: if (sub.len > 0) sub else null };
    }
    return .{ section: inner, subsection: null };
}

pub fn parseGitConfigBytes(
    allocator: std.mem.Allocator,
    data: []const u8,
    source: ConfigSourceKind,
    entries: *GixList<ConfigKV>,
) -> GixError {
    let cur_section: []const u8 = "";
    let cur_subsection: ([]const u8)? = null;
    const rank = source.rank();

    let pos: usize = 0;
    while (pos < data.len) {
        let line_end = pos;
        while (line_end < data.len and data[line_end] != '\n') {
            line_end += 1;
        }
        let raw_line = data[pos..line_end];
        if (raw_line.len > 0 and raw_line[raw_line.len - 1] == '\r') {
            raw_line = raw_line[0 .. raw_line.len - 1];
        }
        pos = if (line_end < data.len) line_end + 1 else data.len;

        const trimmed = trimAsciiWhitespace(raw_line);
        if (trimmed.len == 0 or trimmed[0] == '#' or trimmed[0] == ';') continue;

        if (trimmed[0] == '[') {
            if (hdr := parseSectionHeader(trimmed)) {
                cur_section = hdr.section;
                cur_subsection = hdr.subsection;
            }
            continue;
        }

        if (cur_section.len == 0) continue;

        let key_slice = trimmed;
        let val_raw: []const u8 = "true";
        if (eq_idx := std.mem.indexOfScalar(u8, trimmed, '=')) {
            key_slice = trimAsciiWhitespace(trimmed[0..eq_idx]);
            val_raw = trimAsciiWhitespace(trimmed[eq_idx + 1 ..]);
        }
        if (key_slice.len == 0) continue;

        const sec_dup = dupBytes(allocator, cur_section) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom duplicating section");
        let sub_dup: ([]u8)? = null;
        if (sub := cur_subsection) {
            sub_dup = dupBytes(allocator, sub) orelse {
                allocator.free(sec_dup);
                return GixError.make(GixErrorKind.OutOfMemory, "oom duplicating subsection");
            };
        }
        const key_dup = dupBytes(allocator, key_slice) orelse {
            allocator.free(sec_dup);
            if (sd := sub_dup) allocator.free(sd);
            return GixError.make(GixErrorKind.OutOfMemory, "oom duplicating key");
        };
        const val_dup = unescapeConfigValue(allocator, val_raw) orelse {
            allocator.free(sec_dup);
            if (sd := sub_dup) allocator.free(sd);
            allocator.free(key_dup);
            return GixError.make(GixErrorKind.OutOfMemory, "oom unescaping value");
        };

        const kv = ConfigKV{
            section: sec_dup,
            subsection: sub_dup,
            key: key_dup,
            value: val_dup,
            source_rank: rank,
        };
        if (!entries.append(allocator, kv)) {
            allocator.free(sec_dup);
            if (sd := sub_dup) allocator.free(sd);
            allocator.free(key_dup);
            allocator.free(val_dup);
            return GixError.make(GixErrorKind.OutOfMemory, "oom appending config entry");
        }
    }
    return GixError.ok();
}

// ---------------------------------------------------------------------------
// Filesystem Capabilities & Diff/Merge/Fetch/Http/User Cached Settings
// ---------------------------------------------------------------------------

pub struct FsCapabilities {
    pub precompose_unicode: bool,
    pub ignore_case: bool,
    pub executable_bit: bool,
    pub symlink: bool,

    pub static fn defaultPosix() -> FsCapabilities {
        return FsCapabilities{
            precompose_unicode: false,
            ignore_case: false,
            executable_bit: true,
            symlink: true,
        };
    }

    pub static fn defaults() -> FsCapabilities {
        return FsCapabilities.defaultPosix();
    }

    pub static fn fromConfigFlags(flags: *const RepoConfigFlags) -> FsCapabilities {
        return FsCapabilities{
            precompose_unicode: flags.precompose_unicode,
            ignore_case: flags.ignore_case,
            executable_bit: flags.file_mode,
            symlink: flags.symlinks,
        };
    }
}

pub struct UserSettings {
    pub name: ([]const u8)?,
    pub email: ([]const u8)?,
    pub signing_key: ([]const u8)?,
    pub use_config_only: bool,
}

pub struct DiffSettings {
    pub algorithm: DiffAlgorithm,
    pub renames: DiffRenames,
    pub rename_limit: usize,
    pub context_lines: usize,
    pub external: ([]const u8)?,
}

pub struct MergeSettings {
    pub conflict_style: MergeConflictStyle,
    pub renormalize: bool,
    pub rename_limit: usize?,
}

pub struct FetchSettings {
    pub prune: bool,
    pub prune_tags: bool,
    pub parallel: usize,
    pub write_commit_graph: bool,
    pub negotiation_algorithm: []const u8,
}

pub struct PushSettings {
    pub default_mode: PushDefault,
    pub auto_setup_remote: bool,
    pub follow_tags: bool,
}

pub struct HttpSettings {
    pub proxy: ([]const u8)?,
    pub user_agent: ([]const u8)?,
    pub ssl_verify: bool,
    pub ssl_ca_info: ([]const u8)?,
    pub low_speed_limit: u64,
    pub low_speed_time: u64,
    pub post_buffer: u64,
    pub follow_redirects: []const u8,
}

pub struct SshSettings {
    pub command: ([]const u8)?,
    pub variant: SshVariant,
}

pub struct ExtensionsSettings {
    pub object_format: HashKind,
    pub worktree_config: bool,
    pub relative_worktrees: bool,
    pub partial_clone: ([]const u8)?,
    pub ref_storage: []const u8,
}

pub struct StatusSettings {
    pub show_untracked_files: UntrackedFilesMode,
    pub relative_paths: bool,
}

pub struct PackSettings {
    pub index_version: u32,
    pub threads: usize,
    pub use_bitmaps: bool,
    pub write_reverse_index: bool,
}

pub struct IndexSettings {
    pub skip_hash: bool,
    pub many_files: bool,
    pub sparse: bool,
    pub version: u32?,
}

// ---------------------------------------------------------------------------
// ConfigCache: Initialization, Lookup, Override Application, Flag Incubation
// ---------------------------------------------------------------------------

pub struct CacheInitOptions {
    pub load_system: bool,
    pub load_global: bool,
    pub load_local: bool,
    pub load_worktree: bool,
    pub load_env: bool,
    pub follow_includes: bool,
    pub max_include_depth: u8,
    pub strict_validation: bool,

    pub static fn default() -> CacheInitOptions {
        return CacheInitOptions{
            load_system: true,
            load_global: true,
            load_local: true,
            load_worktree: true,
            load_env: true,
            follow_includes: true,
            max_include_depth: 10,
            strict_validation: false,
        };
    }

    pub static fn isolated() -> CacheInitOptions {
        return CacheInitOptions{
            load_system: false,
            load_global: false,
            load_local: true,
            load_worktree: true,
            load_env: false,
            follow_includes: false,
            max_include_depth: 0,
            strict_validation: false,
        };
    }

    pub static fn fromPermissions(perms: RepoPermissions) -> CacheInitOptions {
        return CacheInitOptions{
            load_system: perms.config_system,
            load_global: perms.config_user,
            load_local: true,
            load_worktree: true,
            load_env: perms.config_env,
            follow_includes: perms.config_includes,
            max_include_depth: if (perms.config_includes) 10 else 0,
            strict_validation: false,
        };
    }
}

pub fn lookupLastEntry(
    entries: []const ConfigKV,
    section: []const u8,
    subsection: ([]const u8)?,
    key: []const u8,
) -> ([]const u8)? {
    let found: ([]const u8)? = null;
    let best_rank: u8 = 0;
    for (kv of entries) {
        if (!eqIgnoreAsciiCase(kv.section, section)) continue;
        if (!eqIgnoreAsciiCase(kv.key, key)) continue;
        if (want_sub := subsection) {
            const got_sub = kv.subsection orelse continue;
            if (!eqBytes(got_sub, want_sub)) continue;
        } else {
            if (kv.subsection != null) continue;
        }
        if (kv.source_rank >= best_rank) {
            best_rank = kv.source_rank;
            found = kv.value;
        }
    }
    return found;
}

pub fn lookupAllEntries(
    allocator: std.mem.Allocator,
    entries: []const ConfigKV,
    section: []const u8,
    subsection: ([]const u8)?,
    key: []const u8,
) -> GixList<[]const u8> {
    let out = GixList<[]const u8>.empty();
    for (kv of entries) {
        if (!eqIgnoreAsciiCase(kv.section, section)) continue;
        if (!eqIgnoreAsciiCase(kv.key, key)) continue;
        if (want_sub := subsection) {
            const got_sub = kv.subsection orelse continue;
            if (!eqBytes(got_sub, want_sub)) continue;
        } else {
            if (kv.subsection != null) continue;
        }
        * = out.append(allocator, kv.value);
    }
    return out;
}

pub fn appendEntry(
    allocator: std.mem.Allocator,
    entries: *GixList<ConfigKV>,
    section: []const u8,
    subsection: ([]const u8)?,
    key: []const u8,
    value: []const u8,
    source: ConfigSourceKind,
) -> GixError {
    const sec_dup = dupBytes(allocator, section) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
    let sub_dup: ([]u8)? = null;
    if (sub := subsection) {
        sub_dup = dupBytes(allocator, sub) orelse {
            allocator.free(sec_dup);
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        };
    }
    const key_dup = dupBytes(allocator, key) orelse {
        allocator.free(sec_dup);
        if (sd := sub_dup) allocator.free(sd);
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    };
    const val_dup = dupBytes(allocator, value) orelse {
        allocator.free(sec_dup);
        if (sd := sub_dup) allocator.free(sd);
        allocator.free(key_dup);
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    };
    const kv = ConfigKV{
        section: sec_dup,
        subsection: sub_dup,
        key: key_dup,
        value: val_dup,
        source_rank: source.rank(),
    };
    if (!entries.append(allocator, kv)) {
        allocator.free(sec_dup);
        if (sd := sub_dup) allocator.free(sd);
        allocator.free(key_dup);
        allocator.free(val_dup);
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    }
    return GixError.ok();
}

/// Apply CLI / API overrides (`key=value` strings) into `entries`.
pub fn applyOverrides(
    allocator: std.mem.Allocator,
    entries: *GixList<ConfigKV>,
    overrides: []const []const u8,
    source: ConfigSourceKind,
) -> GixError {
    for (raw of overrides) {
        const parsed = ConfigOverride.parse(raw) orelse {
            return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid config override syntax", raw);
        };
        const err = appendEntry(allocator, entries, parsed.section, parsed.subsection, parsed.key, parsed.value, source);
        if (err.isErr()) return err;
    }
    return GixError.ok();
}

/// Apply `GIT_CONFIG_COUNT` / `GIT_CONFIG_KEY_<i>` / `GIT_CONFIG_VALUE_<i>` environment overrides.
pub fn applyEnvConfigCount(allocator: std.mem.Allocator, entries: *GixList<ConfigKV>) -> GixError {
    const count_str = envVar("GIT_CONFIG_COUNT") orelse return GixError.ok();
    const count = parseConfigUint(count_str) orelse return GixError.ok();
    let i: u64 = 0;
    let key_name_buf: [64]u8 = undefined;
    let val_name_buf: [64]u8 = undefined;
    while (i < count) : (i += 1) {
        const kname = std.fmt.bufPrint(&key_name_buf, "GIT_CONFIG_KEY_{d}", .{i}) catch continue;
        const vname = std.fmt.bufPrint(&val_name_buf, "GIT_CONFIG_VALUE_{d}", .{i}) catch continue;
        const full_key = envVar(kname) orelse continue;
        const val = envVar(vname) orelse "";
        if (parts := splitConfigKey(full_key)) {
            const err = appendEntry(allocator, entries, parts.section, parts.subsection, parts.key, val, ConfigSourceKind.Env);
            if (err.isErr()) return err;
        }
    }
    return GixError.ok();
}

/// Load a git config file from disk if it exists, appending parsed entries.
pub fn loadConfigFileIfExists(
    allocator: std.mem.Allocator,
    path: []const u8,
    source: ConfigSourceKind,
    entries: *GixList<ConfigKV>,
) -> GixError {
    if (!fsExists(path)) return GixError.ok();
    const bytes = fsReadFileSync(allocator, path) catch {
        return GixError.withDetail(GixErrorKind.IoError, "failed to read config file", path);
    };
    defer allocator.free(bytes);
    return parseGitConfigBytes(allocator, bytes, source, entries);
}

/// Incubate / refresh `RepoConfigFlags` from the loaded `ConfigKV` entries.
pub fn incubateConfigFlags(
    allocator: std.mem.Allocator,
    entries: []const ConfigKV,
    flags: *RepoConfigFlags,
) -> GixError {
    if (v := lookupLastEntry(entries, "core", null, "bare")) {
        if (b := parseConfigBool(v)) flags.is_bare = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "fileMode")) {
        if (b := parseConfigBool(v)) flags.file_mode = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "ignoreCase")) {
        if (b := parseConfigBool(v)) flags.ignore_case = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "precomposeUnicode")) {
        if (b := parseConfigBool(v)) flags.precompose_unicode = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "symlinks")) {
        if (b := parseConfigBool(v)) flags.symlinks = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "trustctime")) {
        if (b := parseConfigBool(v)) flags.trust_stat = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "repositoryFormatVersion")) {
        if (u := parseConfigUint(v)) flags.repository_format_version = @intCast(u);
    }
    if (v := lookupLastEntry(entries, "extensions", null, "objectFormat")) {
        if (hk := parseObjectHash(v)) flags.object_hash = hk;
    }
    if (v := lookupLastEntry(entries, "core", null, "abbrev")) {
        if (ab := parseAbbrev(v, flags.object_hash)) {
            if (ab.is_auto) {
                flags.hex_len = null;
            } else if (ab.is_no) {
                flags.hex_len = if (flags.object_hash == HashKind.Sha256) 64 else 40;
            } else {
                flags.hex_len = ab.len;
            }
        }
    }
    if (v := lookupLastEntry(entries, "core", null, "logAllRefUpdates")) {
        if (m := parseLogAllRefUpdates(v)) {
            flags.log_all_ref_updates = switch (m) {
                .False => 0,
                .True => 1,
                .Always => 2,
            };
        }
    }
    if (v := lookupLastEntry(entries, "core", null, "multiPackIndex")) {
        if (b := parseConfigBool(v)) flags.multi_pack_index = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "commitGraph")) {
        if (b := parseConfigBool(v)) flags.commit_graph = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "disambiguate")) {
        if (d := parseDisambiguate(v)) {
            flags.disambiguate_kind = switch (d) {
                .None => 0,
                .Commit => 1,
                .Committish => 2,
                .Tree => 3,
                .Treeish => 4,
                .Blob => 5,
            };
        }
    }
    if (v := lookupLastEntry(entries, "core", null, "autocrlf")) {
        if (a := parseAutoCrlf(v)) {
            flags.autocrlf = switch (a) {
                .False => 0,
                .True => 1,
                .Input => 2,
            };
        }
    }
    if (v := lookupLastEntry(entries, "core", null, "eol")) {
        if (e := parseEol(v)) {
            flags.eol = switch (e) {
                .Native => 0,
                .Lf => 1,
                .CrLf => 2,
            };
        }
    }
    if (v := lookupLastEntry(entries, "core", null, "checkStat")) {
        if (cs := parseCheckStat(v)) {
            flags.check_stat = switch (cs) {
                .Default => 0,
                .Minimal => 1,
            };
        }
    }
    if (v := lookupLastEntry(entries, "core", null, "protectHFS")) {
        if (b := parseConfigBool(v)) flags.protect_hfs = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "protectNTFS")) {
        if (b := parseConfigBool(v)) flags.protect_ntfs = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "quotePath")) {
        if (b := parseConfigBool(v)) flags.quote_path = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "sparseCheckout")) {
        if (b := parseConfigBool(v)) flags.sparse_checkout = b;
    }
    if (v := lookupLastEntry(entries, "core", null, "sparseCheckoutCone")) {
        if (b := parseConfigBool(v)) flags.sparse_checkout_cone = b;
    }
    if (v := lookupLastEntry(entries, "diff", null, "algorithm")) {
        if (da := parseDiffAlgorithm(v)) {
            flags.diff_algorithm = switch (da) {
                .Myers => 0,
                .Minimal => 1,
                .Patience => 2,
                .Histogram => 3,
            };
        }
    }
    if (v := lookupLastEntry(entries, "diff", null, "renames")) {
        if (dr := parseDiffRenames(v)) {
            flags.diff_renames = switch (dr) {
                .False => 0,
                .True => 1,
                .Copies => 2,
            };
        }
    }
    if (v := lookupLastEntry(entries, "diff", null, "renameLimit")) {
        if (u := parseConfigUint(v)) flags.diff_rename_limit = @intCast(u);
    }
    if (v := lookupLastEntry(entries, "merge", null, "renormalize")) {
        if (b := parseConfigBool(v)) flags.merge_renormalize = b;
    }
    if (v := lookupLastEntry(entries, "merge", null, "conflictStyle")) {
        if (mc := parseMergeConflictStyle(v)) {
            flags.merge_conflict_style = switch (mc) {
                .Merge => 0,
                .Diff3 => 1,
                .ZDiff3 => 2,
            };
        }
    }
    if (v := lookupLastEntry(entries, "init", null, "defaultBranch")) {
        if (flags.default_branch.len > 0) allocator.free(flags.default_branch);
        flags.default_branch = dupBytes(allocator, v) orelse emptyU8Slice();
    }
    if (v := lookupLastEntry(entries, "user", null, "name")) {
        if (old := flags.user_name) freeBytes(allocator, old);
        flags.user_name = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "user", null, "email")) {
        if (old := flags.user_email) freeBytes(allocator, old);
        flags.user_email = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "core", null, "excludesFile")) {
        if (old := flags.excludes_file) freeBytes(allocator, old);
        flags.excludes_file = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "core", null, "attributesFile")) {
        if (old := flags.attributes_file) freeBytes(allocator, old);
        flags.attributes_file = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "core", null, "hooksPath")) {
        if (old := flags.hooks_path) freeBytes(allocator, old);
        flags.hooks_path = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "core", null, "worktree")) {
        if (old := flags.worktree_override) freeBytes(allocator, old);
        flags.worktree_override = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "core", null, "sshCommand")) {
        if (old := flags.ssh_command) freeBytes(allocator, old);
        flags.ssh_command = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "core", null, "fsmonitor")) {
        if (old := flags.fsmonitor) freeBytes(allocator, old);
        flags.fsmonitor = dupBytes(allocator, v);
    }
    if (v := lookupLastEntry(entries, "gitoxide", "objects", "cacheLimit")) {
        if (u := parseConfigUint(v)) flags.object_cache_size = @intCast(u);
    }
    return GixError.ok();
}

/// Check if a repository directory is explicitly trusted via `safe.directory`.
pub fn isSafeDirectory(entries: []const ConfigKV, repo_dir: []const u8) -> bool {
    let trusted = false;
    for (kv of entries) {
        if (!eqIgnoreAsciiCase(kv.section, "safe")) continue;
        if (kv.subsection != null) continue;
        if (!eqIgnoreAsciiCase(kv.key, "directory")) continue;
        const val = trimAsciiWhitespace(kv.value);
        if (val.len == 0) {
            // Empty value resets previous safe.directory entries per git-config(1)
            trusted = false;
        } else if (eqBytes(val, "*") or eqBytes(val, repo_dir)) {
            trusted = true;
        }
    }
    return trusted;
}

/// Serialize `ConfigKV` entries back into standard `.git/config` INI format.
pub fn formatConfigEntries(allocator: std.mem.Allocator, entries: []const ConfigKV) -> ([]u8)? {
    let buf = ByteBuf.empty();
    let last_sec: []const u8 = "";
    let last_sub: ([]const u8)? = null;

    for (kv of entries) {
        let same_section = eqIgnoreAsciiCase(kv.section, last_sec);
        if (same_section) {
            if (s1 := kv.subsection) {
                if (s2 := last_sub) {
                    same_section = eqBytes(s1, s2);
                } else {
                    same_section = false;
                }
            } else {
                same_section = last_sub == null;
            }
        }
        if (!same_section) {
            if (!buf.append(allocator, '[')) { buf.deinit(allocator); return null; }
            if (!buf.appendSlice(allocator, kv.section)) { buf.deinit(allocator); return null; }
            if (sub := kv.subsection) {
                if (!buf.appendSlice(allocator, " \"")) { buf.deinit(allocator); return null; }
                if (!buf.appendSlice(allocator, sub)) { buf.deinit(allocator); return null; }
                if (!buf.append(allocator, '"')) { buf.deinit(allocator); return null; }
            }
            if (!buf.appendSlice(allocator, "]\n")) { buf.deinit(allocator); return null; }
            last_sec = kv.section;
            last_sub = kv.subsection;
        }
        if (!buf.append(allocator, '\t')) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, kv.key)) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, " = ")) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, kv.value)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

/// Read high-level typed setting structs from a `ConfigKV` slice.
pub fn readUserSettings(entries: []const ConfigKV) -> UserSettings {
    let use_cfg_only = false;
    if (v := lookupLastEntry(entries, "user", null, "useConfigOnly")) {
        if (b := parseConfigBool(v)) use_cfg_only = b;
    }
    return UserSettings{
        name: lookupLastEntry(entries, "user", null, "name"),
        email: lookupLastEntry(entries, "user", null, "email"),
        signing_key: lookupLastEntry(entries, "user", null, "signingKey"),
        use_config_only: use_cfg_only,
    };
}

pub fn readDiffSettings(entries: []const ConfigKV) -> DiffSettings {
    let algo = DiffAlgorithm.Myers;
    if (v := lookupLastEntry(entries, "diff", null, "algorithm")) {
        if (a := parseDiffAlgorithm(v)) algo = a;
    }
    let renames = DiffRenames.True;
    if (v := lookupLastEntry(entries, "diff", null, "renames")) {
        if (r := parseDiffRenames(v)) renames = r;
    }
    let limit: usize = 1000;
    if (v := lookupLastEntry(entries, "diff", null, "renameLimit")) {
        if (u := parseConfigUint(v)) limit = @intCast(u);
    }
    let ctx: usize = 3;
    if (v := lookupLastEntry(entries, "diff", null, "context")) {
        if (u := parseConfigUint(v)) ctx = @intCast(u);
    }
    return DiffSettings{
        algorithm: algo,
        renames: renames,
        rename_limit: limit,
        context_lines: ctx,
        external: lookupLastEntry(entries, "diff", null, "external"),
    };
}

pub fn readMergeSettings(entries: []const ConfigKV) -> MergeSettings {
    let style = MergeConflictStyle.Merge;
    if (v := lookupLastEntry(entries, "merge", null, "conflictStyle")) {
        if (s := parseMergeConflictStyle(v)) style = s;
    }
    let renorm = false;
    if (v := lookupLastEntry(entries, "merge", null, "renormalize")) {
        if (b := parseConfigBool(v)) renorm = b;
    }
    let limit: usize? = null;
    if (v := lookupLastEntry(entries, "merge", null, "renameLimit")) {
        if (u := parseConfigUint(v)) limit = @intCast(u);
    }
    return MergeSettings{
        conflict_style: style,
        renormalize: renorm,
        rename_limit: limit,
    };
}

pub fn readFetchSettings(entries: []const ConfigKV) -> FetchSettings {
    let prune = false;
    if (v := lookupLastEntry(entries, "fetch", null, "prune")) {
        if (b := parseConfigBool(v)) prune = b;
    }
    let prune_tags = false;
    if (v := lookupLastEntry(entries, "fetch", null, "pruneTags")) {
        if (b := parseConfigBool(v)) prune_tags = b;
    }
    let parallel: usize = 1;
    if (v := lookupLastEntry(entries, "fetch", null, "parallel")) {
        if (u := parseConfigUint(v)) parallel = @intCast(u);
    }
    let wcg = false;
    if (v := lookupLastEntry(entries, "fetch", null, "writeCommitGraph")) {
        if (b := parseConfigBool(v)) wcg = b;
    }
    const neg = lookupLastEntry(entries, "fetch", null, "negotiationAlgorithm") orelse "consecutive";
    return FetchSettings{
        prune: prune,
        prune_tags: prune_tags,
        parallel: parallel,
        write_commit_graph: wcg,
        negotiation_algorithm: neg,
    };
}

pub fn readPushSettings(entries: []const ConfigKV) -> PushSettings {
    let mode = PushDefault.Simple;
    if (v := lookupLastEntry(entries, "push", null, "default")) {
        if (m := parsePushDefault(v)) mode = m;
    }
    let auto_setup = false;
    if (v := lookupLastEntry(entries, "push", null, "autoSetupRemote")) {
        if (b := parseConfigBool(v)) auto_setup = b;
    }
    let follow_tags = false;
    if (v := lookupLastEntry(entries, "push", null, "followTags")) {
        if (b := parseConfigBool(v)) follow_tags = b;
    }
    return PushSettings{
        default_mode: mode,
        auto_setup_remote: auto_setup,
        follow_tags: follow_tags,
    };
}

pub fn readHttpSettings(entries: []const ConfigKV) -> HttpSettings {
    let ssl_verify = true;
    if (v := lookupLastEntry(entries, "http", null, "sslVerify")) {
        if (b := parseConfigBool(v)) ssl_verify = b;
    }
    let low_limit: u64 = 0;
    if (v := lookupLastEntry(entries, "http", null, "lowSpeedLimit")) {
        if (u := parseConfigUint(v)) low_limit = u;
    }
    let low_time: u64 = 0;
    if (v := lookupLastEntry(entries, "http", null, "lowSpeedTime")) {
        if (u := parseConfigUint(v)) low_time = u;
    }
    let post_buf: u64 = 1048576;
    if (v := lookupLastEntry(entries, "http", null, "postBuffer")) {
        if (u := parseConfigUint(v)) post_buf = u;
    }
    const redirects = lookupLastEntry(entries, "http", null, "followRedirects") orelse "initial";
    return HttpSettings{
        proxy: lookupLastEntry(entries, "http", null, "proxy"),
        user_agent: lookupLastEntry(entries, "http", null, "userAgent"),
        ssl_verify: ssl_verify,
        ssl_ca_info: lookupLastEntry(entries, "http", null, "sslCAInfo"),
        low_speed_limit: low_limit,
        low_speed_time: low_time,
        post_buffer: post_buf,
        follow_redirects: redirects,
    };
}

pub fn readSshSettings(entries: []const ConfigKV) -> SshSettings {
    let variant = SshVariant.Auto;
    if (v := lookupLastEntry(entries, "ssh", null, "variant")) {
        if (sv := parseSshVariant(v)) variant = sv;
    }
    return SshSettings{
        command: lookupLastEntry(entries, "core", null, "sshCommand"),
        variant: variant,
    };
}

pub fn readExtensionsSettings(entries: []const ConfigKV) -> ExtensionsSettings {
    let obj_fmt = HashKind.Sha1;
    if (v := lookupLastEntry(entries, "extensions", null, "objectFormat")) {
        if (hk := parseObjectHash(v)) obj_fmt = hk;
    }
    let wt_cfg = false;
    if (v := lookupLastEntry(entries, "extensions", null, "worktreeConfig")) {
        if (b := parseConfigBool(v)) wt_cfg = b;
    }
    let rel_wt = false;
    if (v := lookupLastEntry(entries, "extensions", null, "relativeWorktrees")) {
        if (b := parseConfigBool(v)) rel_wt = b;
    }
    const ref_store = lookupLastEntry(entries, "extensions", null, "refStorage") orelse "files";
    return ExtensionsSettings{
        object_format: obj_fmt,
        worktree_config: wt_cfg,
        relative_worktrees: rel_wt,
        partial_clone: lookupLastEntry(entries, "extensions", null, "partialClone"),
        ref_storage: ref_store,
    };
}

pub fn readStatusSettings(entries: []const ConfigKV) -> StatusSettings {
    let untracked = UntrackedFilesMode.Normal;
    if (v := lookupLastEntry(entries, "status", null, "showUntrackedFiles")) {
        if (u := parseUntrackedFilesMode(v)) untracked = u;
    }
    let rel = true;
    if (v := lookupLastEntry(entries, "status", null, "relativePaths")) {
        if (b := parseConfigBool(v)) rel = b;
    }
    return StatusSettings{
        show_untracked_files: untracked,
        relative_paths: rel,
    };
}

pub fn readPackSettings(entries: []const ConfigKV) -> PackSettings {
    let idx_ver: u32 = 2;
    if (v := lookupLastEntry(entries, "pack", null, "indexVersion")) {
        if (u := parseConfigUint(v)) idx_ver = @intCast(u);
    }
    let threads: usize = 0;
    if (v := lookupLastEntry(entries, "pack", null, "threads")) {
        if (u := parseConfigUint(v)) threads = @intCast(u);
    }
    let bitmaps = true;
    if (v := lookupLastEntry(entries, "pack", null, "useBitmaps")) {
        if (b := parseConfigBool(v)) bitmaps = b;
    }
    let rev_idx = true;
    if (v := lookupLastEntry(entries, "pack", null, "writeReverseIndex")) {
        if (b := parseConfigBool(v)) rev_idx = b;
    }
    return PackSettings{
        index_version: idx_ver,
        threads: threads,
        use_bitmaps: bitmaps,
        write_reverse_index: rev_idx,
    };
}

pub fn readIndexSettings(entries: []const ConfigKV) -> IndexSettings {
    let skip_hash = false;
    if (v := lookupLastEntry(entries, "index", null, "skipHash")) {
        if (b := parseConfigBool(v)) skip_hash = b;
    }
    let many_files = false;
    if (v := lookupLastEntry(entries, "index", null, "manyFiles")) {
        if (b := parseConfigBool(v)) many_files = b;
    }
    let sparse = false;
    if (v := lookupLastEntry(entries, "index", null, "sparse")) {
        if (b := parseConfigBool(v)) sparse = b;
    }
    let version: u32? = null;
    if (v := lookupLastEntry(entries, "index", null, "version")) {
        if (u := parseConfigUint(v)) version = @intCast(u);
    }
    return IndexSettings{
        skip_hash: skip_hash,
        many_files: many_files,
        sparse: sparse,
        version: version,
    };
}

// Named result structs for optional fields
pub struct ConfigCacheSectionRes1 {
    pub section: []const u8,
    pub subsection: ([]const u8)?,
}
