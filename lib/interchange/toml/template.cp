// Source: crates.io/toml (https://github.com/toml-rs/toml)
// TOML template interpolation (`${VAR}`, `${VAR:-default}`, `${section.key}`), layered config stacks, and secret redaction.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlValue, TomlValueKind, TomlTable } from "./map.cp";
import { getTablePath, mergeTables } from "./value.cp";
import { fromStr } from "./de.cp";

/// Compile-time feature gate for TOML template interpolation and config layering.
const FEATURE_TOML_TEMPLATE: bool = true;

/// Variable binding passed into `TomlTemplateEngine`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TemplateVar {
    /// Variable name (e.g. `"ENV"`, `"HOME"`, `"PORT"`).
    pub name: []const u8 = "",
    /// Replacement UTF-8 value.
    pub value: []const u8 = "",
}

/// Error returned when template expansion fails.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TemplateError {
    /// Variable or reference name that failed.
    pub variable: []const u8 = "",
    /// Human-readable error message.
    pub message: []const u8 = "template expansion error",

    pub static fn new(variable: []const u8, msg: []const u8): TemplateError {
        return TemplateError{ variable: variable, message: msg };
    }
}

/// TOML string template expansion engine supporting `${VAR}`, `${VAR:-fallback}`, and `${table.key}` self-references.
pub struct TomlTemplateEngine {
    /// Allocator owning expanded strings.
    pub allocator: std.mem.Allocator,
    /// External environment / user variables.
    pub vars: ManagedVec<TemplateVar> = ManagedVec<TemplateVar>.init(std.heap.page_allocator),
    /// Whether unresolved variables without defaults produce an error (if `false`, preserved verbatim).
    pub strict_unresolved: bool = false,
    /// Maximum recursive expansion passes (prevents infinite self-referential loops).
    pub max_passes: usize = 8,
    /// Tracks whether the most recent expansion pass modified any string value.
    pub last_pass_changed: bool = false,

    /// Creates a new `TomlTemplateEngine`.
    pub static fn init(allocator: std.mem.Allocator, strict_unresolved: bool): TomlTemplateEngine {
        return TomlTemplateEngine{
            allocator: allocator,
            vars: ManagedVec<TemplateVar>.init(allocator),
            strict_unresolved: strict_unresolved,
            max_passes: 8,
        };
    }

    /// Releases the variable table.
    pub fn deinit(*_) {
        _.vars.deinit();
    }

    /// Registers or updates a template variable.
    pub fn setVar(*_, name: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                _.vars.items[i].value = value;
                return;
            }
            i += 1;
        }
        _.vars.push(TemplateVar{ name: name, value: value }) catch return error.OutOfMemory;
    }

    /// Looks up a variable in `_.vars`, falling back to dotted keys in `root` if provided.
    pub fn lookupVar(name: []const u8, root: (*TomlTable)?): ([]const u8)? {
        let i: usize = 0;
        while (i < _.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                return _.vars.items[i].value;
            }
            i += 1;
        }
        if (tbl := root) {
            if (v := getTablePath(tbl, name)) {
                if (v.kind == .String) {
                    return v.str_val;
                }
            }
        }
        return null;
    }

    /// Expands all `${...}` placeholders inside `input`, returning an owned expanded string.
    pub fn expandString(input: []const u8, root: (*TomlTable)?): !TemplateExpandResult {
        let out = OwnedBytes.init(_.allocator);
        errdefer out.deinit();
        let changed = false;
        let i: usize = 0;
        while (i < input.len) {
            if (input[i] == '$' and i + 1 < input.len and input[i + 1] == '{') {
                // Find matching `}`
                let close_pos: usize? = null;
                let j = i + 2;
                while (j < input.len) {
                    if (input[j] == '}') {
                        close_pos = j;
                        break;
                    }
                    j += 1;
                }
                if (cpos := close_pos) {
                    let expr = input[i + 2..cpos];
                    let var_name = expr;
                    let fallback: ([]const u8)? = null;
                    // Check for `:-` default separator
                    let k: usize = 0;
                    while (k + 1 < expr.len) {
                        if (expr[k] == ':' and expr[k + 1] == '-') {
                            var_name = expr[0..k];
                            fallback = expr[k + 2..expr.len];
                            break;
                        }
                        k += 1;
                    }
                    if (resolved := _.lookupVar(var_name, root)) {
                        out.appendSlice(resolved) catch return error.OutOfMemory;
                        changed = true;
                    } else if (fb := fallback) {
                        out.appendSlice(fb) catch return error.OutOfMemory;
                        changed = true;
                    } else if (_.strict_unresolved) {
                        out.deinit();
                        return TemplateExpandResult.err(TemplateError.new(var_name, "unresolved template variable"));
                    } else {
                        out.appendSlice(input[i..cpos + 1]) catch return error.OutOfMemory;
                    }
                    i = cpos + 1;
                    continue;
                }
            }
            out.appendByte(input[i]) catch return error.OutOfMemory;
            i += 1;
        }
        let owned = out.toOwnedSlice() catch return error.OutOfMemory;
        return TemplateExpandResult.ok(owned, changed);
    }

    /// Recursively expands all string values in `table` in place, up to `_.max_passes` iterations.
    pub fn expandTable(*_, table: *TomlTable): !TemplateError? {
        let pass: usize = 0;
        while (pass < _.max_passes) {
            _.last_pass_changed = false;
            let err_opt = try _.expandTablePass(table, table);
            if (e := err_opt) {
                return e;
            }
            if (!_.last_pass_changed) {
                return null;
            }
            pass += 1;
        }
        return TemplateError.new("", "template expansion exceeded maximum passes (possible cycle)");
    }

    fn expandTablePass(
        *_,
        cur: *TomlTable,
        root: *TomlTable,
    ): !TemplateError? {
        let i: usize = 0;
        while (i < cur.slots.items.len) {
            let v = &cur.slots.items[i].value;
            let err_opt = try _.expandValuePass(v, root);
            if (e := err_opt) {
                return e;
            }
            i += 1;
        }
        return null;
    }

    fn expandValuePass(
        *_,
        v: *TomlValue,
        root: *TomlTable,
    ): !TemplateError? {
        if (v.kind == .String) {
            let res = try _.expandString(v.str_val, root);
            if (!res.is_ok) {
                return res.error_info;
            }
            if (res.changed) {
                v.str_val = res.output;
                _.last_pass_changed = true;
            } else {
                unsafe {
                    _.allocator.free(res.output);
                }
            }
            return null;
        }
        if (v.kind == .Array) {
            let i: usize = 0;
            while (i < v.array_val.items.len) {
                let err_opt = try _.expandValuePass(&v.array_val.items[i], root);
                if (e := err_opt) {
                    return e;
                }
                i += 1;
            }
            return null;
        }
        if (v.kind == .Table) {
            return try _.expandTablePass(&v.table_val, root);
        }
        return null;
    }
}

/// Result wrapper for `TomlTemplateEngine.expandString`.
pub struct TemplateExpandResult {
    pub is_ok: bool = false,
    pub output: []u8 = "",
    pub changed: bool = false,
    pub error_info: TemplateError = TemplateError{},

    pub static fn ok(output: []u8, changed: bool): TemplateExpandResult {
        return TemplateExpandResult{ is_ok: true, output: output, changed: changed };
    }

    pub static fn err(e: TemplateError): TemplateExpandResult {
        return TemplateExpandResult{ is_ok: false, error_info: e };
    }
}

/// Named configuration layer in a `TomlConfigStack` (e.g. `"default"`, `"production"`, `"local"`).
pub struct ConfigLayer {
    /// Layer name (used for provenance tracking).
    pub name: []const u8 = "",
    /// Parsed `TomlTable` for this layer.
    pub table: TomlTable = TomlTable{},
}

/// Provenance record identifying which layer supplied the winning value for a dotted key.
pub struct KeyProvenance {
    /// Owned dotted key path.
    pub path: []u8 = "",
    /// Layer name that last wrote this key.
    pub source_layer: []const u8 = "",
}

/// Layered TOML configuration stack supporting `base -> profile -> override` merging with provenance.
pub struct TomlConfigStack {
    /// Allocator owning layers and provenance records.
    pub allocator: std.mem.Allocator,
    /// Ordered layers (lowest priority first, highest priority last).
    pub layers: ManagedVec<ConfigLayer> = ManagedVec<ConfigLayer>.init(std.heap.page_allocator),

    /// Creates a new empty `TomlConfigStack`.
    pub static fn init(allocator: std.mem.Allocator): TomlConfigStack {
        return TomlConfigStack{ allocator: allocator, layers: ManagedVec<ConfigLayer>.init(allocator) };
    }

    /// Releases all layers.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.layers.items.len) {
            _.layers.items[i].table.deinit(_.allocator);
            i += 1;
        }
        _.layers.deinit();
    }

    /// Parses a TOML string and appends it as a named layer. Returns `true` on parse success.
    pub fn addTomlLayer(*_, name: []const u8, toml_src: []const u8): !bool {
        let res = try fromStr(_.allocator, toml_src);
        if (!res.is_ok) {
            return false;
        }
        _.layers.push(ConfigLayer{ name: name, table: res.table }) catch return error.OutOfMemory;
        return true;
    }

    /// Appends a pre-built `TomlTable` as a named layer.
    pub fn addTableLayer(*_, name: []const u8, tbl: TomlTable): !void {
        _.layers.push(ConfigLayer{ name: name, table: tbl }) catch return error.OutOfMemory;
    }

    /// Resolves all layers in order into a single merged `TomlTable`.
    pub fn resolveMerged(*_): !TomlTable {
        let out = TomlTable.new();
        errdefer out.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.layers.items.len) {
            try mergeTables(_.allocator, &out, &_.layers.items[i].table);
            i += 1;
        }
        return out;
    }

    /// Records the winning layer name for every leaf key across all layers.
    pub fn computeProvenance(*_, out: *ManagedVec<KeyProvenance>): !void {
        let i: usize = 0;
        while (i < _.layers.items.len) {
            let layer = &_.layers.items[i];
            let prefix = OwnedBytes.init(_.allocator);
            defer prefix.deinit();
            try _.recordLayerProvenance(&layer.table, layer.name, &prefix, out);
            i += 1;
        }
    }

    fn recordLayerProvenance(
        *_,
        tbl: *const TomlTable,
        layer_name: []const u8,
        prefix: *OwnedBytes,
        out: *ManagedVec<KeyProvenance>,
    ): !void {
        let i: usize = 0;
        while (i < tbl.slots.items.len) {
            let slot = &tbl.slots.items[i];
            let saved = prefix.len;
            if (saved > 0) {
                prefix.appendByte('.') catch return error.OutOfMemory;
            }
            prefix.appendSlice(slot.key) catch return error.OutOfMemory;
            if (slot.value.kind == .Table) {
                try _.recordLayerProvenance(&slot.value.table_val, layer_name, prefix, out);
            } else {
                // Update existing provenance entry or append a new one
                let found = false;
                let j: usize = 0;
                while (j < out.items.len) {
                    if (std.mem.eql(u8, out.items[j].path, prefix.items)) {
                        out.items[j].source_layer = layer_name;
                        found = true;
                        break;
                    }
                    j += 1;
                }
                if (!found) {
                    let pdup = try unsafe { _.allocator.dupe(u8, prefix.items) };
                    out.push(KeyProvenance{ path: pdup, source_layer: layer_name }) catch return error.OutOfMemory;
                }
            }
            prefix.len = saved;
            prefix.items = if (saved == 0) { prefix.buf[0..0] } else { prefix.buf[0..saved] };
            i += 1;
        }
    }
}

/// Redacts sensitive string values (keys matching patterns such as `"password"`, `"secret"`, `"token"`, `"api_key"`).
@cfg(FEATURE_TOML_TEMPLATE)
pub fn redactSensitiveKeys(
    allocator: std.mem.Allocator,
    table: *TomlTable,
    mask: []const u8,
): !usize {
    let redacted: usize = 0;
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        if (slot.value.kind == .Table) {
            redacted += try redactSensitiveKeys(allocator, &slot.value.table_val, mask);
        } else if (slot.value.kind == .String and isSensitiveKeyName(slot.key)) {
            let mdup = try unsafe { allocator.dupe(u8, mask) };
            slot.value.str_val = mdup;
            redacted += 1;
        }
        i += 1;
    }
    return redacted;
}

/// Case-insensitive heuristic checking whether `key` likely holds a secret credential.
pub fn isSensitiveKeyName(key: []const u8): bool {
    return containsAsciiCaseInsensitive(key, "password")
        or containsAsciiCaseInsensitive(key, "secret")
        or containsAsciiCaseInsensitive(key, "token")
        or containsAsciiCaseInsensitive(key, "api_key")
        or containsAsciiCaseInsensitive(key, "apikey")
        or containsAsciiCaseInsensitive(key, "private_key");
}

fn containsAsciiCaseInsensitive(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0 or needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        let matched = true;
        let j: usize = 0;
        while (j < needle.len) {
            let a = haystack[i + j];
            let b = needle[j];
            if (a >= 'A' and a <= 'Z') { a = a + 32; }
            if (b >= 'A' and b <= 'Z') { b = b + 32; }
            if (a != b) {
                matched = false;
                break;
            }
            j += 1;
        }
        if (matched) {
            return true;
        }
        i += 1;
    }
    return false;
}
