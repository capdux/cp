// Source: npm/c12@4.0.0-rc.4 (https://github.com/unjs/c12, MIT) | Upstream LOC: 813 -> CP LOC: 853 (104.9%)
const std = @import("std");
import { exists, readFileSync, writeFileSync } from "cap:fs";
import { joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField, minifyJsonc } from "cap:json";
import { strEq, startsWith, endsWith, trim } from "cap:ascii";

export { EnvEntry, EnvMap, DotenvOptions, parseEnvSource, interpolateEnv, loadDotenv } from "./dotenv.cp";
import { DotenvOptions, EnvMap, loadDotenv } from "./dotenv.cp";

pub const SUPPORTED_EXTENSIONS: [12][]const u8 = [
    ".js", ".ts", ".mjs", ".cjs", ".mts", ".cts",
    ".json", ".jsonc", ".json5", ".yaml", ".yml", ".toml",
];

pub const GIGET_PREFIXES: [6][]const u8 = [
    "gh:", "github:", "gitlab:", "bitbucket:", "https://", "http://",
];

pub fn isGigetSource(source: []const u8): bool {
    for (i of 0..GIGET_PREFIXES.len) {
        if (startsWith(source, GIGET_PREFIXES[i])) return true;
    }
    return false;
}

pub fn emptyConfigObject(): JsonValue {
    return JsonValue{ tag: .Object, obj_val: [] };
}

pub fn getJsonField(val: JsonValue, key: []const u8): JsonValue? {
    if (val.tag != .Object) return null;
    for (i of 0..val.obj_val.len) {
        if (strEq(val.obj_val[i].key, key)) return val.obj_val[i].value;
    }
    return null;
}

// Deep defu-style merge: fields in `primary` take precedence over `defaults`.
// Nested objects are recursively merged; arrays concatenate primary + defaults.
pub fn mergeConfigValues(allocator: std.mem.Allocator, primary: JsonValue, defaults: JsonValue): !JsonValue {
    if (primary.tag == .Null) return defaults;
    if (defaults.tag == .Null) return primary;
    if (primary.tag != .Object || defaults.tag != .Object) return primary;

    let merged: std.ArrayList(JsonField) = .empty;
    errdefer merged.deinit(allocator);

    for (i of 0..primary.obj_val.len) {
        const pf = primary.obj_val[i];
        if (df := getJsonField(defaults, pf.key)) {
            if (pf.value.tag == .Object && df.tag == .Object) {
                const sub = try mergeConfigValues(allocator, pf.value, df);
                try merged.append(allocator, JsonField{ key: pf.key, value: sub });
            } else if (pf.value.tag == .Array && df.tag == .Array) {
                let arr: std.ArrayList(JsonValue) = .empty;
                try arr.appendSlice(allocator, pf.value.arr_val);
                try arr.appendSlice(allocator, df.arr_val);
                try merged.append(allocator, JsonField{
                    key: pf.key,
                    value: JsonValue{ tag: .Array, arr_val: try arr.toOwnedSlice(allocator) },
                });
            } else {
                try merged.append(allocator, pf);
            }
        } else {
            try merged.append(allocator, pf);
        }
    }

    for (i of 0..defaults.obj_val.len) {
        const df = defaults.obj_val[i];
        if (getJsonField(primary, df.key) == null) {
            try merged.append(allocator, df);
        }
    }

    return JsonValue{ tag: .Object, obj_val: try merged.toOwnedSlice(allocator) };
}

pub fn parseConfigJsonc(allocator: std.mem.Allocator, raw: []const u8): !JsonValue {
    const out_buf = try unsafe { allocator.alloc(u8, raw.len + 1) };
    const cleaned = minifyJsonc(raw, out_buf) orelse raw;
    const trimmed = trim(cleaned);
    if (trimmed.len == 0) return emptyConfigObject();
    return try JSON.parse(allocator, trimmed);
}

// Parse simple rc9 key=value files (with # comments and basic bool/int coercion).
pub fn parseRcSource(allocator: std.mem.Allocator, raw: []const u8): !JsonValue {
    let fields: std.ArrayList(JsonField) = .empty;
    errdefer fields.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw.len) {
        let end = pos;
        while (end < raw.len && raw[end] != '\n') end += 1;
        const line_raw = if (end > pos && raw[end - 1] == '\r') raw[pos..(end - 1)] else raw[pos..end];
        pos = if (end < raw.len) end + 1 else raw.len;

        const line = trim(line_raw);
        if (line.len == 0 || line[0] == '#' || line[0] == ';') continue;
        const eq = std.mem.indexOfScalar(u8, line, '=') orelse continue;
        const k = trim(line[0..eq]);
        let v = trim(line[(eq + 1)..]);
        if (k.len == 0) continue;

        let jv = JsonValue{ tag: .String, str_val: try unsafe { allocator.dupe(u8, v) } };
        if (strEq(v, "true")) {
            jv = JsonValue{ tag: .Bool, bool_val: true };
        } else if (strEq(v, "false")) {
            jv = JsonValue{ tag: .Bool, bool_val: false };
        } else if (strEq(v, "null")) {
            jv = JsonValue{ tag: .Null };
        } else if (v.len >= 2 && v[0] == '"' && v[v.len - 1] == '"') {
            jv = JsonValue{ tag: .String, str_val: try unsafe { allocator.dupe(u8, v[1..(v.len - 1)]) } };
        } else if (num := std.fmt.parseFloat(f64, v) catch null) {
            jv = JsonValue{ tag: .Number, num_val: num };
        }
        try fields.append(allocator, JsonField{ key: try unsafe { allocator.dupe(u8, k) }, value: jv });
    }
    return JsonValue{ tag: .Object, obj_val: try fields.toOwnedSlice(allocator) };
}

fn omitKey(allocator: std.mem.Allocator, obj: JsonValue, drop_key: []const u8): !JsonValue {
    if (obj.tag != .Object) return obj;
    let out: std.ArrayList(JsonField) = .empty;
    for (i of 0..obj.obj_val.len) {
        if (!strEq(obj.obj_val[i].key, drop_key)) {
            try out.append(allocator, obj.obj_val[i]);
        }
    }
    return JsonValue{ tag: .Object, obj_val: try out.toOwnedSlice(allocator) };
}

fn omitDollarKeys(allocator: std.mem.Allocator, obj: JsonValue): !JsonValue {
    if (obj.tag != .Object) return obj;
    let out: std.ArrayList(JsonField) = .empty;
    for (i of 0..obj.obj_val.len) {
        if (!startsWith(obj.obj_val[i].key, "$")) {
            try out.append(allocator, obj.obj_val[i]);
        }
    }
    return JsonValue{ tag: .Object, obj_val: try out.toOwnedSlice(allocator) };
}

pub fn applyEnvConfig(allocator: std.mem.Allocator, config: JsonValue, env_names: []const []const u8): !JsonValue {
    if (config.tag != .Object || env_names.len == 0) return config;
    let acc = config;
    let idx: usize = env_names.len;
    while (idx > 0) {
        idx -= 1;
        const env_name = env_names[idx];
        if (env_name.len == 0) continue;

        if (env_section := getJsonField(config, "$env")) {
            if (matched := getJsonField(env_section, env_name)) {
                if (matched.tag == .Object && matched.obj_val.len > 0) {
                    acc = try mergeConfigValues(allocator, matched, acc);
                }
            }
        }
        let dollar_buf: [128]u8 = undefined;
        if (dollar_key := std.fmt.bufPrint(&dollar_buf, "${s}", .{env_name}) catch null) {
            if (matched := getJsonField(config, dollar_key)) {
                if (matched.tag == .Object && matched.obj_val.len > 0) {
                    acc = try mergeConfigValues(allocator, matched, acc);
                }
            }
        }
    }
    return acc;
}

fn joinTwo(allocator: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    let buf: [4096]u8 = undefined;
    const parts: [2][]const u8 = [a, b];
    return try unsafe { allocator.dupe(u8, joinPosix(parts[0..], buf[0..])) };
}

fn joinThree(allocator: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ![]u8 {
    let buf: [4096]u8 = undefined;
    const parts: [3][]const u8 = [a, b, c];
    return try unsafe { allocator.dupe(u8, joinPosix(parts[0..], buf[0..])) };
}

fn resolveConfigFileCandidate(allocator: std.mem.Allocator, cwd: []const u8, base_name: []const u8): !([]u8)? {
    const direct = try joinTwo(allocator, cwd, base_name);
    if (exists(direct)) return direct;
    unsafe { allocator.free(direct); }

    const exts: [3][]const u8 = [".json", ".jsonc", ".json5"];
    for (i of 0..exts.len) {
        let name_buf: [512]u8 = undefined;
        const with_ext = std.fmt.bufPrint(&name_buf, "{s}{s}", .{ base_name, exts[i] }) catch continue;
        const cand = try joinTwo(allocator, cwd, with_ext);
        if (exists(cand)) return cand;
        unsafe { allocator.free(cand); }

        const dot_cand = try joinThree(allocator, cwd, ".config", with_ext);
        if (exists(dot_cand)) return dot_cand;
        unsafe { allocator.free(dot_cand); }

        if (endsWith(base_name, ".config")) {
            const stripped = base_name[0..(base_name.len - 7)];
            const stripped_ext = std.fmt.bufPrint(&name_buf, "{s}{s}", .{ stripped, exts[i] }) catch continue;
            const s_cand = try joinThree(allocator, cwd, ".config", stripped_ext);
            if (exists(s_cand)) return s_cand;
            unsafe { allocator.free(s_cand); }
        }
    }
    return null;
}

pub struct ConfigLayer {
    pub config: JsonValue,
    pub config_file: ([]const u8)? = null,
    pub cwd: ([]const u8)? = null,
    pub meta: JsonValue? = null,
}

pub struct LoadConfigOptions {
    pub cwd: []const u8 = ".",
    pub name: []const u8 = "config",
    pub config_file: ([]const u8)? = null,
    pub rc_file: ([]const u8)? = null,
    pub rc_enabled: bool = true,
    pub package_json_key: ([]const u8)? = null,
    pub env_names: []const []const u8 = [],
    pub overrides: JsonValue? = null,
    pub default_config: JsonValue? = null,
    pub defaults: JsonValue? = null,
    pub extend_enabled: bool = true,
    pub extend_key: []const u8 = "extends",
    pub dedupe_layers: bool = true,
    pub omit_dollar_keys: bool = false,
    pub config_file_required: bool = false,
    pub dotenv: DotenvOptions? = null,
}

pub struct ResolvedConfig {
    pub config: JsonValue,
    pub cwd: []const u8,
    pub config_file: ([]u8)? = null,
    pub layers: []ConfigLayer,
    pub meta: JsonValue? = null,
    pub dotenv: EnvMap? = null,
}

pub const C12Error = error{
    ConfigFileRequired,
    UnsupportedExtension,
    OutOfMemory,
};

fn hasSeen(seen: []const []const u8, path: []const u8): bool {
    for (i of 0..seen.len) {
        if (strEq(seen[i], path)) return true;
    }
    return false;
}

fn loadLayerFromDir(
    allocator: std.mem.Allocator,
    dir: []const u8,
    cfg_name: []const u8,
    opts: LoadConfigOptions,
    seen: *std.ArrayList([]const u8)
): !ConfigLayer? {
    const found_opt = try resolveConfigFileCandidate(allocator, dir, cfg_name);
    const found = found_opt orelse return null;
    if (opts.dedupe_layers && hasSeen(seen.items, found)) {
        unsafe { allocator.free(found); }
        return null;
    }
    try seen.append(allocator, found);
    const raw = readFileSync(found);
    let parsed = parseConfigJsonc(allocator, raw) catch emptyConfigObject();
    parsed = try applyEnvConfig(allocator, parsed, opts.env_names);
    const meta = getJsonField(parsed, "$meta");
    if (meta != null) {
        parsed = try omitKey(allocator, parsed, "$meta");
    }
    return ConfigLayer{
        config: parsed,
        config_file: found,
        cwd: dir,
        meta: meta,
    };
}

fn collectExtendedLayers(
    allocator: std.mem.Allocator,
    config: *JsonValue,
    base_dir: []const u8,
    cfg_name: []const u8,
    opts: LoadConfigOptions,
    seen: *std.ArrayList([]const u8),
    layers_out: *std.ArrayList(ConfigLayer)
): !void {
    if (!opts.extend_enabled) return;
    const ext_val = getJsonField(config.*, opts.extend_key) orelse return;
    config.* = try omitKey(allocator, config.*, opts.extend_key);

    let sources: std.ArrayList([]const u8) = .empty;
    defer sources.deinit(allocator);
    if (ext_val.tag == .String && ext_val.str_val.len > 0) {
        try sources.append(allocator, ext_val.str_val);
    } else if (ext_val.tag == .Array) {
        for (i of 0..ext_val.arr_val.len) {
            if (ext_val.arr_val[i].tag == .String && ext_val.arr_val[i].str_val.len > 0) {
                try sources.append(allocator, ext_val.arr_val[i].str_val);
            }
        }
    }

    for (i of 0..sources.items.len) {
        const src = sources.items[i];
        if (isGigetSource(src)) continue;
        const layer_dir = try joinTwo(allocator, base_dir, src);
        let layer_opt = try loadLayerFromDir(allocator, layer_dir, cfg_name, opts, seen);
        if (layer_opt == null) {
            // Try treating src as direct file path relative to base_dir
            if (exists(layer_dir)) {
                if (!(opts.dedupe_layers && hasSeen(seen.items, layer_dir))) {
                    try seen.append(allocator, layer_dir);
                    const raw = readFileSync(layer_dir);
                    let parsed = parseConfigJsonc(allocator, raw) catch emptyConfigObject();
                    parsed = try applyEnvConfig(allocator, parsed, opts.env_names);
                    const parent_dir = std.fs.path.dirname(layer_dir) orelse base_dir;
                    layer_opt = ConfigLayer{ config: parsed, config_file: layer_dir, cwd: parent_dir };
                }
            }
        }
        if (layer_opt != null) {
            let layer = layer_opt.?;
            try collectExtendedLayers(allocator, &layer.config, layer.cwd orelse base_dir, cfg_name, opts, seen, layers_out);
            try layers_out.append(allocator, layer);
        }
    }
}

pub fn loadConfig(allocator: std.mem.Allocator, opts: LoadConfigOptions): !ResolvedConfig {
    const cwd = if (opts.cwd.len > 0) opts.cwd else ".";
    const name = if (opts.name.len > 0) opts.name else "config";
    let cfg_name_buf: [256]u8 = undefined;
    const cfg_name = opts.config_file orelse (if (strEq(name, "config"))
        "config"
    else
        (std.fmt.bufPrint(&cfg_name_buf, "{s}.config", .{name}) catch "config"));

    let rc_name_buf: [256]u8 = undefined;
    const rc_name = opts.rc_file orelse (std.fmt.bufPrint(&rc_name_buf, ".{s}rc", .{name}) catch ".configrc");

    let loaded_env: EnvMap? = null;
    if (dopts := opts.dotenv) {
        let eff = dopts;
        if (strEq(eff.cwd, ".")) eff.cwd = cwd;
        loaded_env = try loadDotenv(allocator, eff, null);
    }

    let seen: std.ArrayList([]const u8) = .empty;
    defer seen.deinit(allocator);

    let main_layer = try loadLayerFromDir(allocator, cwd, cfg_name, opts, &seen);
    if (opts.config_file_required && main_layer == null) {
        return C12Error.ConfigFileRequired;
    }

    let rc_cfg: JsonValue? = null;
    if (opts.rc_enabled && rc_name.len > 0) {
        const rc_path = try joinTwo(allocator, cwd, rc_name);
        defer { unsafe { allocator.free(rc_path); } }
        if (exists(rc_path)) {
            rc_cfg = try parseRcSource(allocator, readFileSync(rc_path));
        }
    }

    let pkg_cfg: JsonValue? = null;
    if (pkg_key := opts.package_json_key) {
        const pkg_path = try joinTwo(allocator, cwd, "package.json");
        defer { unsafe { allocator.free(pkg_path); } }
        if (exists(pkg_path)) {
            if (pkg_json := JSON.parse(allocator, readFileSync(pkg_path)) catch null) {
                pkg_cfg = getJsonField(pkg_json, pkg_key);
            }
        }
    }

    let merged = emptyConfigObject();
    if (ov := opts.overrides) {
        const ov_env = try applyEnvConfig(allocator, ov, opts.env_names);
        merged = try mergeConfigValues(allocator, merged, ov_env);
    }
    if (ml := main_layer) {
        merged = try mergeConfigValues(allocator, merged, ml.config);
    }
    if (rc := rc_cfg) {
        merged = try mergeConfigValues(allocator, merged, rc);
    }
    if (pk := pkg_cfg) {
        merged = try mergeConfigValues(allocator, merged, pk);
    }
    if (dc := opts.default_config) {
        merged = try mergeConfigValues(allocator, merged, dc);
    }

    let ext_layers: std.ArrayList(ConfigLayer) = .empty;
    try collectExtendedLayers(allocator, &merged, cwd, cfg_name, opts, &seen, &ext_layers);
    for (i of 0..ext_layers.items.len) {
        merged = try mergeConfigValues(allocator, merged, ext_layers.items[i].config);
    }

    let all_layers: std.ArrayList(ConfigLayer) = .empty;
    if (ov := opts.overrides) try all_layers.append(allocator, ConfigLayer{ config: ov });
    if (ml := main_layer) try all_layers.append(allocator, ml);
    if (rc := rc_cfg) try all_layers.append(allocator, ConfigLayer{ config: rc, config_file: rc_name });
    if (pk := pkg_cfg) try all_layers.append(allocator, ConfigLayer{ config: pk, config_file: "package.json" });
    try all_layers.appendSlice(allocator, ext_layers.items);
    ext_layers.deinit(allocator);

    if (defs := opts.defaults) {
        merged = try mergeConfigValues(allocator, merged, defs);
    }
    if (opts.omit_dollar_keys) {
        merged = try omitDollarKeys(allocator, merged);
    }

    const resolved_file = if (ml := main_layer)
        (if (cf := ml.config_file) try unsafe { allocator.dupe(u8, cf) } else null)
    else
        null;

    return ResolvedConfig{
        config: merged,
        cwd: cwd,
        config_file: resolved_file,
        layers: try all_layers.toOwnedSlice(allocator),
        meta: if (ml := main_layer) ml.meta else null,
        dotenv: loaded_env,
    };
}

pub enum WatchEventKind {
    created,
    updated,
    removed,
}

pub fn mergeEventType(prev: WatchEventKind?, next: WatchEventKind): WatchEventKind? {
    if (p := prev) {
        if (p == .created) return if (next == .removed) null else .created;
        if (p == .removed && next == .created) return .updated;
    }
    return next;
}

pub struct UpdateConfigOptions {
    pub cwd: []const u8 = ".",
    pub config_file: []const u8 = "config",
    pub create_extension: []const u8 = ".json",
    pub initial_content: []const u8 = "{}\n",
}

pub struct UpdateConfigResult {
    pub config_file: []u8,
    pub created: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.config_file); }
    }
}

pub fn updateConfigFile(allocator: std.mem.Allocator, opts: UpdateConfigOptions, new_content: []const u8): !UpdateConfigResult {
    let found = try resolveConfigFileCandidate(allocator, opts.cwd, opts.config_file);
    let created = false;
    if (found == null) {
        let name_buf: [512]u8 = undefined;
        const fname = std.fmt.bufPrint(&name_buf, "{s}{s}", .{ opts.config_file, opts.create_extension }) catch opts.config_file;
        found = try joinTwo(allocator, opts.cwd, fname);
        writeFileSync(found.?, if (new_content.len > 0) new_content else opts.initial_content);
        created = true;
    } else {
        writeFileSync(found.?, new_content);
    }
    return UpdateConfigResult{ config_file: found.?, created: created };
}
