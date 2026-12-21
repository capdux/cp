// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Configuration Snapshot, SnapshotMut, CommitRollback, and Credential Helper resolution.
// Ported from `src/config/snapshot/{mod,access,credential_helpers,_impls}.rs` and `src/config/file_mut.rs`.

const std = @import("std");
import { fsWriteFileSync } from "./types.cp";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ConfigKV,
    Repository,
    dupBytes,
    freeBytes,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    KeySpec,
    parseConfigBool,
    parseConfigInt,
    parseConfigUint,
} from "./config_tree.cp";
import {
    ConfigSourceKind,
    UserSettings,
    DiffSettings,
    MergeSettings,
    FetchSettings,
    PushSettings,
    HttpSettings,
    SshSettings,
    ExtensionsSettings,
    StatusSettings,
    PackSettings,
    IndexSettings,
    splitConfigKey,
    lookupLastEntry,
    lookupAllEntries,
    appendEntry,
    incubateConfigFlags,
    formatConfigEntries,
    isSafeDirectory as checkSafeDirectory,
    readUserSettings,
    readDiffSettings,
    readMergeSettings,
    readFetchSettings,
    readPushSettings,
    readHttpSettings,
    readSshSettings,
    readExtensionsSettings,
    readStatusSettings,
    readPackSettings,
    readIndexSettings,
} from "./config_cache.cp";

// ---------------------------------------------------------------------------
// Credential Helpers (mirroring src/config/snapshot/credential_helpers.rs)
// ---------------------------------------------------------------------------

pub enum CredentialHelperKind {
    /// Short name such as `cache` or `store` -> invoked as `git credential-<name>`.
    BuiltinOrShortName,
    /// Full shell command prefixed with `!`, e.g. `!f() { ... }; f`.
    ShellCommand,
    /// Absolute or relative path to an executable.
    ExecutablePath,
}

pub struct CredentialHelper {
    pub kind: CredentialHelperKind,
    pub spec: []const u8,
    pub use_http_path: bool,
    pub username: ([]const u8)?,

    pub static fn parse(raw: []const u8, use_http_path: bool, username: ([]const u8)?) -> CredentialHelper {
        const trimmed = trimAsciiWhitespace(raw);
        let kind = CredentialHelperKind.BuiltinOrShortName;
        let spec = trimmed;
        if (trimmed.len > 0 and trimmed[0] == '!') {
            kind = CredentialHelperKind.ShellCommand;
            spec = trimmed[1..];
        } else if (std.mem.indexOfScalar(u8, trimmed, '/') != null or std.mem.indexOfScalar(u8, trimmed, '\\') != null) {
            kind = CredentialHelperKind.ExecutablePath;
        }
        return CredentialHelper{
            kind: kind,
            spec: spec,
            use_http_path: use_http_path,
            username: username,
        };
    }
}

pub struct CredentialHelperCascade {
    pub helpers: GixList<CredentialHelper>,
    pub use_http_path: bool,
    pub username: ([]const u8)?,
    pub terminal_prompt: bool,

    pub static fn empty() -> CredentialHelperCascade {
        return CredentialHelperCascade{
            helpers: GixList<CredentialHelper>.empty(),
            use_http_path: false,
            username: null,
            terminal_prompt: true,
        };
    }

    pub fn len() -> usize {
        return _.helpers.len();
    }

    pub fn isEmpty() -> bool {
        return _.helpers.isEmpty();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.helpers.deinit(allocator);
    }
}

/// Match whether a `credential.<url>.*` subsection matches the target URL.
pub fn credentialUrlMatches(pattern: []const u8, target_url: []const u8) -> bool {
    if (pattern.len == 0) return false;
    if (eqBytes(pattern, target_url)) return true;
    if (startsWith(target_url, pattern)) {
        if (target_url.len == pattern.len) return true;
        const next = target_url[pattern.len];
        if (next == '/' or next == ':' or next == '?' or next == '#') return true;
    }
    return false;
}

/// Resolve credential helper cascade for a target URL, honoring empty-value resets.
pub fn resolveCredentialHelpers(
    allocator: std.mem.Allocator,
    entries: []const ConfigKV,
    target_url: ([]const u8)?,
) -> CredentialHelperCascade {
    let cascade = CredentialHelperCascade.empty();

    if (v := lookupLastEntry(entries, "gitoxide", "credentials", "terminalPrompt")) {
        if (b := parseConfigBool(v)) cascade.terminal_prompt = b;
    }

    // First collect global `[credential]` settings, then URL-specific `[credential "<url>"]`
    for (kv of entries) {
        if (!eqIgnoreAsciiCase(kv.section, "credential")) continue;
        let matches = false;
        if (sub := kv.subsection) {
            if (url := target_url) {
                matches = credentialUrlMatches(sub, url);
            }
        } else {
            matches = true;
        }
        if (!matches) continue;

        if (eqIgnoreAsciiCase(kv.key, "useHttpPath")) {
            if (b := parseConfigBool(kv.value)) cascade.use_http_path = b;
        } else if (eqIgnoreAsciiCase(kv.key, "username")) {
            cascade.username = kv.value;
        } else if (eqIgnoreAsciiCase(kv.key, "helper")) {
            const trimmed = trimAsciiWhitespace(kv.value);
            if (trimmed.len == 0) {
                // Empty credential.helper resets all prior helpers per gitcredentials(7)
                cascade.helpers.clear();
            } else {
                const helper = CredentialHelper.parse(trimmed, cascade.use_http_path, cascade.username);
                * = cascade.helpers.append(allocator, helper);
            }
        }
    }
    return cascade;
}

// ---------------------------------------------------------------------------
// Read-Only Config Snapshot (mirroring `gix::config::Snapshot`)
// ---------------------------------------------------------------------------

pub struct Snapshot {
    pub repo: *const Repository,

    pub static fn fromRepo(repo: *const Repository) -> Snapshot {
        return Snapshot{ repo: repo };
    }

    pub fn entries() -> []const ConfigKV {
        return _.repo.config_entries.slice();
    }

    pub fn entryCount() -> usize {
        return _.repo.config_entries.len();
    }

    pub fn rawValue(section: []const u8, subsection: ([]const u8)?, key: []const u8) -> ([]const u8)? {
        return lookupLastEntry(_.entries(), section, subsection, key);
    }

    pub fn rawValueByKey(full_key: []const u8) -> ([]const u8)? {
        const parts = splitConfigKey(full_key) orelse return null;
        return _.rawValue(parts.section, parts.subsection, parts.key);
    }

    pub fn rawValueBySpec(spec: KeySpec, subsection: ([]const u8)?) -> ([]const u8)? {
        if (parent := spec.parent_section) {
            return _.rawValue(parent, spec.section_name, spec.name);
        }
        return _.rawValue(spec.section_name, subsection, spec.name);
    }

    pub fn boolean(full_key: []const u8) -> bool? {
        const raw = _.rawValueByKey(full_key) orelse return null;
        return parseConfigBool(raw);
    }

    pub fn booleanBy(section: []const u8, subsection: ([]const u8)?, key: []const u8) -> bool? {
        const raw = _.rawValue(section, subsection, key) orelse return null;
        return parseConfigBool(raw);
    }

    pub fn booleanBySpec(spec: KeySpec, subsection: ([]const u8)?) -> bool? {
        const raw = _.rawValueBySpec(spec, subsection) orelse return null;
        return parseConfigBool(raw);
    }

    pub fn booleanOr(full_key: []const u8, default_val: bool) -> bool {
        return _.boolean(full_key) orelse default_val;
    }

    pub fn integer(full_key: []const u8) -> i64? {
        const raw = _.rawValueByKey(full_key) orelse return null;
        return parseConfigInt(raw);
    }

    pub fn integerBy(section: []const u8, subsection: ([]const u8)?, key: []const u8) -> i64? {
        const raw = _.rawValue(section, subsection, key) orelse return null;
        return parseConfigInt(raw);
    }

    pub fn integerBySpec(spec: KeySpec, subsection: ([]const u8)?) -> i64? {
        const raw = _.rawValueBySpec(spec, subsection) orelse return null;
        return parseConfigInt(raw);
    }

    pub fn integerOr(full_key: []const u8, default_val: i64) -> i64 {
        return _.integer(full_key) orelse default_val;
    }

    pub fn uinteger(full_key: []const u8) -> u64? {
        const raw = _.rawValueByKey(full_key) orelse return null;
        return parseConfigUint(raw);
    }

    pub fn string(full_key: []const u8) -> ([]const u8)? {
        return _.rawValueByKey(full_key);
    }

    pub fn stringBy(section: []const u8, subsection: ([]const u8)?, key: []const u8) -> ([]const u8)? {
        return _.rawValue(section, subsection, key);
    }

    pub fn stringBySpec(spec: KeySpec, subsection: ([]const u8)?) -> ([]const u8)? {
        return _.rawValueBySpec(spec, subsection);
    }

    pub fn stringOr(full_key: []const u8, default_val: []const u8) -> []const u8 {
        return _.string(full_key) orelse default_val;
    }

    pub fn strings(allocator: std.mem.Allocator, full_key: []const u8) -> GixList<[]const u8> {
        const parts = splitConfigKey(full_key) orelse return GixList<[]const u8>.empty();
        return lookupAllEntries(allocator, _.entries(), parts.section, parts.subsection, parts.key);
    }

    pub fn stringsBy(
        allocator: std.mem.Allocator,
        section: []const u8,
        subsection: ([]const u8)?,
        key: []const u8,
    ) -> GixList<[]const u8> {
        return lookupAllEntries(allocator, _.entries(), section, subsection, key);
    }

    pub fn path(full_key: []const u8) -> ([]const u8)? {
        return _.rawValueByKey(full_key);
    }

    pub fn trustedPath(full_key: []const u8) -> ([]const u8)? {
        return _.rawValueByKey(full_key);
    }

    pub fn hasSection(section: []const u8, subsection: ([]const u8)?) -> bool {
        for (kv of _.entries()) {
            if (!eqIgnoreAsciiCase(kv.section, section)) continue;
            if (want := subsection) {
                const got = kv.subsection orelse continue;
                if (eqBytes(got, want)) return true;
            } else {
                if (kv.subsection == null) return true;
            }
        }
        return false;
    }

    pub fn subsectionNames(allocator: std.mem.Allocator, section: []const u8) -> GixList<[]const u8> {
        let out = GixList<[]const u8>.empty();
        for (kv of _.entries()) {
            if (!eqIgnoreAsciiCase(kv.section, section)) continue;
            const sub = kv.subsection orelse continue;
            let seen = false;
            for (existing of out.slice()) {
                if (eqBytes(existing, sub)) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                * = out.append(allocator, sub);
            }
        }
        return out;
    }

    pub fn credentialHelpers(allocator: std.mem.Allocator, target_url: ([]const u8)?) -> CredentialHelperCascade {
        return resolveCredentialHelpers(allocator, _.entries(), target_url);
    }

    pub fn isSafeDirectory(repo_dir: []const u8) -> bool {
        return checkSafeDirectory(_.entries(), repo_dir);
    }

    pub fn userSettings() -> UserSettings {
        return readUserSettings(_.entries());
    }

    pub fn diffSettings() -> DiffSettings {
        return readDiffSettings(_.entries());
    }

    pub fn mergeSettings() -> MergeSettings {
        return readMergeSettings(_.entries());
    }

    pub fn fetchSettings() -> FetchSettings {
        return readFetchSettings(_.entries());
    }

    pub fn pushSettings() -> PushSettings {
        return readPushSettings(_.entries());
    }

    pub fn httpSettings() -> HttpSettings {
        return readHttpSettings(_.entries());
    }

    pub fn sshSettings() -> SshSettings {
        return readSshSettings(_.entries());
    }

    pub fn extensionsSettings() -> ExtensionsSettings {
        return readExtensionsSettings(_.entries());
    }

    pub fn statusSettings() -> StatusSettings {
        return readStatusSettings(_.entries());
    }

    pub fn packSettings() -> PackSettings {
        return readPackSettings(_.entries());
    }

    pub fn indexSettings() -> IndexSettings {
        return readIndexSettings(_.entries());
    }

    pub fn format(allocator: std.mem.Allocator) -> ([]u8)? {
        return formatConfigEntries(allocator, _.entries());
    }
}

// ---------------------------------------------------------------------------
// Mutable Config Snapshot & Rollback (mirroring `SnapshotMut` & `CommitRollback`)
// ---------------------------------------------------------------------------

pub struct CommitRollback {
    pub repo: *Repository,
    pub saved_entries: GixList<ConfigKV>,
    pub active: bool,

    pub fn rollback(*_) -> GixError {
        if (!_.active) return GixError.ok();
        _.active = false;
        const alloc = _.repo.allocator;
        for (kv of _.repo.config_entries.slice()) {
            freeBytes(alloc, kv.section);
            if (sub := kv.subsection) freeBytes(alloc, sub);
            freeBytes(alloc, kv.key);
            freeBytes(alloc, kv.value);
        }
        _.repo.config_entries.deinit(alloc);
        _.repo.config_entries = _.saved_entries;
        _.saved_entries = GixList<ConfigKV>.empty();
        return incubateConfigFlags(alloc, _.repo.config_entries.slice(), &_.repo.config);
    }

    pub fn forget(*_) {
        if (!_.active) return;
        _.active = false;
        const alloc = _.repo.allocator;
        for (kv of _.saved_entries.slice()) {
            freeBytes(alloc, kv.section);
            if (sub := kv.subsection) freeBytes(alloc, sub);
            freeBytes(alloc, kv.key);
            freeBytes(alloc, kv.value);
        }
        _.saved_entries.deinit(alloc);
    }
}

pub fn cloneConfigEntries(allocator: std.mem.Allocator, src: []const ConfigKV) -> GixList<ConfigKV>? {
    let out = GixList<ConfigKV>.empty();
    for (kv of src) {
        const sec = dupBytes(allocator, kv.section) orelse {
            freeConfigList(allocator, &out);
            return null;
        };
        let sub: ([]u8)? = null;
        if (s := kv.subsection) {
            sub = dupBytes(allocator, s) orelse {
                unsafe { allocator.free(sec); }
                freeConfigList(allocator, &out);
                return null;
            };
        }
        const key = dupBytes(allocator, kv.key) orelse {
            unsafe { allocator.free(sec); }
            if (sb := sub) unsafe { allocator.free(sb); }
            freeConfigList(allocator, &out);
            return null;
        };
        const val = dupBytes(allocator, kv.value) orelse {
            unsafe { allocator.free(sec); }
            if (sb := sub) unsafe { allocator.free(sb); }
            unsafe { allocator.free(key); }
            freeConfigList(allocator, &out);
            return null;
        };
        if (!out.append(allocator, ConfigKV{
            section: sec,
            subsection: sub,
            key: key,
            value: val,
            source_rank: kv.source_rank,
        })) {
            unsafe { allocator.free(sec); }
            if (sb := sub) unsafe { allocator.free(sb); }
            unsafe { allocator.free(key); }
            unsafe { allocator.free(val); }
            freeConfigList(allocator, &out);
            return null;
        }
    }
    return out;
}

pub fn freeConfigList(allocator: std.mem.Allocator, list: *GixList<ConfigKV>) {
    for (kv of list.slice()) {
        freeBytes(allocator, kv.section);
        if (sub := kv.subsection) freeBytes(allocator, sub);
        freeBytes(allocator, kv.key);
        freeBytes(allocator, kv.value);
    }
    list.deinit(allocator);
}

pub struct SnapshotMut {
    pub repo: *Repository,
    pub staged: GixList<ConfigKV>,
    pub dirty: bool,

    pub static fn fromRepo(repo: *Repository) -> SnapshotMut? {
        const cloned = cloneConfigEntries(repo.allocator, repo.config_entries.slice()) orelse return null;
        return SnapshotMut{
            repo: repo,
            staged: cloned,
            dirty: false,
        };
    }

    pub fn setRawValue(*_, full_key: []const u8, value: []const u8) -> GixError {
        const parts = splitConfigKey(full_key) orelse {
            return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid config key", full_key);
        };
        return _.setRawValueBy(parts.section, parts.subsection, parts.key, value);
    }

    pub fn setRawValueBy(
        *_,
        section: []const u8,
        subsection: ([]const u8)?,
        key: []const u8,
        value: []const u8,
    ) -> GixError {
        const alloc = _.repo.allocator;
        // Replace existing matching entry in-place if found, otherwise append
        let i: usize = _.staged.len_val;
        while (i > 0) {
            i -= 1;
            const kv = _.staged.ptr[i];
            if (!eqIgnoreAsciiCase(kv.section, section)) continue;
            if (!eqIgnoreAsciiCase(kv.key, key)) continue;
            let sub_eq = false;
            if (want := subsection) {
                if (got := kv.subsection) sub_eq = eqBytes(got, want);
            } else {
                sub_eq = kv.subsection == null;
            }
            if (sub_eq) {
                const new_val = dupBytes(alloc, value) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
                freeBytes(alloc, kv.value);
                _.staged.ptr[i].value = new_val;
                _.staged.ptr[i].source_rank = ConfigSourceKind.Api.rank();
                _.dirty = true;
                return GixError.ok();
            }
        }
        const err = appendEntry(alloc, &_.staged, section, subsection, key, value, ConfigSourceKind.Api);
        if (err.isOk()) _.dirty = true;
        return err;
    }

    pub fn setBoolean(*_, full_key: []const u8, value: bool) -> GixError {
        return _.setRawValue(full_key, if (value) "true" else "false");
    }

    pub fn setInteger(*_, full_key: []const u8, value: i64) -> GixError {
        let buf: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(&buf, "{d}", .{value}) catch {
            return GixError.make(GixErrorKind.InternalError, "integer format error");
        };
        return _.setRawValue(full_key, formatted);
    }

    pub fn removeValue(*_, full_key: []const u8) -> bool {
        const parts = splitConfigKey(full_key) orelse return false;
        const alloc = _.repo.allocator;
        let removed = false;
        let i: usize = 0;
        while (i < _.staged.len_val) {
            const kv = _.staged.ptr[i];
            let is_match = eqIgnoreAsciiCase(kv.section, parts.section) and eqIgnoreAsciiCase(kv.key, parts.key);
            if (is_match) {
                if (want := parts.subsection) {
                    if (got := kv.subsection) {
                        is_match = eqBytes(got, want);
                    } else {
                        is_match = false;
                    }
                } else {
                    is_match = kv.subsection == null;
                }
            }
            if (is_match) {
                freeBytes(alloc, kv.section);
                if (sub := kv.subsection) freeBytes(alloc, sub);
                freeBytes(alloc, kv.key);
                freeBytes(alloc, kv.value);
                let j = i;
                while (j + 1 < _.staged.len_val) : (j += 1) {
                    _.staged.ptr[j] = _.staged.ptr[j + 1];
                }
                _.staged.len_val -= 1;
                removed = true;
                _.dirty = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn removeSection(*_, section: []const u8, subsection: ([]const u8)?) -> bool {
        const alloc = _.repo.allocator;
        let removed = false;
        let i: usize = 0;
        while (i < _.staged.len_val) {
            const kv = _.staged.ptr[i];
            let is_match = eqIgnoreAsciiCase(kv.section, section);
            if (is_match) {
                if (want := subsection) {
                    if (got := kv.subsection) {
                        is_match = eqBytes(got, want);
                    } else {
                        is_match = false;
                    }
                } else {
                    is_match = kv.subsection == null;
                }
            }
            if (is_match) {
                freeBytes(alloc, kv.section);
                if (sub := kv.subsection) freeBytes(alloc, sub);
                freeBytes(alloc, kv.key);
                freeBytes(alloc, kv.value);
                let j = i;
                while (j + 1 < _.staged.len_val) : (j += 1) {
                    _.staged.ptr[j] = _.staged.ptr[j + 1];
                }
                _.staged.len_val -= 1;
                removed = true;
                _.dirty = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    /// Commit staged changes back to the repository in-memory config & re-incubate cached flags.
    pub fn commit(*_) -> GixError {
        const alloc = _.repo.allocator;
        freeConfigList(alloc, &_.repo.config_entries);
        _.repo.config_entries = _.staged;
        _.staged = GixList<ConfigKV>.empty();
        _.dirty = false;
        return incubateConfigFlags(alloc, _.repo.config_entries.slice(), &_.repo.config);
    }

    /// Commit staged changes and return a `CommitRollback` handle that can undo them.
    pub fn commitAutoRollback(*_) -> ConfigSnapshotRollbackRes1 {
        const alloc = _.repo.allocator;
        const saved = _.repo.config_entries;
        _.repo.config_entries = _.staged;
        _.staged = GixList<ConfigKV>.empty();
        _.dirty = false;
        const err = incubateConfigFlags(alloc, _.repo.config_entries.slice(), &_.repo.config);
        if (err.isErr()) {
            // Restore immediately on error
            freeConfigList(alloc, &_.repo.config_entries);
            _.repo.config_entries = saved;
            return .{ rollback: null, err: err };
        }
        return .{
            rollback: CommitRollback{
                repo: _.repo,
                saved_entries: saved,
                active: true,
            },
            err: GixError.ok(),
        };
    }

    /// Persist staged config entries to `<git_dir>/config`.
    pub fn writeToDisk(*_) -> GixError {
        const alloc = _.repo.allocator;
        const cfg_path = gixJoinPath(alloc, _.repo.git_dir, "config") orelse {
            return GixError.make(GixErrorKind.OutOfMemory, "oom joining config path");
        };
        defer { unsafe { alloc.free(cfg_path); } }
        const bytes = formatConfigEntries(alloc, _.staged.slice()) orelse {
            return GixError.make(GixErrorKind.OutOfMemory, "oom formatting config");
        };
        defer { unsafe { alloc.free(bytes); } }
        fsWriteFileSync(cfg_path, bytes) catch {
            return GixError.withDetail(GixErrorKind.IoError, "failed writing config file", cfg_path);
        };
        return GixError.ok();
    }

    /// Discard staged changes without modifying the repository.
    pub fn forget(*_) {
        freeConfigList(_.repo.allocator, &_.staged);
        _.dirty = false;
    }
}

// Named result structs for optional fields
pub struct ConfigSnapshotRollbackRes1 {
    pub rollback: CommitRollback?,
    pub err: GixError,
}
