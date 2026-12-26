// Origin: /data/dev/capcode/src/opencode/core/configCore.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// lib/conf/layered.cp — Generic 5-Layer Priority Configuration Merger (`cap:conf/layered`)
// Supports 5 precedence layers (Global < Project < Directory < Env < Cli), JSONC comment &
// trailing-comma stripping, `${ENV}` / `${ENV:-default}` / `{env:VAR}` & `{file:path}` expansion
// with smart JSON string escaping and cycle guards, deep object merging with per-key provenance,
// and schema version migration hooks (declarative rules + custom callback hooks).
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { stripJsonc } from "./jsonc.cp";
import { JSON, JsonValue, JsonTag } from "../json/index.cp";
import { File } from "../sys/file.cp";

pub const LAYERED_DEFAULT_MAX_EXPAND_DEPTH: usize = 8;
pub const LAYERED_DEFAULT_MAX_FILE_BYTES: usize = 1024 * 1024;

pub err LayeredConfigError {
    OutOfMemory,
    InvalidJsonc,
    InvalidRootObject,
    InvalidArgument,
    InvalidPath,
    PathTraversal,
    FileNotFound,
    FileTooLarge,
    ExpansionCycleDetected,
    MigrationFailed,
    KeyNotFound,
}

/// 5-layer configuration precedence from lowest (`Global`) to highest (`Cli`).
pub enum ConfigLayer: u8 {
    Global = 0,
    Project = 1,
    Directory = 2,
    Env = 3,
    Cli = 4,

    fn priority(): u8 {
        return @intFromEnum(_);
    }

    fn asStr(): []const u8 {
        return switch (_) {
            .Global => "global",
            .Project => "project",
            .Directory => "dir",
            .Env => "env",
            .Cli => "cli",
        };
    }

    static fn fromStr(s: []const u8): ConfigLayer? {
        if (std.mem.eql(u8, s, "global")) return ConfigLayer.Global;
        if (std.mem.eql(u8, s, "project")) return ConfigLayer.Project;
        if (std.mem.eql(u8, s, "dir") || std.mem.eql(u8, s, "directory")) return ConfigLayer.Directory;
        if (std.mem.eql(u8, s, "env")) return ConfigLayer.Env;
        if (std.mem.eql(u8, s, "cli")) return ConfigLayer.Cli;
        return null;
    }
}

/// Logical value kind stored at a resolved configuration key.
pub enum LayeredValueKind: u8 {
    Null = 0,
    Bool = 1,
    Int = 2,
    Float = 3,
    String = 4,
    Array = 5,
    Object = 6,

    fn asStr(): []const u8 {
        return switch (_) {
            .Null => "null",
            .Bool => "bool",
            .Int => "int",
            .Float => "float",
            .String => "string",
            .Array => "array",
            .Object => "object",
        };
    }
}

/// Diagnostic categories recorded during variable expansion, merging, and schema migration.
pub enum LayeredDiagnosticKind: u8 {
    Conflict = 0,
    Invalid = 1,
    MissingEnv = 2,
    MissingFile = 3,
    Migrated = 4,
    Deprecated = 5,

    fn asStr(): []const u8 {
        return switch (_) {
            .Conflict => "conflict",
            .Invalid => "invalid",
            .MissingEnv => "missing_env",
            .MissingFile => "missing_file",
            .Migrated => "migrated",
            .Deprecated => "deprecated",
        };
    }
}

/// Built-in declarative schema migration operations.
pub enum SchemaMigrationAction: u8 {
    RenameKey = 0,
    RemoveDeprecated = 1,
    SetDefault = 2,
}

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn hasTraversalSegment(path: []const u8): bool {
    if (path.len == 0) return true;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        const c = path[i];
        if (c == 0 || c == '\\' || c == '\r' || c == '\n') return true;
    }
    let seg_start: usize = 0;
    let pos: usize = 0;
    while (pos <= path.len) : (pos += 1) {
        if (pos == path.len || path[pos] == '/') {
            if (std.mem.eql(u8, path[seg_start..pos], "..")) return true;
            seg_start = pos + 1;
        }
    }
    return false;
}

/// Diagnostic emitted during layered parsing, placeholder expansion, or schema migration.
pub struct LayeredDiagnostic {
    pub kind: LayeredDiagnosticKind = LayeredDiagnosticKind.Invalid,
    pub layer: ConfigLayer = ConfigLayer.Project,
    pub path_buf: [128]u8 = [0; 128],
    pub path_len: usize = 0,
    pub msg_buf: [192]u8 = [0; 192],
    pub msg_len: usize = 0,

    pub static fn make(
        kind: LayeredDiagnosticKind,
        layer: ConfigLayer,
        path: []const u8,
        msg: []const u8,
    ): LayeredDiagnostic {
        let d = LayeredDiagnostic{
            kind: kind,
            layer: layer,
        };
        d.path_len = copyFixed(d.path_buf[0..], path);
        d.msg_len = copyFixed(d.msg_buf[0..], msg);
        return d;
    }

    pub fn pathSlice(): []const u8 {
        return _.path_buf[0.._.path_len];
    }

    pub fn messageSlice(): []const u8 {
        return _.msg_buf[0.._.msg_len];
    }
}

/// Input document representing a single configuration layer.
pub struct ConfigLayerSource {
    pub layer: ConfigLayer = ConfigLayer.Project,
    pub content: []const u8 = "",
}

/// Declarative schema migration rule applied when upgrading from `from_version` to `to_version`.
pub struct SchemaMigrationRule {
    pub from_version: u32 = 1,
    pub to_version: u32 = 2,
    pub action: SchemaMigrationAction = SchemaMigrationAction.RenameKey,
    pub source_key_buf: [128]u8 = [0; 128],
    pub source_key_len: usize = 0,
    pub target_key_buf: [128]u8 = [0; 128],
    pub target_key_len: usize = 0,
    pub default_json_buf: [256]u8 = [0; 256],
    pub default_json_len: usize = 0,

    pub static fn renameKey(from_ver: u32, to_ver: u32, old_key: []const u8, new_key: []const u8): SchemaMigrationRule {
        let r = SchemaMigrationRule{
            from_version: from_ver,
            to_version: to_ver,
            action: SchemaMigrationAction.RenameKey,
        };
        r.source_key_len = copyFixed(r.source_key_buf[0..], old_key);
        r.target_key_len = copyFixed(r.target_key_buf[0..], new_key);
        return r;
    }

    pub static fn removeDeprecated(from_ver: u32, to_ver: u32, key: []const u8): SchemaMigrationRule {
        let r = SchemaMigrationRule{
            from_version: from_ver,
            to_version: to_ver,
            action: SchemaMigrationAction.RemoveDeprecated,
        };
        r.source_key_len = copyFixed(r.source_key_buf[0..], key);
        return r;
    }

    pub static fn setDefault(from_ver: u32, to_ver: u32, key: []const u8, default_json: []const u8): SchemaMigrationRule {
        let r = SchemaMigrationRule{
            from_version: from_ver,
            to_version: to_ver,
            action: SchemaMigrationAction.SetDefault,
        };
        r.target_key_len = copyFixed(r.target_key_buf[0..], key);
        r.default_json_len = copyFixed(r.default_json_buf[0..], default_json);
        return r;
    }

    pub fn sourceKeySlice(): []const u8 {
        return _.source_key_buf[0.._.source_key_len];
    }

    pub fn targetKeySlice(): []const u8 {
        return _.target_key_buf[0.._.target_key_len];
    }

    pub fn defaultJsonSlice(): []const u8 {
        return _.default_json_buf[0.._.default_json_len];
    }
}

/// Programmatic schema migration callback hook invoked for a `(from_ver -> to_ver)` step.
pub type SchemaMigrationHookFn = *const fn (from_ver: u32, to_ver: u32, cfg: *LayeredConfig) LayeredConfigError!void;

struct SchemaMigrationHookEntry {
    from_version: u32 = 1,
    to_version: u32 = 2,
    callback: SchemaMigrationHookFn,
}

/// Options controlling placeholder expansion and filesystem access.
pub struct LayeredConfigOptions {
    pub allow_os_env: bool = false,
    pub allow_fs_files: bool = false,
    pub max_expand_depth: usize = LAYERED_DEFAULT_MAX_EXPAND_DEPTH,
    pub max_file_bytes: usize = LAYERED_DEFAULT_MAX_FILE_BYTES,
    pub target_schema_version: u32 = 0,
}

/// Internal owned leaf entry stored in `LayeredConfig`.
struct LayeredEntry {
    kind: LayeredValueKind = LayeredValueKind.Null,
    layer: ConfigLayer = ConfigLayer.Global,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,
    text_val: OwnedBytes,
    raw_json: OwnedBytes,
    active: bool = true,

    static fn init(alloc: std.mem.Allocator, kind: LayeredValueKind, layer: ConfigLayer): LayeredEntry {
        return LayeredEntry{
            kind: kind,
            layer: layer,
            text_val: OwnedBytes.init(alloc),
            raw_json: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.text_val.deinit();
            _.raw_json.deinit();
            _.active = false;
        }
    }

    fn deinit(*_) {
        _.~init();
    }
}

fn appendJsonEscaped(out: *OwnedBytes, val: []const u8): void ! LayeredConfigError {
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        switch (c) {
            '"' => out.appendSlice("\\\"") catch return LayeredConfigError.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return LayeredConfigError.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return LayeredConfigError.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return LayeredConfigError.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return LayeredConfigError.OutOfMemory,
            else => {
                if (c < 0x20) {
                    out.appendFmt("\\u{x:0>4}", .{c}) catch return LayeredConfigError.OutOfMemory;
                } else {
                    out.appendByte(c) catch return LayeredConfigError.OutOfMemory;
                }
            },
        }
    }
}

fn serializeJsonValueInto(out: *OwnedBytes, val: JsonValue): void ! LayeredConfigError {
    switch (val.tag) {
        .Null => out.appendSlice("null") catch return LayeredConfigError.OutOfMemory,
        .Bool => {
            if (val.bool_val) {
                out.appendSlice("true") catch return LayeredConfigError.OutOfMemory;
            } else {
                out.appendSlice("false") catch return LayeredConfigError.OutOfMemory;
            }
        },
        .Number => {
            const f = val.num_val;
            const trunc = @trunc(f);
            if (!std.math.isNan(f) && !std.math.isInf(f) && trunc == f && f >= -9007199254740992.0 && f <= 9007199254740992.0) {
                const iv: i64 = @intFromFloat(f);
                out.appendFmt("{d}", .{iv}) catch return LayeredConfigError.OutOfMemory;
            } else {
                out.appendFmt("{d}", .{f}) catch return LayeredConfigError.OutOfMemory;
            }
        },
        .String => {
            out.appendByte('"') catch return LayeredConfigError.OutOfMemory;
            appendJsonEscaped(out, val.str_val)?;
            out.appendByte('"') catch return LayeredConfigError.OutOfMemory;
        },
        .Array => {
            out.appendByte('[') catch return LayeredConfigError.OutOfMemory;
            let i: usize = 0;
            while (i < val.arr_val.len) : (i += 1) {
                if (i > 0) out.appendByte(',') catch return LayeredConfigError.OutOfMemory;
                serializeJsonValueInto(out, val.arr_val[i])?;
            }
            out.appendByte(']') catch return LayeredConfigError.OutOfMemory;
        },
        .Object => {
            out.appendByte('{') catch return LayeredConfigError.OutOfMemory;
            let i: usize = 0;
            while (i < val.obj_val.len) : (i += 1) {
                if (i > 0) out.appendByte(',') catch return LayeredConfigError.OutOfMemory;
                out.appendByte('"') catch return LayeredConfigError.OutOfMemory;
                appendJsonEscaped(out, val.obj_val[i].key)?;
                out.appendSlice("\":") catch return LayeredConfigError.OutOfMemory;
                serializeJsonValueInto(out, val.obj_val[i].value)?;
            }
            out.appendByte('}') catch return LayeredConfigError.OutOfMemory;
        },
    }
}

fn stripJsoncOwned(alloc: std.mem.Allocator, src: []const u8): OwnedBytes ! LayeredConfigError {
    let out = OwnedBytes.fromSlice(alloc, src) catch return LayeredConfigError.OutOfMemory;
    const stripped = stripJsonc(src, out.asMutSlice()) orelse {
        out.deinit();
        return LayeredConfigError.InvalidJsonc;
    };
    out.truncate(stripped.len);
    return out;
}

fn isValidJsoncOwned(alloc: std.mem.Allocator, src: []const u8): bool {
    let stripped = stripJsoncOwned(alloc, src) catch return false;
    defer stripped.deinit();
    return JSON.validate(stripped.asSlice());
}

fn hasAnyPlaceholder(src: []const u8): bool {
    return std.mem.indexOf(u8, src, "${") != null ||
        std.mem.indexOf(u8, src, "{env:") != null ||
        std.mem.indexOf(u8, src, "{file:") != null;
}

/// Generic 5-layer priority configuration store with placeholder expansion and schema migration hooks.
pub struct LayeredConfig {
    alloc: std.mem.Allocator,
    pub options: LayeredConfigOptions = LayeredConfigOptions{},
    pub schema_version: u32 = 1,
    base_dir: OwnedBytes,
    entries: ManagedStringMap<LayeredEntry>,
    env_vars: ManagedStringMap<OwnedBytes>,
    virtual_files: ManagedStringMap<OwnedBytes>,
    migration_rules: ManagedVec<SchemaMigrationRule>,
    migration_hooks: ManagedVec<SchemaMigrationHookEntry>,
    diagnostics: ManagedVec<LayeredDiagnostic>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LayeredConfig {
        return LayeredConfig.initWithOptions(alloc, LayeredConfigOptions{});
    }

    pub static fn initWithOptions(alloc: std.mem.Allocator, opts: LayeredConfigOptions): LayeredConfig {
        return LayeredConfig{
            alloc: alloc,
            options: opts,
            schema_version: 1,
            base_dir: OwnedBytes.init(alloc),
            entries: ManagedStringMap<LayeredEntry>.init(alloc),
            env_vars: ManagedStringMap<OwnedBytes>.init(alloc),
            virtual_files: ManagedStringMap<OwnedBytes>.init(alloc),
            migration_rules: ManagedVec<SchemaMigrationRule>.init(alloc),
            migration_hooks: ManagedVec<SchemaMigrationHookEntry>.init(alloc),
            diagnostics: ManagedVec<LayeredDiagnostic>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.entries.slotCount()) : (i += 1) {
                if (_.entries.isOccupied(i)) {
                    _.entries.valuePtrAt(i).deinit();
                }
            }
            _.entries.deinit();

            i = 0;
            while (i < _.env_vars.slotCount()) : (i += 1) {
                if (_.env_vars.isOccupied(i)) {
                    _.env_vars.valuePtrAt(i).deinit();
                }
            }
            _.env_vars.deinit();

            i = 0;
            while (i < _.virtual_files.slotCount()) : (i += 1) {
                if (_.virtual_files.isOccupied(i)) {
                    _.virtual_files.valuePtrAt(i).deinit();
                }
            }
            _.virtual_files.deinit();

            _.migration_rules.deinit();
            _.migration_hooks.deinit();
            _.diagnostics.deinit();
            _.base_dir.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Sets the base directory used to resolve relative `{file:...}` references when `allow_fs_files` is enabled.
    pub fn setBaseDir(*_, dir_path: []const u8): void ! LayeredConfigError {
        _.base_dir.clearRetainingCapacity();
        _.base_dir.appendSlice(dir_path) catch return LayeredConfigError.OutOfMemory;
    }

    /// Registers or updates an environment variable used by `${VAR}` / `${VAR:-default}` / `{env:VAR}`.
    pub fn setEnv(*_, key: []const u8, value: []const u8): void ! LayeredConfigError {
        if (key.len == 0) return LayeredConfigError.InvalidArgument;
        if (existing := _.env_vars.getPtr(key)) {
            existing.clearRetainingCapacity();
            existing.appendSlice(value) catch return LayeredConfigError.OutOfMemory;
            return;
        }
        let owned = OwnedBytes.fromSlice(_.alloc, value) catch return LayeredConfigError.OutOfMemory;
        _.env_vars.put(key, move owned) catch return LayeredConfigError.OutOfMemory;
    }

    /// Registers a virtual file in memory used to resolve `{file:<path>}` placeholders deterministically.
    pub fn setVirtualFile(*_, path: []const u8, content: []const u8): void ! LayeredConfigError {
        if (path.len == 0) return LayeredConfigError.InvalidArgument;
        if (existing := _.virtual_files.getPtr(path)) {
            existing.clearRetainingCapacity();
            existing.appendSlice(content) catch return LayeredConfigError.OutOfMemory;
            return;
        }
        let owned = OwnedBytes.fromSlice(_.alloc, content) catch return LayeredConfigError.OutOfMemory;
        _.virtual_files.put(path, move owned) catch return LayeredConfigError.OutOfMemory;
    }

    /// Adds a declarative schema migration rule (`RenameKey`, `RemoveDeprecated`, `SetDefault`).
    pub fn addMigrationRule(*_, rule: SchemaMigrationRule): void ! LayeredConfigError {
        if (rule.to_version <= rule.from_version) return LayeredConfigError.InvalidArgument;
        _.migration_rules.push(rule) catch return LayeredConfigError.OutOfMemory;
    }

    /// Registers a custom programmatic migration hook for upgrading from `from_ver` to `to_ver`.
    pub fn addMigrationHook(
        *_,
        from_ver: u32,
        to_ver: u32,
        callback: SchemaMigrationHookFn,
    ): void ! LayeredConfigError {
        if (to_ver <= from_ver) return LayeredConfigError.InvalidArgument;
        _.migration_hooks.push(SchemaMigrationHookEntry{
            from_version: from_ver,
            to_version: to_ver,
            callback: callback,
        }) catch return LayeredConfigError.OutOfMemory;
    }

    pub fn diagnosticCount(): usize {
        return _.diagnostics.length();
    }

    pub fn diagnosticsSlice(): []const LayeredDiagnostic {
        return _.diagnostics.asSlice();
    }

    pub fn entryCount(): usize {
        return _.entries.count();
    }

    pub fn schemaVersion(): u32 {
        return _.schema_version;
    }

    fn pushDiagnostic(
        *_,
        kind: LayeredDiagnosticKind,
        layer: ConfigLayer,
        path: []const u8,
        msg: []const u8,
    ): void ! LayeredConfigError {
        _.diagnostics.push(LayeredDiagnostic.make(kind, layer, path, msg)) catch return LayeredConfigError.OutOfMemory;
    }

    fn lookupEnvValue(name: []const u8): ([]const u8)? {
        if (val := _.env_vars.get(name)) {
            return val.asSlice();
        }
        if (_.options.allow_os_env && name.len > 0 && name.len < 256) {
            let zbuf: [256]u8 = [0; 256];
            @memcpy(zbuf[0..name.len], name);
            zbuf[name.len] = 0;
            const zptr: [*:0]const u8 = zbuf[0 .. name.len :0].ptr;
            if (raw := std.c.getenv(zptr)) {
                return std.mem.span(raw);
            }
        }
        return null;
    }

    fn readFileReference(*_, ref_path: []const u8, layer: ConfigLayer): OwnedBytes ! LayeredConfigError {
        if (ref_path.len == 0) return LayeredConfigError.InvalidPath;

        if (virt := _.virtual_files.get(ref_path)) {
            return OwnedBytes.fromSlice(_.alloc, virt.asSlice()) catch return LayeredConfigError.OutOfMemory;
        }

        if (!_.options.allow_fs_files) {
            _.pushDiagnostic(LayeredDiagnosticKind.MissingFile, layer, ref_path, "referenced file not found in virtual registry")?;
            return LayeredConfigError.FileNotFound;
        }

        if (hasTraversalSegment(ref_path)) {
            return LayeredConfigError.PathTraversal;
        }

        let resolved = OwnedBytes.init(_.alloc);
        defer resolved.deinit();
        if (ref_path[0] != '/' && _.base_dir.length() > 0) {
            resolved.appendSlice(_.base_dir.asSlice()) catch return LayeredConfigError.OutOfMemory;
            if (_.base_dir.asSlice()[_.base_dir.length() - 1] != '/') {
                resolved.appendByte('/') catch return LayeredConfigError.OutOfMemory;
            }
        }
        resolved.appendSlice(ref_path) catch return LayeredConfigError.OutOfMemory;

        let f = File.openReadOnly(resolved.asSlice()) catch {
            _.pushDiagnostic(LayeredDiagnosticKind.MissingFile, layer, ref_path, "unable to open referenced file")?;
            return LayeredConfigError.FileNotFound;
        };
        defer f.close();

        let content = OwnedBytes.init(_.alloc);
        let chunk: [4096]u8 = [0; 4096];
        while (true) {
            const n = f.read(chunk[0..]) catch {
                content.deinit();
                return LayeredConfigError.FileNotFound;
            };
            if (n == 0) break;
            if (content.length() + n > _.options.max_file_bytes) {
                content.deinit();
                return LayeredConfigError.FileTooLarge;
            }
            content.appendSlice(chunk[0..n]) catch {
                content.deinit();
                return LayeredConfigError.OutOfMemory;
            };
        }
        return content;
    }

    fn expandPass(
        *_,
        src: []const u8,
        layer: ConfigLayer,
        escape_json: bool,
        depth: usize,
        record_diag: bool,
    ): OwnedBytes ! LayeredConfigError {
        const max_depth = if (_.options.max_expand_depth > 0) _.options.max_expand_depth else LAYERED_DEFAULT_MAX_EXPAND_DEPTH;
        if (depth > max_depth) {
            return LayeredConfigError.ExpansionCycleDetected;
        }

        let out = OwnedBytes.init(_.alloc);
        out.reserve(src.len) catch {
            out.deinit();
            return LayeredConfigError.OutOfMemory;
        };

        let i: usize = 0;
        while (i < src.len) {
            // 1. `{file:<path>}`
            if (i + 6 < src.len && std.mem.eql(u8, src[i .. i + 6], "{file:")) {
                let close = i + 6;
                while (close < src.len && src[close] != '}' && src[close] != '\n') : (close += 1) {}
                if (close < src.len && src[close] == '}') {
                    const ref_path = std.mem.trim(u8, src[i + 6 .. close], " \t");
                    let raw_file = _.readFileReference(ref_path, layer) catch |e| {
                        out.deinit();
                        return e;
                    };
                    defer raw_file.deinit();

                    let expanded_file = if (hasAnyPlaceholder(raw_file.asSlice()))
                        (_.expandPass(raw_file.asSlice(), layer, false, depth + 1, record_diag) catch |e| {
                            out.deinit();
                            return e;
                        })
                    else
                        (OwnedBytes.fromSlice(_.alloc, raw_file.asSlice()) catch {
                            out.deinit();
                            return LayeredConfigError.OutOfMemory;
                        });
                    defer expanded_file.deinit();

                    const trimmed = std.mem.trimEnd(u8, expanded_file.asSlice(), "\r\n");
                    if (escape_json) {
                        appendJsonEscaped(&out, trimmed) catch |e| {
                            out.deinit();
                            return e;
                        };
                    } else {
                        out.appendSlice(trimmed) catch {
                            out.deinit();
                            return LayeredConfigError.OutOfMemory;
                        };
                    }
                    i = close + 1;
                    continue;
                }
            }

            // 2. `{env:VAR}`
            if (i + 5 < src.len && std.mem.eql(u8, src[i .. i + 5], "{env:")) {
                let close = i + 5;
                while (close < src.len && src[close] != '}' && src[close] != '\n') : (close += 1) {}
                if (close < src.len && src[close] == '}') {
                    const var_name = src[i + 5 .. close];
                    let val: []const u8 = "";
                    if (found := _.lookupEnvValue(var_name)) {
                        val = found;
                    } else if (record_diag) {
                        _.pushDiagnostic(LayeredDiagnosticKind.MissingEnv, layer, var_name, "environment variable not set") catch {
                            out.deinit();
                            return LayeredConfigError.OutOfMemory;
                        };
                    }
                    if (escape_json) {
                        appendJsonEscaped(&out, val) catch |e| {
                            out.deinit();
                            return e;
                        };
                    } else {
                        out.appendSlice(val) catch {
                            out.deinit();
                            return LayeredConfigError.OutOfMemory;
                        };
                    }
                    i = close + 1;
                    continue;
                }
            }

            // 3. `${VAR}` or `${VAR:-default}`
            if (i + 2 < src.len && src[i] == '$' && src[i + 1] == '{') {
                let close = i + 2;
                while (close < src.len && src[close] != '}' && src[close] != '\n') : (close += 1) {}
                if (close < src.len && src[close] == '}') {
                    const expr = src[i + 2 .. close];
                    let var_name = expr;
                    let fallback: ([]const u8)? = null;
                    if (sep := std.mem.indexOf(u8, expr, ":-")) {
                        var_name = expr[0..sep];
                        fallback = expr[sep + 2 ..];
                    }
                    let val: []const u8 = "";
                    if (found := _.lookupEnvValue(var_name)) {
                        val = found;
                    } else if (fb := fallback) {
                        val = fb;
                    } else if (record_diag) {
                        _.pushDiagnostic(LayeredDiagnosticKind.MissingEnv, layer, var_name, "environment variable not set") catch {
                            out.deinit();
                            return LayeredConfigError.OutOfMemory;
                        };
                    }
                    if (escape_json) {
                        appendJsonEscaped(&out, val) catch |e| {
                            out.deinit();
                            return e;
                        };
                    } else {
                        out.appendSlice(val) catch {
                            out.deinit();
                            return LayeredConfigError.OutOfMemory;
                        };
                    }
                    i = close + 1;
                    continue;
                }
            }

            out.appendByte(src[i]) catch {
                out.deinit();
                return LayeredConfigError.OutOfMemory;
            };
            i += 1;
        }
        return out;
    }

    /// Expands `${ENV}`, `${ENV:-default}`, `{env:VAR}`, and `{file:path}` in a JSON/JSONC source string.
    /// Substitutes raw first; if the result is not valid JSONC, retries with JSON string escaping.
    pub fn expandPlaceholders(*_, src: []const u8, layer: ConfigLayer): OwnedBytes ! LayeredConfigError {
        if (!hasAnyPlaceholder(src)) {
            return OwnedBytes.fromSlice(_.alloc, src) catch return LayeredConfigError.OutOfMemory;
        }
        let raw = _.expandPass(src, layer, false, 0, true)?;
        if (isValidJsoncOwned(_.alloc, raw.asSlice())) {
            return raw;
        }
        raw.deinit();
        return _.expandPass(src, layer, true, 0, false);
    }

    fn removeDescendantKeys(*_, prefix: []const u8): void ! LayeredConfigError {
        let to_del = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < to_del.length()) : (k += 1) {
                if (p := to_del.atMut(k)) p.deinit();
            }
            to_del.deinit();
        }

        const slots = _.entries.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.entries.isOccupied(i)) {
                const k = _.entries.keyAt(i);
                if (k.len > prefix.len && std.mem.startsWith(u8, k, prefix) && k[prefix.len] == '.') {
                    let owned_k = OwnedBytes.fromSlice(_.alloc, k) catch return LayeredConfigError.OutOfMemory;
                    to_del.push(move owned_k) catch return LayeredConfigError.OutOfMemory;
                }
            }
        }

        let r: usize = 0;
        while (r < to_del.length()) : (r += 1) {
            if (p := to_del.atMut(r)) {
                if (ent := _.entries.getPtr(p.asSlice())) {
                    ent.deinit();
                }
                * = _.entries.remove(p.asSlice());
            }
        }
    }

    fn putEntry(*_, key: []const u8, move entry: LayeredEntry): void ! LayeredConfigError {
        if (existing := _.entries.getPtr(key)) {
            existing.deinit();
            existing.* = move entry;
        } else {
            _.entries.put(key, move entry) catch return LayeredConfigError.OutOfMemory;
        }
    }

    fn mergeJsonNode(*_, prefix: []const u8, val: JsonValue, layer: ConfigLayer): void ! LayeredConfigError {
        if (val.isObject()) {
            const fields = val.asObject() orelse return;
            // If an existing leaf existed at `prefix` (e.g. null/scalar), remove it when replaced by object.
            if (prefix.len > 0) {
                if (existing := _.entries.getPtr(prefix)) {
                    existing.deinit();
                    * = _.entries.remove(prefix);
                }
            }
            if (fields.len == 0 && prefix.len > 0) {
                let ent = LayeredEntry.init(_.alloc, LayeredValueKind.Object, layer);
                ent.raw_json.appendSlice("{}") catch {
                    ent.deinit();
                    return LayeredConfigError.OutOfMemory;
                };
                _.putEntry(prefix, move ent)?;
                return;
            }
            for (f of fields) {
                let child_key = OwnedBytes.init(_.alloc);
                defer child_key.deinit();
                if (prefix.len > 0) {
                    child_key.appendSlice(prefix) catch return LayeredConfigError.OutOfMemory;
                    child_key.appendByte('.') catch return LayeredConfigError.OutOfMemory;
                }
                child_key.appendSlice(f.key) catch return LayeredConfigError.OutOfMemory;
                _.mergeJsonNode(child_key.asSlice(), f.value, layer)?;
            }
            return;
        }

        // Non-object leaf replaces any previously merged sub-object descendants under `prefix.*`.
        if (prefix.len > 0) {
            _.removeDescendantKeys(prefix)?;
        }

        let kind = LayeredValueKind.Null;
        let ent = LayeredEntry.init(_.alloc, LayeredValueKind.Null, layer);
        switch (val.tag) {
            .Null => {
                kind = LayeredValueKind.Null;
            },
            .Bool => {
                kind = LayeredValueKind.Bool;
                ent.bool_val = val.bool_val;
            },
            .Number => {
                const f = val.num_val;
                ent.float_val = f;
                const trunc = @trunc(f);
                if (!std.math.isNan(f) && !std.math.isInf(f) && trunc == f && f >= -9007199254740992.0 && f <= 9007199254740992.0) {
                    kind = LayeredValueKind.Int;
                    ent.int_val = @intFromFloat(f);
                } else {
                    kind = LayeredValueKind.Float;
                }
            },
            .String => {
                kind = LayeredValueKind.String;
                ent.text_val.appendSlice(val.str_val) catch {
                    ent.deinit();
                    return LayeredConfigError.OutOfMemory;
                };
            },
            .Array => {
                kind = LayeredValueKind.Array;
            },
            .Object => {
                kind = LayeredValueKind.Object;
            },
        }
        ent.kind = kind;
        serializeJsonValueInto(&ent.raw_json, val) catch |e| {
            ent.deinit();
            return e;
        };
        _.putEntry(prefix, move ent)?;
    }

    /// Parses and deep-merges a single JSON/JSONC configuration layer.
    pub fn applyLayerJsonc(*_, layer: ConfigLayer, jsonc_text: []const u8): void ! LayeredConfigError {
        let expanded = _.expandPlaceholders(jsonc_text, layer)?;
        defer expanded.deinit();

        let stripped = stripJsoncOwned(_.alloc, expanded.asSlice())?;
        defer stripped.deinit();

        let scratch = std.heap.ArenaAllocator.init(_.alloc);
        defer scratch.deinit();

        const root = JSON.parse(scratch.allocator(), stripped.asSlice()) catch return LayeredConfigError.InvalidJsonc;
        if (!root.isObject()) {
            _.pushDiagnostic(LayeredDiagnosticKind.Invalid, layer, "$", "configuration root must be a JSON object")?;
            return LayeredConfigError.InvalidRootObject;
        }

        // Track declared schema version if present (`$schemaVersion` or `schemaVersion`).
        if (sv := root.get("$schemaVersion") orelse root.get("schemaVersion")) {
            if (num := sv.asNumber()) {
                if (num >= 1.0 && num <= 4294967295.0) {
                    _.schema_version = @intFromFloat(num);
                }
            }
        }

        _.mergeJsonNode("", root, layer)?;
    }

    /// Deep-merges multiple configuration layer documents in strict 5-layer priority order:
    /// `Global (0) < Project (1) < Directory (2) < Env (3) < Cli (4)`.
    /// If `options.target_schema_version > schema_version`, automatically executes schema migrations.
    pub fn loadLayers(*_, docs: []const ConfigLayerSource): void ! LayeredConfigError {
        let prio: u8 = 0;
        while (prio <= 4) : (prio += 1) {
            let i: usize = 0;
            while (i < docs.len) : (i += 1) {
                if (docs[i].layer.priority() == prio) {
                    _.applyLayerJsonc(docs[i].layer, docs[i].content)?;
                }
            }
        }
        if (_.options.target_schema_version > _.schema_version) {
            * = _.migrateTo(_.options.target_schema_version)?;
        }
    }

    /// Sets a single string key directly at the given layer (useful for `Env` or `Cli` overrides).
    pub fn setString(*_, key: []const u8, value: []const u8, layer: ConfigLayer): void ! LayeredConfigError {
        if (key.len == 0) return LayeredConfigError.InvalidArgument;
        _.removeDescendantKeys(key)?;
        let ent = LayeredEntry.init(_.alloc, LayeredValueKind.String, layer);
        ent.text_val.appendSlice(value) catch {
            ent.deinit();
            return LayeredConfigError.OutOfMemory;
        };
        ent.raw_json.appendByte('"') catch {
            ent.deinit();
            return LayeredConfigError.OutOfMemory;
        };
        appendJsonEscaped(&ent.raw_json, value) catch |e| {
            ent.deinit();
            return e;
        };
        ent.raw_json.appendByte('"') catch {
            ent.deinit();
            return LayeredConfigError.OutOfMemory;
        };
        _.putEntry(key, move ent)?;
    }

    /// Sets a single integer key directly at the given layer.
    pub fn setInt(*_, key: []const u8, value: i64, layer: ConfigLayer): void ! LayeredConfigError {
        if (key.len == 0) return LayeredConfigError.InvalidArgument;
        _.removeDescendantKeys(key)?;
        let ent = LayeredEntry.init(_.alloc, LayeredValueKind.Int, layer);
        ent.int_val = value;
        ent.float_val = @floatFromInt(value);
        ent.raw_json.appendFmt("{d}", .{value}) catch {
            ent.deinit();
            return LayeredConfigError.OutOfMemory;
        };
        _.putEntry(key, move ent)?;
    }

    /// Sets a single boolean key directly at the given layer.
    pub fn setBool(*_, key: []const u8, value: bool, layer: ConfigLayer): void ! LayeredConfigError {
        if (key.len == 0) return LayeredConfigError.InvalidArgument;
        _.removeDescendantKeys(key)?;
        let ent = LayeredEntry.init(_.alloc, LayeredValueKind.Bool, layer);
        ent.bool_val = value;
        ent.raw_json.appendSlice(if (value) "true" else "false") catch {
            ent.deinit();
            return LayeredConfigError.OutOfMemory;
        };
        _.putEntry(key, move ent)?;
    }

    /// Parses a JSON value snippet and assigns it to `key` at `layer`.
    pub fn setJsonValue(*_, key: []const u8, raw_json: []const u8, layer: ConfigLayer): void ! LayeredConfigError {
        if (key.len == 0) return LayeredConfigError.InvalidArgument;
        let scratch = std.heap.ArenaAllocator.init(_.alloc);
        defer scratch.deinit();
        const parsed = JSON.parse(scratch.allocator(), raw_json) catch return LayeredConfigError.InvalidJsonc;
        _.mergeJsonNode(key, parsed, layer)?;
    }

    /// Removes a key from the configuration store.
    pub fn removeKey(*_, key: []const u8): bool {
        if (existing := _.entries.getPtr(key)) {
            existing.deinit();
        }
        return _.entries.remove(key);
    }

    /// Renames `old_key` to `new_key`, preserving its value and layer provenance.
    /// If `new_key` already exists, retains `new_key`, removes `old_key`, and records a `Conflict` diagnostic.
    pub fn renameKey(*_, old_key: []const u8, new_key: []const u8): bool ! LayeredConfigError {
        if (!_.entries.contains(old_key)) return false;
        if (std.mem.eql(u8, old_key, new_key)) return true;

        if (_.entries.contains(new_key)) {
            const old_layer = if (e := _.entries.get(old_key)) e.layer else ConfigLayer.Project;
            * = _.removeKey(old_key);
            _.pushDiagnostic(LayeredDiagnosticKind.Conflict, old_layer, new_key, "retained target key over deprecated alias")?;
            return true;
        }

        if (moved := _.entries.fetchRemove(old_key)) {
            _.putEntry(new_key, move moved)?;
            return true;
        }
        return false;
    }

    /// Executes declarative rules and custom migration hooks step-by-step until `target_version` is reached.
    /// Returns the number of migration steps applied.
    pub fn migrateTo(*_, target_version: u32): usize ! LayeredConfigError {
        if (target_version <= _.schema_version) return 0;

        let applied: usize = 0;
        let cur = _.schema_version;
        while (cur < target_version) {
            let next_ver: u32 = cur + 1;

            // 1. Apply matching declarative rules for `cur -> next_ver` (or `cur -> <= target_version`).
            const rcount = _.migration_rules.length();
            let ri: usize = 0;
            while (ri < rcount) : (ri += 1) {
                const rule = _.migration_rules.asSlice()[ri];
                if (rule.from_version != cur || rule.to_version > target_version) continue;
                if (rule.to_version > next_ver) next_ver = rule.to_version;

                switch (rule.action) {
                    .RenameKey => {
                        if (_.renameKey(rule.sourceKeySlice(), rule.targetKeySlice())?) {
                            _.pushDiagnostic(LayeredDiagnosticKind.Migrated, ConfigLayer.Project, rule.targetKeySlice(), "migrated schema key")?;
                            applied += 1;
                        }
                    },
                    .RemoveDeprecated => {
                        if (_.removeKey(rule.sourceKeySlice())) {
                            _.pushDiagnostic(LayeredDiagnosticKind.Deprecated, ConfigLayer.Project, rule.sourceKeySlice(), "removed deprecated schema key")?;
                            applied += 1;
                        }
                    },
                    .SetDefault => {
                        if (!_.hasKey(rule.targetKeySlice())) {
                            _.setJsonValue(rule.targetKeySlice(), rule.defaultJsonSlice(), ConfigLayer.Global)?;
                            _.pushDiagnostic(LayeredDiagnosticKind.Migrated, ConfigLayer.Global, rule.targetKeySlice(), "injected schema migration default")?;
                            applied += 1;
                        }
                    },
                }
            }

            // 2. Invoke matching programmatic migration hooks.
            const hcount = _.migration_hooks.length();
            let hi: usize = 0;
            while (hi < hcount) : (hi += 1) {
                const hook = _.migration_hooks.asSlice()[hi];
                if (hook.from_version != cur || hook.to_version > target_version) continue;
                if (hook.to_version > next_ver) next_ver = hook.to_version;
                hook.callback(cur, hook.to_version, _)?;
                applied += 1;
            }

            cur = next_ver;
            _.schema_version = cur;
        }
        return applied;
    }

    pub fn hasKey(key: []const u8): bool {
        return _.entries.contains(key);
    }

    pub fn getKind(key: []const u8): LayeredValueKind? {
        if (e := _.entries.get(key)) return e.kind;
        return null;
    }

    pub fn getLayer(key: []const u8): ConfigLayer? {
        if (e := _.entries.get(key)) return e.layer;
        return null;
    }

    pub fn getString(key: []const u8): ([]const u8)? {
        if (e := _.entries.get(key)) {
            if (e.kind == LayeredValueKind.String) return e.text_val.asSlice();
        }
        return null;
    }

    pub fn getInt(key: []const u8): i64? {
        if (e := _.entries.get(key)) {
            if (e.kind == LayeredValueKind.Int) return e.int_val;
        }
        return null;
    }

    pub fn getFloat(key: []const u8): f64? {
        if (e := _.entries.get(key)) {
            if (e.kind == LayeredValueKind.Int || e.kind == LayeredValueKind.Float) return e.float_val;
        }
        return null;
    }

    pub fn getBool(key: []const u8): bool? {
        if (e := _.entries.get(key)) {
            if (e.kind == LayeredValueKind.Bool) return e.bool_val;
        }
        return null;
    }

    pub fn getRawJson(key: []const u8): ([]const u8)? {
        if (e := _.entries.get(key)) {
            return e.raw_json.asSlice();
        }
        return null;
    }

    /// Exports all merged dotted keys into a deterministic flat JSON object string.
    pub fn toFlatJson(alloc: std.mem.Allocator): OwnedBytes ! LayeredConfigError {
        let out = OwnedBytes.init(alloc);
        out.appendByte('{') catch {
            out.deinit();
            return LayeredConfigError.OutOfMemory;
        };

        let first = true;
        const slots = _.entries.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.entries.isOccupied(i)) {
                if (!first) {
                    out.appendByte(',') catch {
                        out.deinit();
                        return LayeredConfigError.OutOfMemory;
                    };
                }
                first = false;
                out.appendByte('"') catch {
                    out.deinit();
                    return LayeredConfigError.OutOfMemory;
                };
                appendJsonEscaped(&out, _.entries.keyAt(i)) catch |e| {
                    out.deinit();
                    return e;
                };
                out.appendSlice("\":") catch {
                    out.deinit();
                    return LayeredConfigError.OutOfMemory;
                };
                out.appendSlice(_.entries.valueAt(i).raw_json.asSlice()) catch {
                    out.deinit();
                    return LayeredConfigError.OutOfMemory;
                };
            }
        }
        out.appendByte('}') catch {
            out.deinit();
            return LayeredConfigError.OutOfMemory;
        };
        return out;
    }
}
