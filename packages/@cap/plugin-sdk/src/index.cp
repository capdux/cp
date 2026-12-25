// Source: Absorbed from _ref/opencode/packages/plugin/src/** @ f31f18c8 | Synced: 2026-12-26
// CP-Adaptation: Reuses cap:col (OwnedBytes, ManagedVec) & @agent/skillSandbox replacing TS Effect plugin SDK
// Upstream-Candidate: yes -> @cap/opencode-plugin-sdk
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).
// Provides Capdux Container / Dux plugin SDK contracts, descriptors, schema validator & manifest serializer.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    SkillSandbox,
    SkillManifestSpec,
    computePayloadSha256Hex,
} from "@agent/skillSandbox";

// ============================================================================
// 1. Errors & Capability Bitmasks
// ============================================================================

pub err PluginSdkError {
    OutOfMemory,
    InvalidArgument,
    DuplicateId,
    NotFound,
    SchemaValidationFailed,
    ForeignModuleBlocked,
    SandboxViolation,
    UnsupportedGuiFormat,
    InvalidSourcePath,
}

pub const CAP_TOOL: u32 = 1 << 0;
pub const CAP_HOOK: u32 = 1 << 1;
pub const CAP_AUTH: u32 = 1 << 2;
pub const CAP_INTEGRATION: u32 = 1 << 3;
pub const CAP_PROVIDER: u32 = 1 << 4;
pub const CAP_MODEL: u32 = 1 << 5;
pub const CAP_VCS: u32 = 1 << 6;
pub const CAP_ARTIFACT: u32 = 1 << 7;
pub const CAP_WEBSEARCH: u32 = 1 << 8;
pub const CAP_WORKTREE: u32 = 1 << 9;
pub const CAP_COMMAND: u32 = 1 << 10;
pub const CAP_MCP: u32 = 1 << 11;
pub const CAP_SKILL: u32 = 1 << 12;
pub const CAP_REFERENCE: u32 = 1 << 13;
pub const CAP_RPC: u32 = 1 << 14;
pub const CAP_STORAGE: u32 = 1 << 15;
pub const CAP_PUSH: u32 = 1 << 16;
pub const CAP_PERMISSION: u32 = 1 << 17;
pub const CAP_SHELL: u32 = 1 << 18;
pub const CAP_AISDK: u32 = 1 << 19;
pub const CAP_TUI: u32 = 1 << 20;
pub const CAP_GUI: u32 = 1 << 21;

pub const ARTIFACT_CAP_STATIC: u32 = 1 << 0;
pub const ARTIFACT_CAP_SERVER: u32 = 1 << 1;
pub const ARTIFACT_CAP_MIGRATIONS: u32 = 1 << 2;
pub const ARTIFACT_CAP_LIVE_READ: u32 = 1 << 3;

// ============================================================================
// 2. Internal ASCII, Path & JSON Escaping Helpers
// ============================================================================

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn endsWith(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return std.mem.eql(u8, haystack[haystack.len - suffix.len..], suffix);
}

fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return std.mem.eql(u8, haystack[0..prefix.len], prefix);
}

fn containsSlice(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return true;
    }
    return false;
}

fn pathBasename(p: []const u8): []const u8 {
    let end: usize = p.len;
    while (end > 0 && (p[end - 1] == '/' || p[end - 1] == '\\')) : (end -= 1) {}
    let i: usize = end;
    while (i > 0) : (i -= 1) {
        if (p[i - 1] == '/' || p[i - 1] == '\\') return p[i..end];
    }
    return p[0..end];
}

fn csvContainsExact(csv: []const u8, needle: []const u8): bool {
    const target = trimAscii(needle);
    if (csv.len == 0 || target.len == 0) return false;
    let i: usize = 0;
    while (i < csv.len) {
        let j = i;
        while (j < csv.len && csv[j] != ',') : (j += 1) {}
        const token = trimAscii(csv[i..j]);
        if (std.mem.eql(u8, token, target)) return true;
        i = if (j < csv.len) j + 1 else csv.len;
    }
    return false;
}

fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): void ! PluginSdkError {
    out.appendSlice("\"") catch return PluginSdkError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') { out.appendSlice("\\\"") catch return PluginSdkError.OutOfMemory; }
        else if (c == '\\') { out.appendSlice("\\\\") catch return PluginSdkError.OutOfMemory; }
        else if (c == '\n') { out.appendSlice("\\n") catch return PluginSdkError.OutOfMemory; }
        else if (c == '\r') { out.appendSlice("\\r") catch return PluginSdkError.OutOfMemory; }
        else if (c == '\t') { out.appendSlice("\\t") catch return PluginSdkError.OutOfMemory; }
        else if (c >= 0x20) {
            const b: [1]u8 = [c];
            out.appendSlice(b[0..]) catch return PluginSdkError.OutOfMemory;
        }
    }
    out.appendSlice("\"") catch return PluginSdkError.OutOfMemory;
}

fn appendInt(out: *OwnedBytes, v: i64): void ! PluginSdkError {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return PluginSdkError.OutOfMemory;
    out.appendSlice(s) catch return PluginSdkError.OutOfMemory;
}

fn appendU32(out: *OwnedBytes, v: u32): void ! PluginSdkError {
    let buf: [16]u8 = undefined;
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return PluginSdkError.OutOfMemory;
    out.appendSlice(s) catch return PluginSdkError.OutOfMemory;
}

fn appendBool(out: *OwnedBytes, v: bool): void ! PluginSdkError {
    out.appendSlice(if (v) "true" else "false") catch return PluginSdkError.OutOfMemory;
}

fn appendKvStr(out: *OwnedBytes, prefix: []const u8, val: []const u8): void ! PluginSdkError {
    out.appendSlice(prefix) catch return PluginSdkError.OutOfMemory;
    try appendJsonEscaped(out, val);
}

fn appendKvU32(out: *OwnedBytes, prefix: []const u8, val: u32): void ! PluginSdkError {
    out.appendSlice(prefix) catch return PluginSdkError.OutOfMemory;
    try appendU32(out, val);
}

fn appendKvInt(out: *OwnedBytes, prefix: []const u8, val: i64): void ! PluginSdkError {
    out.appendSlice(prefix) catch return PluginSdkError.OutOfMemory;
    try appendInt(out, val);
}

fn appendKvBool(out: *OwnedBytes, prefix: []const u8, val: bool): void ! PluginSdkError {
    out.appendSlice(prefix) catch return PluginSdkError.OutOfMemory;
    try appendBool(out, val);
}

// ============================================================================
// 3. App, Host Resolution, Runtime Guard & Source Contracts
//    (app.ts, host.ts, runtime.ts, source.ts, options.ts)
// ============================================================================

pub struct AppInfo {
    pub name: []const u8 = "capcode",
    pub version: []const u8 = "0.1.0",
    pub channel: []const u8 = "stable",
}

pub enum PluginRuntimeMode: u8 {
    Effect = 0, Promise = 1, Tui = 2, Gui = 3,
    pub fn asStr(): []const u8 {
        return switch (_) { PluginRuntimeMode.Effect => "effect", PluginRuntimeMode.Promise => "promise", PluginRuntimeMode.Tui => "tui", PluginRuntimeMode.Gui => "gui" };
    }
}

pub enum GuiEntrypointFormat: u8 {
    None = 0, Psychoscript = 1, LegacyCjs = 2,
    pub fn asStr(): []const u8 {
        return switch (_) { GuiEntrypointFormat.None => "none", GuiEntrypointFormat.Psychoscript => "psychoscript", GuiEntrypointFormat.LegacyCjs => "legacy-cjs" };
    }
}

pub struct PluginEntrypoints {
    pub server_buf: [160]u8 = [0; 160], pub server_len: usize = 0,
    pub tui_buf: [160]u8 = [0; 160], pub tui_len: usize = 0,
    pub rpc_buf: [160]u8 = [0; 160], pub rpc_len: usize = 0,
    pub gui_format: GuiEntrypointFormat = GuiEntrypointFormat.None,
    pub gui_path_buf: [160]u8 = [0; 160], pub gui_path_len: usize = 0,

    pub static fn init(server: []const u8, tui: []const u8, rpc: []const u8, gui_path: []const u8): PluginEntrypoints {
        let ep = PluginEntrypoints {};
        ep.server_len = copyFixed(ep.server_buf[0..], trimAscii(server));
        ep.tui_len = copyFixed(ep.tui_buf[0..], trimAscii(tui));
        ep.rpc_len = copyFixed(ep.rpc_buf[0..], trimAscii(rpc));
        const gp = trimAscii(gui_path);
        ep.gui_path_len = copyFixed(ep.gui_path_buf[0..], gp);
        ep.gui_format = classifyGuiEntrypoint(gp);
        return ep;
    }

    pub fn serverSlice(): []const u8 { return _.server_buf[0.._.server_len]; }
    pub fn tuiSlice(): []const u8 { return _.tui_buf[0.._.tui_len]; }
    pub fn rpcSlice(): []const u8 { return _.rpc_buf[0.._.rpc_len]; }
    pub fn guiPathSlice(): []const u8 { return _.gui_path_buf[0.._.gui_path_len]; }
}

/// Classifies a GUI entrypoint path following `host.ts`: `plugin.toml` -> psychoscript, `.cjs`/`.js` -> legacy-cjs.
pub fn classifyGuiEntrypoint(file_path: []const u8): GuiEntrypointFormat {
    const trimmed = trimAscii(file_path);
    if (trimmed.len == 0) return GuiEntrypointFormat.None;
    const base = pathBasename(trimmed);
    if (std.mem.eql(u8, base, "plugin.toml")) return GuiEntrypointFormat.Psychoscript;
    if (endsWith(base, ".cjs") || endsWith(base, ".js")) return GuiEntrypointFormat.LegacyCjs;
    return GuiEntrypointFormat.None;
}

/// Resolves fallback plugin ID when no server `define` ID is provided (`host.ts::packageID`).
pub fn resolvePackageId(directory: []const u8, declared_name: []const u8): []const u8 {
    const name = trimAscii(declared_name);
    if (name.len > 0) return name;
    return pathBasename(trimAscii(directory));
}

/// Checks if a plugin source specifier refers to a local file/directory (`source.ts::localSource`).
pub fn isLocalSourceSpec(spec: []const u8): bool {
    const s = trimAscii(spec);
    if (s.len == 0) return false;
    return startsWith(s, "file://") || startsWith(s, "./") || startsWith(s, "../") || startsWith(s, "/");
}

/// Guards against plugins bundling foreign copies of `@opencode/plugin` or `effect` (`runtime.ts::createForeignPackageFilter`).
pub fn isForeignRuntimeModule(module_path: []const u8, host_root: []const u8): bool {
    const p = trimAscii(module_path);
    if (p.len == 0) return false;
    const root = trimAscii(host_root);
    if (root.len > 0 && startsWith(p, root)) return false;
    return containsSlice(p, "node_modules/@opencode/plugin/") ||
        containsSlice(p, "node_modules/effect/");
}

// ============================================================================
// 4. Plugin `define` Contract (effect/plugin.ts, promise/plugin.ts, tui/plugin.ts)
// ============================================================================

pub struct PluginDefineInput {
    pub id: []const u8,
    pub name: []const u8 = "",
    pub version: []const u8 = "0.1.0",
    pub description: []const u8 = "",
    pub runtime_mode: PluginRuntimeMode = PluginRuntimeMode.Effect,
    pub capability_mask: u32 = 0,
    pub priority: i32 = 100,
    pub enabled: bool = true,
    pub server_entry: []const u8 = "",
    pub tui_entry: []const u8 = "",
    pub rpc_entry: []const u8 = "",
    pub gui_entry: []const u8 = "",
}

pub struct PluginDefinition {
    pub id_buf: [96]u8 = [0; 96], pub id_len: usize = 0,
    pub name_buf: [96]u8 = [0; 96], pub name_len: usize = 0,
    pub version_buf: [32]u8 = [0; 32], pub version_len: usize = 0,
    pub desc_buf: [192]u8 = [0; 192], pub desc_len: usize = 0,
    pub digest_buf: [64]u8 = [0; 64], pub digest_len: usize = 0,
    pub runtime_mode: PluginRuntimeMode = PluginRuntimeMode.Effect,
    pub capability_mask: u32 = 0, pub priority: i32 = 100, pub enabled: bool = true,
    pub entrypoints: PluginEntrypoints = PluginEntrypoints {},

    pub fn idSlice(): []const u8 { return _.id_buf[0.._.id_len]; }
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
    pub fn versionSlice(): []const u8 { return _.version_buf[0.._.version_len]; }
    pub fn descSlice(): []const u8 { return _.desc_buf[0.._.desc_len]; }
    pub fn digestSlice(): []const u8 { return _.digest_buf[0.._.digest_len]; }
    pub fn hasCapability(cap_bit: u32): bool { return (_.capability_mask & cap_bit) != 0; }
}

/// Pure `Plugin.define(...)` constructor validating metadata and computing a deterministic sandbox digest.
pub fn definePlugin(input: PluginDefineInput): PluginDefinition ! PluginSdkError {
    const id = trimAscii(input.id);
    const ver = trimAscii(input.version);
    if (id.len == 0 || ver.len == 0) return PluginSdkError.InvalidArgument;
    if (input.gui_entry.len > 0 && classifyGuiEntrypoint(input.gui_entry) == GuiEntrypointFormat.None) {
        return PluginSdkError.UnsupportedGuiFormat;
    }

    let def = PluginDefinition {
        runtime_mode: input.runtime_mode,
        capability_mask: input.capability_mask,
        priority: input.priority,
        enabled: input.enabled,
        entrypoints: PluginEntrypoints.init(input.server_entry, input.tui_entry, input.rpc_entry, input.gui_entry),
    };
    def.id_len = copyFixed(def.id_buf[0..], id);
    const display_name = trimAscii(input.name);
    def.name_len = copyFixed(def.name_buf[0..], if (display_name.len > 0) display_name else id);
    def.version_len = copyFixed(def.version_buf[0..], ver);
    def.desc_len = copyFixed(def.desc_buf[0..], trimAscii(input.description));

    let payload_buf: [160]u8 = [0; 160];
    let pos: usize = 0;
    pos += copyFixed(payload_buf[pos..], id);
    if (pos < payload_buf.len) {
        payload_buf[pos] = '@';
        pos += 1;
    }
    pos += copyFixed(payload_buf[pos..], ver);
    const hash_hex = computePayloadSha256Hex(payload_buf[0..pos]);
    def.digest_len = copyFixed(def.digest_buf[0..], hash_hex[0..]);
    return def;
}

// ============================================================================
// 5. Tool Parameter Schema Builder & Validator (effect/tool.ts, promise/tool.ts)
// ============================================================================

pub enum SchemaFieldType: u8 {
    String = 0, Integer = 1, Number = 2, Boolean = 3, Object = 4, Array = 5, Enum = 6,
    pub fn jsonTypeStr(): []const u8 {
        return switch (_) {
            SchemaFieldType.String => "string", SchemaFieldType.Integer => "integer", SchemaFieldType.Number => "number",
            SchemaFieldType.Boolean => "boolean", SchemaFieldType.Object => "object", SchemaFieldType.Array => "array",
            SchemaFieldType.Enum => "string",
        };
    }
}

pub struct ToolParamField {
    pub name_buf: [64]u8 = [0; 64], pub name_len: usize = 0,
    pub desc_buf: [128]u8 = [0; 128], pub desc_len: usize = 0,
    pub default_buf: [64]u8 = [0; 64], pub default_len: usize = 0,
    pub enum_csv_buf: [192]u8 = [0; 192], pub enum_csv_len: usize = 0,
    pub param_type: SchemaFieldType = SchemaFieldType.String,
    pub required: bool = false, pub min_len: usize = 0, pub max_len: usize = 0,
    pub min_val: i64 = 0, pub max_val: i64 = 0, pub has_numeric_bounds: bool = false,

    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
    pub fn descSlice(): []const u8 { return _.desc_buf[0.._.desc_len]; }
    pub fn defaultSlice(): []const u8 { return _.default_buf[0.._.default_len]; }
    pub fn enumCsvSlice(): []const u8 { return _.enum_csv_buf[0.._.enum_csv_len]; }
}

pub struct ToolArgEntry {
    pub name: []const u8,
    pub value: []const u8,
    pub value_type: SchemaFieldType = SchemaFieldType.String,
}

pub struct SchemaValidationResult {
    pub ok: bool = true,
    pub issue_count: usize = 0,
    pub error_field_buf: [64]u8 = [0; 64],
    pub error_field_len: usize = 0,
    pub error_msg_buf: [160]u8 = [0; 160],
    pub error_msg_len: usize = 0,

    pub fn errorFieldSlice(): []const u8 { return _.error_field_buf[0.._.error_field_len]; }
    pub fn errorMsgSlice(): []const u8 { return _.error_msg_buf[0.._.error_msg_len]; }

    fn recordError(*_, field: []const u8, msg: []const u8) {
        if (_.ok) {
            _.ok = false;
            _.error_field_len = copyFixed(_.error_field_buf[0..], field);
            _.error_msg_len = copyFixed(_.error_msg_buf[0..], msg);
        }
        _.issue_count += 1;
    }
}

type ParamFieldVec = ManagedVec<ToolParamField>;

pub struct ToolSchemaBuilder {
    pub alloc: std.mem.Allocator,
    pub fields: ParamFieldVec,

    pub static fn init(alloc: std.mem.Allocator): ToolSchemaBuilder {
        return ToolSchemaBuilder {
            alloc: alloc,
            fields: ParamFieldVec.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.fields.deinit();
    }

    pub fn fieldCount(): usize { return _.fields.len; }

    pub fn findField(name: []const u8): usize? {
        const slice = _.fields.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].nameSlice(), name)) return i;
        }
        return null;
    }

    fn pushField(*_, name: []const u8, desc: []const u8, f: *ToolParamField): void ! PluginSdkError {
        const clean = trimAscii(name);
        if (clean.len == 0) return PluginSdkError.InvalidArgument;
        if (_.findField(clean) != null) return PluginSdkError.DuplicateId;
        f.name_len = copyFixed(f.name_buf[0..], clean);
        f.desc_len = copyFixed(f.desc_buf[0..], trimAscii(desc));
        _.fields.push(f.*) catch return PluginSdkError.OutOfMemory;
    }

    pub fn addString(*_, name: []const u8, desc: []const u8, required: bool, min_len: usize, max_len: usize): void ! PluginSdkError {
        let f = ToolParamField { param_type: SchemaFieldType.String, required: required, min_len: min_len, max_len: max_len };
        try _.pushField(name, desc, &f);
    }

    pub fn addInt(*_, name: []const u8, desc: []const u8, required: bool, min_val: i64, max_val: i64, has_bounds: bool): void ! PluginSdkError {
        let f = ToolParamField { param_type: SchemaFieldType.Integer, required: required, min_val: min_val, max_val: max_val, has_numeric_bounds: has_bounds };
        try _.pushField(name, desc, &f);
    }

    pub fn addBool(*_, name: []const u8, desc: []const u8, required: bool, default_val: []const u8): void ! PluginSdkError {
        let f = ToolParamField { param_type: SchemaFieldType.Boolean, required: required };
        f.default_len = copyFixed(f.default_buf[0..], trimAscii(default_val));
        try _.pushField(name, desc, &f);
    }

    pub fn addEnum(*_, name: []const u8, desc: []const u8, required: bool, allowed_csv: []const u8): void ! PluginSdkError {
        const csv = trimAscii(allowed_csv);
        if (csv.len == 0) return PluginSdkError.InvalidArgument;
        let f = ToolParamField { param_type: SchemaFieldType.Enum, required: required };
        f.enum_csv_len = copyFixed(f.enum_csv_buf[0..], csv);
        try _.pushField(name, desc, &f);
    }

    pub fn addStructured(*_, name: []const u8, desc: []const u8, kind: SchemaFieldType, required: bool): void ! PluginSdkError {
        let f = ToolParamField { param_type: kind, required: required };
        try _.pushField(name, desc, &f);
    }

    pub fn validateArgs(args: []const ToolArgEntry): SchemaValidationResult {
        let res = SchemaValidationResult {};
        const fields = _.fields.asSlice();
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const f = fields[i];
            const fname = f.nameSlice();
            let found_idx: usize? = null;
            let j: usize = 0;
            while (j < args.len) : (j += 1) {
                if (std.mem.eql(u8, args[j].name, fname)) {
                    found_idx = j;
                    break;
                }
            }
            if (found_idx == null) {
                if (f.required) res.recordError(fname, "missing required parameter");
                continue;
            }
            const arg = args[found_idx.?];
            switch (f.param_type) {
                SchemaFieldType.String => {
                    if (arg.value_type != SchemaFieldType.String) {
                        res.recordError(fname, "expected string value");
                    } else if (arg.value.len < f.min_len) {
                        res.recordError(fname, "string shorter than minLength");
                    } else if (f.max_len > 0 && arg.value.len > f.max_len) {
                        res.recordError(fname, "string longer than maxLength");
                    }
                },
                SchemaFieldType.Integer => {
                    const parsed = std.fmt.parseInt(i64, trimAscii(arg.value), 10) catch null;
                    if (parsed == null) {
                        res.recordError(fname, "expected valid integer");
                    } else if (f.has_numeric_bounds && (parsed.? < f.min_val || parsed.? > f.max_val)) {
                        res.recordError(fname, "integer out of allowed bounds");
                    }
                },
                SchemaFieldType.Number => {
                    const parsed = std.fmt.parseFloat(f64, trimAscii(arg.value)) catch null;
                    if (parsed == null) res.recordError(fname, "expected valid number");
                },
                SchemaFieldType.Boolean => {
                    const v = trimAscii(arg.value);
                    if (!std.mem.eql(u8, v, "true") && !std.mem.eql(u8, v, "false")) {
                        res.recordError(fname, "expected boolean true/false");
                    }
                },
                SchemaFieldType.Enum => {
                    if (!csvContainsExact(f.enumCsvSlice(), arg.value)) {
                        res.recordError(fname, "value not in allowed enum set");
                    }
                },
                SchemaFieldType.Object => {
                    const v = trimAscii(arg.value);
                    if (v.len < 2 || v[0] != '{' || v[v.len - 1] != '}') {
                        res.recordError(fname, "expected JSON object");
                    }
                },
                SchemaFieldType.Array => {
                    const v = trimAscii(arg.value);
                    if (v.len < 2 || v[0] != '[' || v[v.len - 1] != ']') {
                        res.recordError(fname, "expected JSON array");
                    }
                },
            }
        }
        return res;
    }

    pub fn appendJsonSchema(out: *OwnedBytes): void ! PluginSdkError {
        out.appendSlice("{\"type\":\"object\",\"properties\":{") catch return PluginSdkError.OutOfMemory;
        const fields = _.fields.asSlice();
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const f = fields[i];
            if (i > 0) out.appendSlice(",") catch return PluginSdkError.OutOfMemory;
            try appendJsonEscaped(out, f.nameSlice());
            try appendKvStr(out, ":{\"type\":", f.param_type.jsonTypeStr());
            if (f.desc_len > 0) try appendKvStr(out, ",\"description\":", f.descSlice());
            if (f.param_type == SchemaFieldType.String && f.min_len > 0) try appendKvU32(out, ",\"minLength\":", @intCast(f.min_len));
            if (f.param_type == SchemaFieldType.String && f.max_len > 0) try appendKvU32(out, ",\"maxLength\":", @intCast(f.max_len));
            if (f.param_type == SchemaFieldType.Integer && f.has_numeric_bounds) {
                try appendKvInt(out, ",\"minimum\":", f.min_val);
                try appendKvInt(out, ",\"maximum\":", f.max_val);
            }
            if (f.param_type == SchemaFieldType.Enum && f.enum_csv_len > 0) {
                out.appendSlice(",\"enum\":[") catch return PluginSdkError.OutOfMemory;
                const csv = f.enumCsvSlice();
                let p: usize = 0;
                let count: usize = 0;
                while (p < csv.len) {
                    let q = p;
                    while (q < csv.len && csv[q] != ',') : (q += 1) {}
                    const tok = trimAscii(csv[p..q]);
                    if (tok.len > 0) {
                        if (count > 0) out.appendSlice(",") catch return PluginSdkError.OutOfMemory;
                        try appendJsonEscaped(out, tok);
                        count += 1;
                    }
                    p = if (q < csv.len) q + 1 else csv.len;
                }
                out.appendSlice("]") catch return PluginSdkError.OutOfMemory;
            }
            out.appendSlice("}") catch return PluginSdkError.OutOfMemory;
        }
        out.appendSlice("},\"required\":[") catch return PluginSdkError.OutOfMemory;
        let req_count: usize = 0;
        let r: usize = 0;
        while (r < fields.len) : (r += 1) {
            if (fields[r].required) {
                if (req_count > 0) out.appendSlice(",") catch return PluginSdkError.OutOfMemory;
                try appendJsonEscaped(out, fields[r].nameSlice());
                req_count += 1;
            }
        }
        out.appendSlice("]}") catch return PluginSdkError.OutOfMemory;
    }

    pub fn toJsonSchema(alloc: std.mem.Allocator): OwnedBytes ! PluginSdkError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        try _.appendJsonSchema(&out);
        return out;
    }
}

pub struct ToolDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96],
    pub plugin_id_len: usize = 0,
    pub id_buf: [96]u8 = [0; 96],
    pub id_len: usize = 0,
    pub namespace_buf: [64]u8 = [0; 64],
    pub namespace_len: usize = 0,
    pub desc_buf: [192]u8 = [0; 192],
    pub desc_len: usize = 0,
    pub codemode_enabled: bool = false,
    pub can_fail_before: bool = true,
    pub schema: ToolSchemaBuilder,

    pub static fn init(alloc: std.mem.Allocator, plugin_id: []const u8, id: []const u8, namespace_name: []const u8, desc: []const u8, codemode_enabled: bool): ToolDescriptor {
        let td = ToolDescriptor {
            codemode_enabled: codemode_enabled,
            schema: ToolSchemaBuilder.init(alloc),
        };
        td.plugin_id_len = copyFixed(td.plugin_id_buf[0..], trimAscii(plugin_id));
        td.id_len = copyFixed(td.id_buf[0..], trimAscii(id));
        td.namespace_len = copyFixed(td.namespace_buf[0..], trimAscii(namespace_name));
        td.desc_len = copyFixed(td.desc_buf[0..], trimAscii(desc));
        return td;
    }

    pub fn deinit(*_) { _.schema.deinit(); }
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn idSlice(): []const u8 { return _.id_buf[0.._.id_len]; }
    pub fn namespaceSlice(): []const u8 { return _.namespace_buf[0.._.namespace_len]; }
    pub fn descSlice(): []const u8 { return _.desc_buf[0.._.desc_len]; }
}

// ============================================================================
// 6. Hook Priority, Scoped Model Hooks & Event Subscription Contracts
// ============================================================================

pub enum HookDomain: u8 {
    Session = 0,
    Tool = 1,
    Permission = 2,
    Shell = 3,
    AiSdk = 4,
    Push = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            HookDomain.Session => "session",
            HookDomain.Tool => "tool",
            HookDomain.Permission => "permission",
            HookDomain.Shell => "shell",
            HookDomain.AiSdk => "aisdk",
            HookDomain.Push => "push",
        };
    }
}

pub enum HookName: u8 {
    SessionFork = 0,
    SessionPrompt = 1,
    SessionContext = 2,
    SessionCompaction = 3,
    SessionGenerate = 4,
    SessionTitle = 5,
    SessionModelResolve = 6,
    SessionModelRequest = 7,
    SessionHttpRequest = 8,
    SessionHttpResponse = 9,
    SessionWsHandshake = 10,
    SessionWsSend = 11,
    SessionWsReceive = 12,
    SessionRetry = 13,
    SessionStep = 14,
    SessionIdle = 15,
    ToolExecuteBefore = 16,
    ToolExecuteAfter = 17,
    PermissionEvaluate = 18,
    ShellCreateBefore = 19,
    AiSdkSdk = 20,
    AiSdkLanguage = 21,
    PushSend = 22,

    pub fn domain(): HookDomain {
        return switch (_) {
            HookName.ToolExecuteBefore, HookName.ToolExecuteAfter => HookDomain.Tool,
            HookName.PermissionEvaluate => HookDomain.Permission,
            HookName.ShellCreateBefore => HookDomain.Shell,
            HookName.AiSdkSdk, HookName.AiSdkLanguage => HookDomain.AiSdk,
            HookName.PushSend => HookDomain.Push,
            else => HookDomain.Session,
        };
    }

    pub fn supportsProviderScope(): bool {
        return switch (_) {
            HookName.SessionContext,
            HookName.SessionCompaction,
            HookName.SessionGenerate,
            HookName.SessionTitle,
            HookName.SessionModelResolve,
            HookName.SessionModelRequest,
            HookName.SessionHttpRequest,
            HookName.SessionHttpResponse,
            HookName.SessionWsHandshake,
            HookName.SessionWsSend,
            HookName.SessionWsReceive,
            HookName.SessionRetry,
            HookName.AiSdkSdk,
            HookName.AiSdkLanguage,
            => true,
            else => false,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            HookName.SessionFork => "session.fork",
            HookName.SessionPrompt => "session.prompt",
            HookName.SessionContext => "session.context",
            HookName.SessionCompaction => "session.compaction",
            HookName.SessionGenerate => "session.generate",
            HookName.SessionTitle => "session.title",
            HookName.SessionModelResolve => "session.experimental.model.resolve",
            HookName.SessionModelRequest => "session.model.request",
            HookName.SessionHttpRequest => "session.http.request",
            HookName.SessionHttpResponse => "session.http.response",
            HookName.SessionWsHandshake => "session.experimental.ws.handshake",
            HookName.SessionWsSend => "session.experimental.ws.send",
            HookName.SessionWsReceive => "session.experimental.ws.receive",
            HookName.SessionRetry => "session.retry",
            HookName.SessionStep => "session.experimental.step",
            HookName.SessionIdle => "session.experimental.idle",
            HookName.ToolExecuteBefore => "tool.execute.before",
            HookName.ToolExecuteAfter => "tool.execute.after",
            HookName.PermissionEvaluate => "permission.evaluate",
            HookName.ShellCreateBefore => "shell.create.before",
            HookName.AiSdkSdk => "aisdk.sdk",
            HookName.AiSdkLanguage => "aisdk.language",
            HookName.PushSend => "push.send",
        };
    }
}

pub struct HookDescriptor {
    pub registration_id: u64 = 0,
    pub plugin_id_buf: [96]u8 = [0; 96],
    pub plugin_id_len: usize = 0,
    pub hook: HookName = HookName.SessionPrompt,
    pub priority: i32 = 100,
    pub provider_scope_buf: [64]u8 = [0; 64],
    pub provider_scope_len: usize = 0,
    pub active: bool = true,

    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn providerScopeSlice(): []const u8 { return _.provider_scope_buf[0.._.provider_scope_len]; }

    pub fn matchesProvider(provider_id: []const u8): bool {
        if (_.provider_scope_len == 0) return true;
        return std.mem.eql(u8, _.providerScopeSlice(), trimAscii(provider_id));
    }
}

pub struct EventSubscription {
    pub subscription_id: u64 = 0,
    pub plugin_id_buf: [96]u8 = [0; 96],
    pub plugin_id_len: usize = 0,
    pub event_types_buf: [256]u8 = [0; 256],
    pub event_types_len: usize = 0,
    pub active: bool = true,

    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn eventTypesSlice(): []const u8 { return _.event_types_buf[0.._.event_types_len]; }

    pub fn matchesEvent(event_type: []const u8): bool {
        if (!_.active) return false;
        if (_.event_types_len == 0) return true;
        return csvContainsExact(_.eventTypesSlice(), event_type);
    }
}

// ============================================================================
// 7. Domain Interface Descriptors: Auth/Integration, Provider, VCS, Artifact,
//    WebSearch, Worktree, Command, RPC, Permission, GUI/TUI, Storage
// ============================================================================

pub enum IntegrationMethodKind: u8 {
    OAuth = 0, Command = 1, Key = 2, External = 3, Env = 4,
    pub fn asStr(): []const u8 {
        return switch (_) { IntegrationMethodKind.OAuth => "oauth", IntegrationMethodKind.Command => "command", IntegrationMethodKind.Key => "key", IntegrationMethodKind.External => "external", IntegrationMethodKind.Env => "env" };
    }
}

pub enum OAuthAuthMode: u8 {
    Auto = 0, Code = 1,
    pub fn asStr(): []const u8 { return switch (_) { OAuthAuthMode.Auto => "auto", OAuthAuthMode.Code => "code" }; }
}

pub struct IntegrationDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub integration_id_buf: [64]u8 = [0; 64], pub integration_id_len: usize = 0,
    pub method_id_buf: [64]u8 = [0; 64], pub method_id_len: usize = 0,
    pub label_buf: [96]u8 = [0; 96], pub label_len: usize = 0,
    pub env_names_buf: [128]u8 = [0; 128], pub env_names_len: usize = 0,
    pub method_kind: IntegrationMethodKind = IntegrationMethodKind.OAuth,
    pub oauth_mode: OAuthAuthMode = OAuthAuthMode.Auto,
    pub supports_refresh: bool = false, pub supports_revoke: bool = false,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn integrationIdSlice(): []const u8 { return _.integration_id_buf[0.._.integration_id_len]; }
    pub fn methodIdSlice(): []const u8 { return _.method_id_buf[0.._.method_id_len]; }
    pub fn labelSlice(): []const u8 { return _.label_buf[0.._.label_len]; }
}

pub struct ProviderDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub provider_id_buf: [64]u8 = [0; 64], pub provider_id_len: usize = 0,
    pub name_buf: [96]u8 = [0; 96], pub name_len: usize = 0,
    pub base_url_buf: [160]u8 = [0; 160], pub base_url_len: usize = 0,
    pub default_model_buf: [96]u8 = [0; 96], pub default_model_len: usize = 0,
    pub model_count: u32 = 0, pub supports_reasoning: bool = false, pub supports_tools: bool = true, pub supports_vision: bool = false,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn providerIdSlice(): []const u8 { return _.provider_id_buf[0.._.provider_id_len]; }
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
    pub fn defaultModelSlice(): []const u8 { return _.default_model_buf[0.._.default_model_len]; }
}

pub enum VcsMode: u8 {
    Working = 0, Branch = 1, Commit = 2,
    pub fn asStr(): []const u8 { return switch (_) { VcsMode.Working => "working", VcsMode.Branch => "branch", VcsMode.Commit => "commit" }; }
}

pub struct VcsDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub vcs_id_buf: [64]u8 = [0; 64], pub vcs_id_len: usize = 0,
    pub name_buf: [96]u8 = [0; 96], pub name_len: usize = 0,
    pub supports_init: bool = true, pub supports_base: bool = true, pub supports_untracked: bool = true, pub is_default: bool = false,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn vcsIdSlice(): []const u8 { return _.vcs_id_buf[0.._.vcs_id_len]; }
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
}

pub enum ArtifactVisibility: u8 {
    Private = 0, Unlisted = 1, Public = 2,
    pub fn asStr(): []const u8 { return switch (_) { ArtifactVisibility.Private => "private", ArtifactVisibility.Unlisted => "unlisted", ArtifactVisibility.Public => "public" }; }
}

pub struct ArtifactProviderDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub provider_id_buf: [64]u8 = [0; 64], pub provider_id_len: usize = 0,
    pub name_buf: [96]u8 = [0; 96], pub name_len: usize = 0,
    pub capability_mask: u32 = ARTIFACT_CAP_STATIC, pub default_audience: ArtifactVisibility = ArtifactVisibility.Private,
    pub supports_live_read: bool = false, pub is_default: bool = false,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn providerIdSlice(): []const u8 { return _.provider_id_buf[0.._.provider_id_len]; }
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
}

pub struct WebSearchDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub provider_id_buf: [64]u8 = [0; 64], pub provider_id_len: usize = 0,
    pub name_buf: [96]u8 = [0; 96], pub name_len: usize = 0,
    pub is_default: bool = false, pub disabled: bool = false,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn providerIdSlice(): []const u8 { return _.provider_id_buf[0.._.provider_id_len]; }
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
}

pub struct WorktreeDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub strategy_id_buf: [64]u8 = [0; 64], pub strategy_id_len: usize = 0,
    pub supports_branch: bool = true, pub supports_force_remove: bool = true,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn strategyIdSlice(): []const u8 { return _.strategy_id_buf[0.._.strategy_id_len]; }
}

pub struct CommandDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub name_buf: [64]u8 = [0; 64], pub name_len: usize = 0,
    pub desc_buf: [160]u8 = [0; 160], pub desc_len: usize = 0,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
}

pub struct RpcMethodDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub namespace_buf: [64]u8 = [0; 64], pub namespace_len: usize = 0,
    pub method_buf: [64]u8 = [0; 64], pub method_len: usize = 0,
    pub emits_events: bool = false,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn namespaceSlice(): []const u8 { return _.namespace_buf[0.._.namespace_len]; }
    pub fn methodSlice(): []const u8 { return _.method_buf[0.._.method_len]; }
}

pub enum PanelPresentation: u8 {
    Panel = 0, Fullscreen = 1,
    pub fn asStr(): []const u8 { return switch (_) { PanelPresentation.Panel => "panel", PanelPresentation.Fullscreen => "fullscreen" }; }
}

pub struct GuiSlotDescriptor {
    pub plugin_id_buf: [96]u8 = [0; 96], pub plugin_id_len: usize = 0,
    pub slot_path_buf: [96]u8 = [0; 96], pub slot_path_len: usize = 0,
    pub route_name_buf: [64]u8 = [0; 64], pub route_name_len: usize = 0,
    pub keymap_cmd_buf: [64]u8 = [0; 64], pub keymap_cmd_len: usize = 0,
    pub presentation: PanelPresentation = PanelPresentation.Panel,
    pub gui_format: GuiEntrypointFormat = GuiEntrypointFormat.None,
    pub fn pluginIdSlice(): []const u8 { return _.plugin_id_buf[0.._.plugin_id_len]; }
    pub fn slotPathSlice(): []const u8 { return _.slot_path_buf[0.._.slot_path_len]; }
    pub fn routeNameSlice(): []const u8 { return _.route_name_buf[0.._.route_name_len]; }
}

pub enum PermissionEffect: u8 {
    Allow = 0, Ask = 1, Deny = 2,
    pub fn asStr(): []const u8 { return switch (_) { PermissionEffect.Allow => "allow", PermissionEffect.Ask => "ask", PermissionEffect.Deny => "deny" }; }
}

pub struct StorageEntryRecord {
    pub key_buf: [128]u8 = [0; 128], pub key_len: usize = 0,
    pub val_buf: [256]u8 = [0; 256], pub val_len: usize = 0,
    pub fn keySlice(): []const u8 { return _.key_buf[0.._.key_len]; }
    pub fn valSlice(): []const u8 { return _.val_buf[0.._.val_len]; }
}

type StorageEntryVec = ManagedVec<StorageEntryRecord>;
type IndexVec = ManagedVec<usize>;

pub struct PluginKvStorage {
    pub alloc: std.mem.Allocator,
    pub entries: StorageEntryVec,

    pub static fn init(alloc: std.mem.Allocator): PluginKvStorage {
        return PluginKvStorage {
            alloc: alloc,
            entries: StorageEntryVec.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn set(*_, key: []const u8, value: []const u8): void ! PluginSdkError {
        const k = trimAscii(key);
        if (k.len == 0) return PluginSdkError.InvalidArgument;
        let mut_slice = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < mut_slice.len) : (i += 1) {
            if (std.mem.eql(u8, mut_slice[i].keySlice(), k)) {
                mut_slice[i].val_len = copyFixed(mut_slice[i].val_buf[0..], value);
                return;
            }
        }
        let rec = StorageEntryRecord {};
        rec.key_len = copyFixed(rec.key_buf[0..], k);
        rec.val_len = copyFixed(rec.val_buf[0..], value);
        _.entries.push(rec) catch return PluginSdkError.OutOfMemory;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        const k = trimAscii(key);
        const slice = _.entries.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].keySlice(), k)) return slice[i].valSlice();
        }
        return null;
    }

    pub fn remove(*_, key: []const u8): bool {
        const k = trimAscii(key);
        let mut_slice = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < mut_slice.len) : (i += 1) {
            if (std.mem.eql(u8, mut_slice[i].keySlice(), k)) {
                let j = i;
                while (j + 1 < mut_slice.len) : (j += 1) {
                    mut_slice[j] = mut_slice[j + 1];
                }
                _.entries.len -= 1;
                return true;
            }
        }
        return false;
    }

    /// Prefix scan with optional `after` cursor and `limit`, returning indices into `entries`.
    pub fn scan(prefix: []const u8, after: []const u8, limit: usize, out_indices: *IndexVec): bool ! PluginSdkError {
        out_indices.clear();
        const slice = _.entries.asSlice();
        let matched: usize = 0;
        let has_more = false;
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            const k = slice[i].keySlice();
            if (!startsWith(k, prefix)) continue;
            if (after.len > 0 && std.mem.order(u8, k, after) != .gt) continue;
            if (limit > 0 && matched >= limit) {
                has_more = true;
                break;
            }
            out_indices.push(i) catch return PluginSdkError.OutOfMemory;
            matched += 1;
        }
        return has_more;
    }
}

// ============================================================================
// 8. PluginSdkRegistry — Unified Registration, Hook Dispatch & Manifest JSON
// ============================================================================

type PluginDefVec = ManagedVec<PluginDefinition>;
type ToolDescVec = ManagedVec<ToolDescriptor>;
type HookDescVec = ManagedVec<HookDescriptor>;
type EventSubVec = ManagedVec<EventSubscription>;
type IntegrationDescVec = ManagedVec<IntegrationDescriptor>;
type ProviderDescVec = ManagedVec<ProviderDescriptor>;
type VcsDescVec = ManagedVec<VcsDescriptor>;
type ArtifactDescVec = ManagedVec<ArtifactProviderDescriptor>;
type WebSearchDescVec = ManagedVec<WebSearchDescriptor>;
type WorktreeDescVec = ManagedVec<WorktreeDescriptor>;
type CommandDescVec = ManagedVec<CommandDescriptor>;
type RpcDescVec = ManagedVec<RpcMethodDescriptor>;
type GuiSlotDescVec = ManagedVec<GuiSlotDescriptor>;

pub struct PluginSdkRegistry {
    pub alloc: std.mem.Allocator,
    pub app: AppInfo,
    pub sandbox: SkillSandbox,
    pub plugins: PluginDefVec,
    pub tools: ToolDescVec,
    pub hooks: HookDescVec,
    pub subscriptions: EventSubVec,
    pub integrations: IntegrationDescVec,
    pub providers: ProviderDescVec,
    pub vcs_list: VcsDescVec,
    pub artifacts: ArtifactDescVec,
    pub websearches: WebSearchDescVec,
    pub worktrees: WorktreeDescVec,
    pub commands: CommandDescVec,
    pub rpc_methods: RpcDescVec,
    pub gui_slots: GuiSlotDescVec,
    pub storage: PluginKvStorage,
    pub next_reg_id: u64,

    pub static fn init(alloc: std.mem.Allocator, app: AppInfo): PluginSdkRegistry {
        return PluginSdkRegistry {
            alloc: alloc,
            app: app,
            sandbox: SkillSandbox.init(alloc),
            plugins: PluginDefVec.init(alloc),
            tools: ToolDescVec.init(alloc),
            hooks: HookDescVec.init(alloc),
            subscriptions: EventSubVec.init(alloc),
            integrations: IntegrationDescVec.init(alloc),
            providers: ProviderDescVec.init(alloc),
            vcs_list: VcsDescVec.init(alloc),
            artifacts: ArtifactDescVec.init(alloc),
            websearches: WebSearchDescVec.init(alloc),
            worktrees: WorktreeDescVec.init(alloc),
            commands: CommandDescVec.init(alloc),
            rpc_methods: RpcDescVec.init(alloc),
            gui_slots: GuiSlotDescVec.init(alloc),
            storage: PluginKvStorage.init(alloc),
            next_reg_id: 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        let mut_tools = _.tools.asMutSlice();
        while (i < mut_tools.len) : (i += 1) { mut_tools[i].deinit(); }
        _.tools.deinit(); _.plugins.deinit(); _.hooks.deinit(); _.subscriptions.deinit();
        _.integrations.deinit(); _.providers.deinit(); _.vcs_list.deinit(); _.artifacts.deinit();
        _.websearches.deinit(); _.worktrees.deinit(); _.commands.deinit(); _.rpc_methods.deinit();
        _.gui_slots.deinit(); _.storage.deinit(); _.sandbox.deinit();
    }

    pub fn findPlugin(plugin_id: []const u8): usize? {
        const clean = trimAscii(plugin_id);
        const slice = _.plugins.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].idSlice(), clean)) return i;
        }
        return null;
    }

    pub fn registerPlugin(*_, def: PluginDefinition): void ! PluginSdkError {
        if (def.id_len == 0 || def.version_len == 0) return PluginSdkError.InvalidArgument;
        if (_.findPlugin(def.idSlice()) != null) return PluginSdkError.DuplicateId;

        * = _.sandbox.registerSkill(SkillManifestSpec {
            skill_id: def.idSlice(),
            version: def.versionSlice(),
            sha256_hex: def.digestSlice(),
        }) catch return PluginSdkError.SandboxViolation;

        _.plugins.push(def) catch return PluginSdkError.OutOfMemory;
    }

    fn ensurePlugin(*_, plugin_id: []const u8): usize ! PluginSdkError {
        const idx = _.findPlugin(plugin_id);
        if (idx == null) return PluginSdkError.NotFound;
        return idx.?;
    }

    fn addCapability(*_, plugin_idx: usize, cap_bit: u32) {
        let mut_p = _.plugins.asMutSlice();
        mut_p[plugin_idx].capability_mask |= cap_bit;
    }

    pub fn registerTool(*_, td: ToolDescriptor): usize ! PluginSdkError {
        const p_idx = try _.ensurePlugin(td.pluginIdSlice());
        if (td.id_len == 0) return PluginSdkError.InvalidArgument;
        const existing = _.tools.asSlice();
        let i: usize = 0;
        while (i < existing.len) : (i += 1) {
            if (std.mem.eql(u8, existing[i].idSlice(), td.idSlice())) return PluginSdkError.DuplicateId;
        }
        _.tools.push(td) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_TOOL);
        return _.tools.len - 1;
    }

    pub fn registerHook(*_, plugin_id: []const u8, hook: HookName, priority: i32, provider_scope: []const u8): u64 ! PluginSdkError {
        const p_idx = try _.ensurePlugin(plugin_id);
        const scope = trimAscii(provider_scope);
        if (scope.len > 0 && !hook.supportsProviderScope()) {
            return PluginSdkError.InvalidArgument;
        }
        const reg_id = _.next_reg_id;
        _.next_reg_id += 1;
        let hd = HookDescriptor {
            registration_id: reg_id,
            hook: hook,
            priority: priority,
            active: true,
        };
        hd.plugin_id_len = copyFixed(hd.plugin_id_buf[0..], trimAscii(plugin_id));
        hd.provider_scope_len = copyFixed(hd.provider_scope_buf[0..], scope);
        _.hooks.push(hd) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_HOOK);
        return reg_id;
    }

    pub fn disposeHook(*_, registration_id: u64): bool {
        let mut_hooks = _.hooks.asMutSlice();
        let i: usize = 0;
        while (i < mut_hooks.len) : (i += 1) {
            if (mut_hooks[i].registration_id == registration_id && mut_hooks[i].active) {
                mut_hooks[i].active = false;
                return true;
            }
        }
        return false;
    }

    /// Resolves active hooks for `hook` and `provider_id` in ascending priority order (tie-break by registration_id).
    pub fn resolveOrderedHooks(hook: HookName, provider_id: []const u8, out_indices: *IndexVec): void ! PluginSdkError {
        out_indices.clear();
        const slice = _.hooks.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            const h = slice[i];
            if (!h.active || h.hook != hook) continue;
            if (!h.matchesProvider(provider_id)) continue;
            const p_idx = _.findPlugin(h.pluginIdSlice());
            if (p_idx == null || !_.plugins.asSlice()[p_idx.?].enabled) continue;
            out_indices.push(i) catch return PluginSdkError.OutOfMemory;
        }

        let idxs = out_indices.asMutSlice();
        let a: usize = 1;
        while (a < idxs.len) : (a += 1) {
            const key_idx = idxs[a];
            const key_h = slice[key_idx];
            let b: usize = a;
            while (b > 0) : (b -= 1) {
                const prev_h = slice[idxs[b - 1]];
                const should_swap = (prev_h.priority > key_h.priority) ||
                    (prev_h.priority == key_h.priority && prev_h.registration_id > key_h.registration_id);
                if (!should_swap) break;
                idxs[b] = idxs[b - 1];
            }
            idxs[b] = key_idx;
        }
    }

    pub fn subscribeEvents(*_, plugin_id: []const u8, event_types_csv: []const u8): u64 ! PluginSdkError {
        const p_idx = try _.ensurePlugin(plugin_id);
        const sub_id = _.next_reg_id;
        _.next_reg_id += 1;
        let sub = EventSubscription {
            subscription_id: sub_id,
            active: true,
        };
        sub.plugin_id_len = copyFixed(sub.plugin_id_buf[0..], trimAscii(plugin_id));
        sub.event_types_len = copyFixed(sub.event_types_buf[0..], trimAscii(event_types_csv));
        _.subscriptions.push(sub) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_HOOK);
        return sub_id;
    }

    pub fn disposeSubscription(*_, subscription_id: u64): bool {
        let mut_subs = _.subscriptions.asMutSlice();
        let i: usize = 0;
        while (i < mut_subs.len) : (i += 1) {
            if (mut_subs[i].subscription_id == subscription_id && mut_subs[i].active) {
                mut_subs[i].active = false;
                return true;
            }
        }
        return false;
    }

    pub fn matchEventSubscribers(event_type: []const u8, out_indices: *IndexVec): void ! PluginSdkError {
        out_indices.clear();
        const slice = _.subscriptions.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (slice[i].matchesEvent(event_type)) {
                out_indices.push(i) catch return PluginSdkError.OutOfMemory;
            }
        }
    }

    pub fn registerIntegration(*_, desc: IntegrationDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.integration_id_len == 0) return PluginSdkError.InvalidArgument;
        _.integrations.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_INTEGRATION | CAP_AUTH);
    }

    pub fn registerProvider(*_, desc: ProviderDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.provider_id_len == 0) return PluginSdkError.InvalidArgument;
        _.providers.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_PROVIDER | CAP_MODEL);
    }

    pub fn registerVcs(*_, desc: VcsDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.vcs_id_len == 0) return PluginSdkError.InvalidArgument;
        _.vcs_list.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_VCS);
    }

    pub fn registerArtifactProvider(*_, desc: ArtifactProviderDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.provider_id_len == 0) return PluginSdkError.InvalidArgument;
        _.artifacts.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_ARTIFACT);
    }

    pub fn registerWebSearch(*_, desc: WebSearchDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.provider_id_len == 0) return PluginSdkError.InvalidArgument;
        _.websearches.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_WEBSEARCH);
    }

    pub fn registerWorktree(*_, desc: WorktreeDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.strategy_id_len == 0) return PluginSdkError.InvalidArgument;
        _.worktrees.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_WORKTREE);
    }

    pub fn registerCommand(*_, desc: CommandDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.name_len == 0) return PluginSdkError.InvalidArgument;
        _.commands.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_COMMAND);
    }

    pub fn registerRpcMethod(*_, desc: RpcMethodDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.namespace_len == 0 || desc.method_len == 0) return PluginSdkError.InvalidArgument;
        _.rpc_methods.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, CAP_RPC);
    }

    pub fn registerGuiSlot(*_, desc: GuiSlotDescriptor): void ! PluginSdkError {
        const p_idx = try _.ensurePlugin(desc.pluginIdSlice());
        if (desc.slot_path_len == 0) return PluginSdkError.InvalidArgument;
        _.gui_slots.push(desc) catch return PluginSdkError.OutOfMemory;
        _.addCapability(p_idx, if (desc.gui_format == GuiEntrypointFormat.None) CAP_TUI else CAP_GUI);
    }

    // ========================================================================
    // 9. Plugin Manifest JSON Serialization
    // ========================================================================

    pub fn serializePluginManifestJson(plugin_id: []const u8, alloc: std.mem.Allocator): OwnedBytes ! PluginSdkError {
        const idx = _.findPlugin(plugin_id);
        if (idx == null) return PluginSdkError.NotFound;
        const p = _.plugins.asSlice()[idx.?];
        const pid = p.idSlice();

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        try appendKvStr(&out, "{\"id\":", pid);
        try appendKvStr(&out, ",\"name\":", p.nameSlice());
        try appendKvStr(&out, ",\"version\":", p.versionSlice());
        try appendKvStr(&out, ",\"runtime\":", p.runtime_mode.asStr());
        try appendKvInt(&out, ",\"priority\":", p.priority);
        try appendKvBool(&out, ",\"enabled\":", p.enabled);
        try appendKvU32(&out, ",\"capabilities\":", p.capability_mask);
        try appendKvStr(&out, ",\"sandboxDigest\":", p.digestSlice());

        try appendKvStr(&out, ",\"entrypoints\":{\"server\":", p.entrypoints.serverSlice());
        try appendKvStr(&out, ",\"tui\":", p.entrypoints.tuiSlice());
        try appendKvStr(&out, ",\"rpc\":", p.entrypoints.rpcSlice());
        try appendKvStr(&out, ",\"guiFormat\":", p.entrypoints.gui_format.asStr());
        out.appendSlice("}") catch return PluginSdkError.OutOfMemory;

        out.appendSlice(",\"tools\":[") catch return PluginSdkError.OutOfMemory;
        let t_count: usize = 0;
        const tools = _.tools.asSlice();
        let ti: usize = 0;
        while (ti < tools.len) : (ti += 1) {
            if (!std.mem.eql(u8, tools[ti].pluginIdSlice(), pid)) continue;
            if (t_count > 0) out.appendSlice(",") catch return PluginSdkError.OutOfMemory;
            try appendKvStr(&out, "{\"id\":", tools[ti].idSlice());
            try appendKvStr(&out, ",\"namespace\":", tools[ti].namespaceSlice());
            try appendKvBool(&out, ",\"codemode\":", tools[ti].codemode_enabled);
            out.appendSlice(",\"inputSchema\":") catch return PluginSdkError.OutOfMemory;
            try tools[ti].schema.appendJsonSchema(&out);
            out.appendSlice("}") catch return PluginSdkError.OutOfMemory;
            t_count += 1;
        }
        out.appendSlice("]") catch return PluginSdkError.OutOfMemory;

        out.appendSlice(",\"hooks\":[") catch return PluginSdkError.OutOfMemory;
        let h_count: usize = 0;
        const hooks = _.hooks.asSlice();
        let hi: usize = 0;
        while (hi < hooks.len) : (hi += 1) {
            if (!hooks[hi].active || !std.mem.eql(u8, hooks[hi].pluginIdSlice(), pid)) continue;
            if (h_count > 0) out.appendSlice(",") catch return PluginSdkError.OutOfMemory;
            try appendKvStr(&out, "{\"name\":", hooks[hi].hook.asStr());
            try appendKvInt(&out, ",\"priority\":", hooks[hi].priority);
            if (hooks[hi].provider_scope_len > 0) try appendKvStr(&out, ",\"providerID\":", hooks[hi].providerScopeSlice());
            out.appendSlice("}") catch return PluginSdkError.OutOfMemory;
            h_count += 1;
        }
        out.appendSlice("]") catch return PluginSdkError.OutOfMemory;

        let integ_n: u32 = 0; let prov_n: u32 = 0; let vcs_n: u32 = 0;
        let art_n: u32 = 0; let ws_n: u32 = 0; let gui_n: u32 = 0;
        let k: usize = 0;
        while (k < _.integrations.len) : (k += 1) { if (std.mem.eql(u8, _.integrations.asSlice()[k].pluginIdSlice(), pid)) integ_n += 1; }
        k = 0; while (k < _.providers.len) : (k += 1) { if (std.mem.eql(u8, _.providers.asSlice()[k].pluginIdSlice(), pid)) prov_n += 1; }
        k = 0; while (k < _.vcs_list.len) : (k += 1) { if (std.mem.eql(u8, _.vcs_list.asSlice()[k].pluginIdSlice(), pid)) vcs_n += 1; }
        k = 0; while (k < _.artifacts.len) : (k += 1) { if (std.mem.eql(u8, _.artifacts.asSlice()[k].pluginIdSlice(), pid)) art_n += 1; }
        k = 0; while (k < _.websearches.len) : (k += 1) { if (std.mem.eql(u8, _.websearches.asSlice()[k].pluginIdSlice(), pid)) ws_n += 1; }
        k = 0; while (k < _.gui_slots.len) : (k += 1) { if (std.mem.eql(u8, _.gui_slots.asSlice()[k].pluginIdSlice(), pid)) gui_n += 1; }

        try appendKvU32(&out, ",\"domains\":{\"integrations\":", integ_n);
        try appendKvU32(&out, ",\"providers\":", prov_n);
        try appendKvU32(&out, ",\"vcs\":", vcs_n);
        try appendKvU32(&out, ",\"artifacts\":", art_n);
        try appendKvU32(&out, ",\"websearch\":", ws_n);
        try appendKvU32(&out, ",\"guiSlots\":", gui_n);
        out.appendSlice("}}") catch return PluginSdkError.OutOfMemory;
        return out;
    }

    pub fn serializeRegistrySummaryJson(alloc: std.mem.Allocator): OwnedBytes ! PluginSdkError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        try appendKvStr(&out, "{\"app\":", _.app.name);
        try appendKvStr(&out, ",\"version\":", _.app.version);
        try appendKvStr(&out, ",\"channel\":", _.app.channel);
        try appendKvU32(&out, ",\"pluginCount\":", @intCast(_.plugins.len));
        out.appendSlice(",\"plugins\":[") catch return PluginSdkError.OutOfMemory;
        const plist = _.plugins.asSlice();
        let i: usize = 0;
        while (i < plist.len) : (i += 1) {
            if (i > 0) out.appendSlice(",") catch return PluginSdkError.OutOfMemory;
            let one = try _.serializePluginManifestJson(plist[i].idSlice(), alloc);
            defer one.deinit();
            out.appendSlice(one.asSlice()) catch return PluginSdkError.OutOfMemory;
        }
        out.appendSlice("]}") catch return PluginSdkError.OutOfMemory;
        return out;
    }
}

// ============================================================================
// 10. Convenience Descriptor Constructors
// ============================================================================

pub fn makeIntegrationDescriptor(plugin_id: []const u8, integration_id: []const u8, method_id: []const u8, label: []const u8, kind: IntegrationMethodKind, oauth_mode: OAuthAuthMode, supports_refresh: bool, supports_revoke: bool): IntegrationDescriptor {
    let d = IntegrationDescriptor { method_kind: kind, oauth_mode: oauth_mode, supports_refresh: supports_refresh, supports_revoke: supports_revoke };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.integration_id_len = copyFixed(d.integration_id_buf[0..], trimAscii(integration_id));
    d.method_id_len = copyFixed(d.method_id_buf[0..], trimAscii(method_id));
    d.label_len = copyFixed(d.label_buf[0..], trimAscii(label));
    return d;
}

pub fn makeProviderDescriptor(plugin_id: []const u8, provider_id: []const u8, name: []const u8, base_url: []const u8, default_model: []const u8, model_count: u32, supports_reasoning: bool, supports_tools: bool, supports_vision: bool): ProviderDescriptor {
    let d = ProviderDescriptor { model_count: model_count, supports_reasoning: supports_reasoning, supports_tools: supports_tools, supports_vision: supports_vision };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.provider_id_len = copyFixed(d.provider_id_buf[0..], trimAscii(provider_id));
    d.name_len = copyFixed(d.name_buf[0..], trimAscii(name));
    d.base_url_len = copyFixed(d.base_url_buf[0..], trimAscii(base_url));
    d.default_model_len = copyFixed(d.default_model_buf[0..], trimAscii(default_model));
    return d;
}

pub fn makeVcsDescriptor(plugin_id: []const u8, vcs_id: []const u8, name: []const u8, supports_init: bool, supports_base: bool, is_default: bool): VcsDescriptor {
    let d = VcsDescriptor { supports_init: supports_init, supports_base: supports_base, is_default: is_default };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.vcs_id_len = copyFixed(d.vcs_id_buf[0..], trimAscii(vcs_id));
    d.name_len = copyFixed(d.name_buf[0..], trimAscii(name));
    return d;
}

pub fn makeArtifactDescriptor(plugin_id: []const u8, provider_id: []const u8, name: []const u8, capability_mask: u32, default_audience: ArtifactVisibility, supports_live_read: bool, is_default: bool): ArtifactProviderDescriptor {
    let d = ArtifactProviderDescriptor { capability_mask: capability_mask, default_audience: default_audience, supports_live_read: supports_live_read, is_default: is_default };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.provider_id_len = copyFixed(d.provider_id_buf[0..], trimAscii(provider_id));
    d.name_len = copyFixed(d.name_buf[0..], trimAscii(name));
    return d;
}

pub fn makeWebSearchDescriptor(plugin_id: []const u8, provider_id: []const u8, name: []const u8, is_default: bool): WebSearchDescriptor {
    let d = WebSearchDescriptor { is_default: is_default };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.provider_id_len = copyFixed(d.provider_id_buf[0..], trimAscii(provider_id));
    d.name_len = copyFixed(d.name_buf[0..], trimAscii(name));
    return d;
}

pub fn makeWorktreeDescriptor(plugin_id: []const u8, strategy_id: []const u8, supports_branch: bool, supports_force_remove: bool): WorktreeDescriptor {
    let d = WorktreeDescriptor { supports_branch: supports_branch, supports_force_remove: supports_force_remove };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.strategy_id_len = copyFixed(d.strategy_id_buf[0..], trimAscii(strategy_id));
    return d;
}

pub fn makeCommandDescriptor(plugin_id: []const u8, name: []const u8, desc: []const u8): CommandDescriptor {
    let d = CommandDescriptor {};
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.name_len = copyFixed(d.name_buf[0..], trimAscii(name));
    d.desc_len = copyFixed(d.desc_buf[0..], trimAscii(desc));
    return d;
}

pub fn makeRpcMethodDescriptor(plugin_id: []const u8, namespace_name: []const u8, method_name: []const u8, emits_events: bool): RpcMethodDescriptor {
    let d = RpcMethodDescriptor { emits_events: emits_events };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.namespace_len = copyFixed(d.namespace_buf[0..], trimAscii(namespace_name));
    d.method_len = copyFixed(d.method_buf[0..], trimAscii(method_name));
    return d;
}

pub fn makeGuiSlotDescriptor(plugin_id: []const u8, slot_path: []const u8, route_name: []const u8, keymap_cmd: []const u8, presentation: PanelPresentation, gui_format: GuiEntrypointFormat): GuiSlotDescriptor {
    let d = GuiSlotDescriptor { presentation: presentation, gui_format: gui_format };
    d.plugin_id_len = copyFixed(d.plugin_id_buf[0..], trimAscii(plugin_id));
    d.slot_path_len = copyFixed(d.slot_path_buf[0..], trimAscii(slot_path));
    d.route_name_len = copyFixed(d.route_name_buf[0..], trimAscii(route_name));
    d.keymap_cmd_len = copyFixed(d.keymap_cmd_buf[0..], trimAscii(keymap_cmd));
    return d;
}
