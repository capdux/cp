// Source: crates.io/toml (https://github.com/toml-rs/toml)
// TOML path query engine, wildcard/slice selector, table flattening/unflattening, and environment overlay.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlValue, TomlValueKind, TomlTable, TomlArray } from "./map.cp";
import { EditValue } from "./edit_value.cp";
import { EditItem, EditTable } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";

/// Compile-time feature gate for TOML path query & flatten/unflatten engine.
const FEATURE_TOML_QUERY: bool = true;

/// Segment kind in a parsed `TomlPath` expression.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlPathSegKind: u8 {
    /// Exact table key lookup (e.g. `.package` or `."my.key"`).
    Key = 0,
    /// Single array index lookup (e.g. `[0]` or `[-1]`).
    Index = 1,
    /// Wildcard matching every key in a table or every element in an array (`*` or `[*]`).
    Wildcard = 2,
    /// Array slice range (`[start:end]`).
    Slice = 3,
    /// Recursive descent matching any depth (`..key`).
    RecursiveKey = 4,
}

/// A single navigation segment in a `TomlPath`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlPathSegment {
    /// Segment kind.
    pub kind: TomlPathSegKind = .Key,
    /// Key text (for `.Key` and `.RecursiveKey`).
    pub key: []const u8 = "",
    /// Signed array index (for `.Index`; negative counts from end).
    pub index: isize = 0,
    /// Inclusive slice start (for `.Slice`).
    pub slice_start: usize = 0,
    /// Optional exclusive slice end (for `.Slice`; `null` means array length).
    pub slice_end: usize? = null,

    /// Creates a key lookup segment.
    pub static fn byKey(k: []const u8): TomlPathSegment {
        return TomlPathSegment{ kind: .Key, key: k };
    }

    /// Creates an array index segment.
    pub static fn byIndex(idx: isize): TomlPathSegment {
        return TomlPathSegment{ kind: .Index, index: idx };
    }

    /// Creates a wildcard segment.
    pub static fn wildcard(): TomlPathSegment {
        return TomlPathSegment{ kind: .Wildcard };
    }

    /// Creates an array slice segment.
    pub static fn bySlice(start: usize, end: usize?): TomlPathSegment {
        return TomlPathSegment{ kind: .Slice, slice_start: start, slice_end: end };
    }

    /// Creates a recursive key descent segment.
    pub static fn recursiveKey(k: []const u8): TomlPathSegment {
        return TomlPathSegment{ kind: .RecursiveKey, key: k };
    }
}

/// Error returned when parsing a `TomlPath` query string.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlPathError {
    /// Byte offset where the syntax error occurred.
    pub position: usize = 0,
    /// Human-readable error message.
    pub message: []const u8 = "invalid TOML path",

    pub static fn new(pos: usize, msg: []const u8): TomlPathError {
        return TomlPathError{ position: pos, message: msg };
    }
}

/// Parsed TOML path query expression (e.g. `package.dependencies.*.version`, `bin[0].name`, `..path`).
pub struct TomlPath {
    /// Allocator owning `segments` and any unescaped key slices.
    pub allocator: std.mem.Allocator,
    /// Ordered navigation segments.
    pub segments: ManagedVec<TomlPathSegment> = ManagedVec<TomlPathSegment>.init(std.heap.page_allocator),

    /// Creates an empty `TomlPath`.
    pub static fn init(allocator: std.mem.Allocator): TomlPath {
        return TomlPath{ allocator: allocator, segments: ManagedVec<TomlPathSegment>.init(allocator) };
    }

    /// Frees internal segment storage.
    pub fn deinit(*_) {
        _.segments.deinit();
    }

    /// Returns the number of segments.
    pub fn len(): usize {
        return _.segments.items.len;
    }

    /// Returns `true` if the path has no segments.
    pub fn isEmpty(): bool {
        return _.segments.items.len == 0;
    }

    /// Appends a segment to the path.
    pub fn push(*_, seg: TomlPathSegment): !void {
        _.segments.push(seg) catch return error.OutOfMemory;
    }

    /// Parses a TOML path expression (supports `a.b`, `a."b.c"`, `arr[0]`, `arr[-1]`, `arr[1:3]`, `*`, `..key`).
    pub static fn parse(allocator: std.mem.Allocator, expr: []const u8): !TomlPathParseResult {
        let path = TomlPath.init(allocator);
        errdefer path.deinit();

        let pos: usize = 0;
        // Skip optional leading `$` or `.`
        if (pos < expr.len and expr[pos] == '$') {
            pos += 1;
        }
        while (pos < expr.len) {
            if (expr[pos] == '.') {
                if (pos + 1 < expr.len and expr[pos + 1] == '.') {
                    pos += 2;
                    let key_start = pos;
                    while (pos < expr.len and expr[pos] != '.' and expr[pos] != '[') {
                        pos += 1;
                    }
                    if (pos == key_start) {
                        path.deinit();
                        return TomlPathParseResult.err(TomlPathError.new(pos, "expected key after `..`"));
                    }
                    try path.push(TomlPathSegment.recursiveKey(expr[key_start..pos]));
                    continue;
                }
                pos += 1;
                continue;
            }
            if (expr[pos] == '[') {
                pos += 1;
                if (pos >= expr.len) {
                    path.deinit();
                    return TomlPathParseResult.err(TomlPathError.new(pos, "unclosed `[` in path"));
                }
                if (expr[pos] == '*') {
                    pos += 1;
                    if (pos >= expr.len or expr[pos] != ']') {
                        path.deinit();
                        return TomlPathParseResult.err(TomlPathError.new(pos, "expected `]` after `*`"));
                    }
                    pos += 1;
                    try path.push(TomlPathSegment.wildcard());
                    continue;
                }
                if (expr[pos] == '"' or expr[pos] == '\'') {
                    let quote = expr[pos];
                    pos += 1;
                    let kstart = pos;
                    while (pos < expr.len and expr[pos] != quote) {
                        pos += 1;
                    }
                    if (pos >= expr.len) {
                        path.deinit();
                        return TomlPathParseResult.err(TomlPathError.new(pos, "unterminated quoted key in brackets"));
                    }
                    let key_slice = expr[kstart..pos];
                    pos += 1;
                    if (pos >= expr.len or expr[pos] != ']') {
                        path.deinit();
                        return TomlPathParseResult.err(TomlPathError.new(pos, "expected `]` after quoted key"));
                    }
                    pos += 1;
                    try path.push(TomlPathSegment.byKey(key_slice));
                    continue;
                }
                // Parse integer index or `start:end` slice
                let idx_start = pos;
                let colon_pos: usize? = null;
                while (pos < expr.len and expr[pos] != ']') {
                    if (expr[pos] == ':') {
                        colon_pos = pos;
                    }
                    pos += 1;
                }
                if (pos >= expr.len) {
                    path.deinit();
                    return TomlPathParseResult.err(TomlPathError.new(pos, "unclosed `[` in path"));
                }
                let inner = expr[idx_start..pos];
                pos += 1; // consume ']'
                if (cpos := colon_pos) {
                    let rel_c = cpos - idx_start;
                    let left = inner[0..rel_c];
                    let right = inner[rel_c + 1..inner.len];
                    let s_start: usize = 0;
                    if (left.len > 0) {
                        s_start = std.fmt.parseInt(usize, left, 10) catch {
                            path.deinit();
                            return TomlPathParseResult.err(TomlPathError.new(idx_start, "invalid slice start index"));
                        };
                    }
                    let s_end: usize? = null;
                    if (right.len > 0) {
                        s_end = std.fmt.parseInt(usize, right, 10) catch {
                            path.deinit();
                            return TomlPathParseResult.err(TomlPathError.new(cpos + 1, "invalid slice end index"));
                        };
                    }
                    try path.push(TomlPathSegment.bySlice(s_start, s_end));
                } else {
                    let parsed_idx = std.fmt.parseInt(isize, inner, 10) catch {
                        path.deinit();
                        return TomlPathParseResult.err(TomlPathError.new(idx_start, "invalid array index"));
                    };
                    try path.push(TomlPathSegment.byIndex(parsed_idx));
                }
                continue;
            }
            if (expr[pos] == '*') {
                pos += 1;
                try path.push(TomlPathSegment.wildcard());
                continue;
            }
            if (expr[pos] == '"' or expr[pos] == '\'') {
                let quote = expr[pos];
                pos += 1;
                let kstart = pos;
                while (pos < expr.len and expr[pos] != quote) {
                    pos += 1;
                }
                if (pos >= expr.len) {
                    path.deinit();
                    return TomlPathParseResult.err(TomlPathError.new(pos, "unterminated quoted key in path"));
                }
                let key_slice = expr[kstart..pos];
                pos += 1;
                try path.push(TomlPathSegment.byKey(key_slice));
                continue;
            }
            let kstart = pos;
            while (pos < expr.len and expr[pos] != '.' and expr[pos] != '[') {
                pos += 1;
            }
            let key_slice = expr[kstart..pos];
            if (key_slice.len > 0) {
                try path.push(TomlPathSegment.byKey(key_slice));
            }
        }
        return TomlPathParseResult.ok(path);
    }

    /// Formats the parsed path back into canonical string form.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.segments.items.len) {
            let seg = _.segments.items[i];
            switch (seg.kind) {
                .Key => {
                    if (i > 0) {
                        out.appendByte('.') catch return error.OutOfMemory;
                    }
                    out.appendSlice(seg.key) catch return error.OutOfMemory;
                },
                .Index => {
                    out.appendFmt("[{d}]", .{seg.index}) catch return error.OutOfMemory;
                },
                .Wildcard => {
                    if (i > 0) {
                        out.appendByte('.') catch return error.OutOfMemory;
                    }
                    out.appendByte('*') catch return error.OutOfMemory;
                },
                .Slice => {
                    if (e := seg.slice_end) {
                        out.appendFmt("[{d}:{d}]", .{ seg.slice_start, e }) catch return error.OutOfMemory;
                    } else {
                        out.appendFmt("[{d}:]", .{seg.slice_start}) catch return error.OutOfMemory;
                    }
                },
                .RecursiveKey => {
                    out.appendSlice("..") catch return error.OutOfMemory;
                    out.appendSlice(seg.key) catch return error.OutOfMemory;
                },
            }
            i += 1;
        }
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}

/// Result wrapper for `TomlPath.parse`.
pub struct TomlPathParseResult {
    pub is_ok: bool = false,
    pub path: TomlPath = undefined,
    pub error_info: TomlPathError = TomlPathError{},

    pub static fn ok(p: TomlPath): TomlPathParseResult { return TomlPathParseResult{ is_ok: true, path: p }; }
    pub static fn err(e: TomlPathError): TomlPathParseResult { return TomlPathParseResult{ is_ok: false, error_info: e }; }
}

/// A matched value paired with its resolved canonical path.
pub struct TomlQueryMatch {
    /// Canonical dotted path where the match was found.
    pub path: []u8 = "",
    /// Pointer to the matched `TomlValue`.
    pub value: *const TomlValue,
}

/// Query engine evaluating `TomlPath` expressions against a `TomlTable` or `TomlValue`.
pub struct TomlQueryEngine {
    /// Allocator owning match lists and path strings.
    pub allocator: std.mem.Allocator,

    /// Creates a new `TomlQueryEngine`.
    pub static fn init(allocator: std.mem.Allocator): TomlQueryEngine {
        return TomlQueryEngine{ allocator: allocator };
    }

    /// Evaluates a `TomlPath` against `root_val`, appending all matching pointers into `out`.
    pub fn selectValues(
        *_,
        root_val: *const TomlValue,
        path: *const TomlPath,
        out: *ManagedVec<*const TomlValue>,
    ): !void {
        try _.evalStep(root_val, path.segments.items, 0, out);
    }

    /// Evaluates a path expression string against `root_val` and returns the first match, if any.
    pub fn selectFirst(*_, root_val: *const TomlValue, expr: []const u8): !(*const TomlValue)? {
        let parsed = try TomlPath.parse(_.allocator, expr);
        if (!parsed.is_ok) {
            return null;
        }
        let path = parsed.path;
        defer path.deinit();
        let results = ManagedVec<*const TomlValue>.init(_.allocator);
        defer results.deinit();
        try _.selectValues(root_val, &path, &results);
        if (results.items.len == 0) {
            return null;
        }
        return results.items[0];
    }

    /// Recursive evaluation step across `segments[depth..]`.
    fn evalStep(
        *_,
        cur: *const TomlValue,
        segments: []const TomlPathSegment,
        depth: usize,
        out: *ManagedVec<*const TomlValue>,
    ): !void {
        if (depth >= segments.len) {
            out.push(cur) catch return error.OutOfMemory;
            return;
        }
        let seg = segments[depth];
        switch (seg.kind) {
            .Key => {
                if (cur.kind == .Table) {
                    if (idx := cur.table_val.indexOf(seg.key)) {
                        try _.evalStep(&cur.table_val.slots.items[idx].value, segments, depth + 1, out);
                    }
                }
            },
            .Index => {
                if (cur.kind == .Array) {
                    let n = cur.array_val.items.len;
                    if (n == 0) {
                        return;
                    }
                    let resolved: usize? = resolveSignedIndex(seg.index, n);
                    if (r := resolved) {
                        try _.evalStep(&cur.array_val.items[r], segments, depth + 1, out);
                    }
                }
            },
            .Wildcard => {
                if (cur.kind == .Table) {
                    let i: usize = 0;
                    while (i < cur.table_val.slots.items.len) {
                        try _.evalStep(&cur.table_val.slots.items[i].value, segments, depth + 1, out);
                        i += 1;
                    }
                } else if (cur.kind == .Array) {
                    let i: usize = 0;
                    while (i < cur.array_val.items.len) {
                        try _.evalStep(&cur.array_val.items[i], segments, depth + 1, out);
                        i += 1;
                    }
                }
            },
            .Slice => {
                if (cur.kind == .Array) {
                    let n = cur.array_val.items.len;
                    let start = if (seg.slice_start > n) { n } else { seg.slice_start };
                    let end = n;
                    if (e := seg.slice_end) {
                        end = if (e > n) { n } else { e };
                    }
                    let i = start;
                    while (i < end) {
                        try _.evalStep(&cur.array_val.items[i], segments, depth + 1, out);
                        i += 1;
                    }
                }
            },
            .RecursiveKey => {
                try _.evalRecursiveKey(cur, seg.key, segments, depth + 1, out);
            },
        }
    }

    /// Recursively searches `cur` and all nested tables/arrays for any table key matching `target_key`.
    fn evalRecursiveKey(
        *_,
        cur: *const TomlValue,
        target_key: []const u8,
        segments: []const TomlPathSegment,
        next_depth: usize,
        out: *ManagedVec<*const TomlValue>,
    ): !void {
        if (cur.kind == .Table) {
            let i: usize = 0;
            while (i < cur.table_val.slots.items.len) {
                let slot = &cur.table_val.slots.items[i];
                if (std.mem.eql(u8, slot.key, target_key)) {
                    try _.evalStep(&slot.value, segments, next_depth, out);
                }
                try _.evalRecursiveKey(&slot.value, target_key, segments, next_depth, out);
                i += 1;
            }
        } else if (cur.kind == .Array) {
            let i: usize = 0;
            while (i < cur.array_val.items.len) {
                try _.evalRecursiveKey(&cur.array_val.items[i], target_key, segments, next_depth, out);
                i += 1;
            }
        }
    }
}

/// Resolves a signed array index (`-1` => `len - 1`) against `len`, returning `null` if out of bounds.
pub fn resolveSignedIndex(idx: isize, len: usize): usize? {
    if (idx >= 0) {
        let u = idx as usize;
        if (u < len) {
            return u;
        }
        return null;
    }
    let abs_neg = (-idx) as usize;
    if (abs_neg > len) {
        return null;
    }
    return len - abs_neg;
}

/// A flattened `(dotted_key, value)` entry produced by `flattenTable`.
pub struct FlattenedEntry {
    /// Owned dotted key path (e.g. `"database.ports.0"` or `"server.host"`).
    pub path: []u8 = "",
    /// Cloned leaf `TomlValue`.
    pub value: TomlValue = TomlValue{},
}

/// Flattens a nested `TomlTable` into a list of `(dotted_key, leaf_value)` entries.
@cfg(FEATURE_TOML_QUERY)
pub fn flattenTable(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    separator: []const u8,
    flatten_arrays: bool,
    out: *ManagedVec<FlattenedEntry>,
): !void {
    let prefix = OwnedBytes.init(allocator);
    defer prefix.deinit();
    try flattenTableRec(allocator, table, separator, flatten_arrays, &prefix, out);
}

fn flattenTableRec(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    separator: []const u8,
    flatten_arrays: bool,
    prefix: *OwnedBytes,
    out: *ManagedVec<FlattenedEntry>,
): !void {
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        let saved_len = prefix.len;
        if (saved_len > 0) {
            prefix.appendSlice(separator) catch return error.OutOfMemory;
        }
        prefix.appendSlice(slot.key) catch return error.OutOfMemory;

        if (slot.value.kind == .Table and !slot.value.table_val.isEmpty()) {
            try flattenTableRec(allocator, &slot.value.table_val, separator, flatten_arrays, prefix, out);
        } else if (flatten_arrays and slot.value.kind == .Array and slot.value.array_val.items.len > 0) {
            try flattenArrayRec(allocator, &slot.value.array_val, separator, flatten_arrays, prefix, out);
        } else {
            let pdup = try unsafe { allocator.dupe(u8, prefix.items) };
            let vdup = try slot.value.deepClone(allocator);
            out.push(FlattenedEntry{ path: pdup, value: vdup }) catch return error.OutOfMemory;
        }
        prefix.len = saved_len;
        prefix.items = if (saved_len == 0) { prefix.buf[0..0] } else { prefix.buf[0..saved_len] };
        i += 1;
    }
}

fn flattenArrayRec(
    allocator: std.mem.Allocator,
    arr: *const TomlArray,
    separator: []const u8,
    flatten_arrays: bool,
    prefix: *OwnedBytes,
    out: *ManagedVec<FlattenedEntry>,
): !void {
    let i: usize = 0;
    while (i < arr.items.len) {
        let saved_len = prefix.len;
        prefix.appendSlice(separator) catch return error.OutOfMemory;
        prefix.appendFmt("{d}", .{i}) catch return error.OutOfMemory;

        let elem = &arr.items[i];
        if (elem.kind == .Table and !elem.table_val.isEmpty()) {
            try flattenTableRec(allocator, &elem.table_val, separator, flatten_arrays, prefix, out);
        } else if (elem.kind == .Array and elem.array_val.items.len > 0) {
            try flattenArrayRec(allocator, &elem.array_val, separator, flatten_arrays, prefix, out);
        } else {
            let pdup = try unsafe { allocator.dupe(u8, prefix.items) };
            let vdup = try elem.deepClone(allocator);
            out.push(FlattenedEntry{ path: pdup, value: vdup }) catch return error.OutOfMemory;
        }
        prefix.len = saved_len;
        prefix.items = if (saved_len == 0) { prefix.buf[0..0] } else { prefix.buf[0..saved_len] };
        i += 1;
    }
}

/// Reconstructs a nested `TomlTable` from a list of flattened `(dotted_key, value)` entries.
@cfg(FEATURE_TOML_QUERY)
pub fn unflattenTable(
    allocator: std.mem.Allocator,
    entries: []const FlattenedEntry,
    separator_byte: u8,
): !TomlTable {
    let root = TomlTable.new();
    errdefer root.deinit(allocator);

    let i: usize = 0;
    while (i < entries.len) {
        let e = &entries[i];
        let cloned_val = try e.value.deepClone(allocator);
        try insertSeparatedPath(allocator, &root, e.path, separator_byte, cloned_val);
        i += 1;
    }
    return root;
}

/// Inserts `value` into `root` along a path split by `sep_byte`.
fn insertSeparatedPath(
    allocator: std.mem.Allocator,
    root: *TomlTable,
    path: []const u8,
    sep_byte: u8,
    value: TomlValue,
): !void {
    let cur: *TomlTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len or path[i] == sep_byte) {
            let seg = path[start..i];
            if (i == path.len) {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                if (old := try cur.insert(allocator, kdup, value)) {
                    let mut_old = old;
                    mut_old.deinit(allocator);
                }
                return;
            }
            if (existing := cur.getMut(seg)) {
                if (existing.kind != .Table) {
                    existing.deinit(allocator);
                    *existing = TomlValue.emptyTable();
                }
                cur = &existing.table_val;
            } else {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                * = try cur.insert(allocator, kdup, TomlValue.emptyTable());
                if (created := cur.getMut(seg)) {
                    cur = &created.table_val;
                } else {
                    return;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
}

/// Environment variable override pair (`KEY=VALUE`) for `applyEnvOverlay`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EnvOverride {
    /// Environment variable name (e.g. `"APP__DATABASE__PORT"`).
    pub name: []const u8 = "",
    /// Raw string value (auto-parsed as bool/int/float/string).
    pub raw_value: []const u8 = "",
}

/// Applies environment-variable overrides with `prefix` (e.g. `"APP_"`) and nested delimiter (e.g. `"__"`).
@cfg(FEATURE_TOML_QUERY)
pub fn applyEnvOverlay(
    allocator: std.mem.Allocator,
    table: *TomlTable,
    prefix: []const u8,
    nested_delim: []const u8,
    overrides: []const EnvOverride,
): !usize {
    let applied: usize = 0;
    let i: usize = 0;
    while (i < overrides.len) {
        let ov = overrides[i];
        if (!std.mem.startsWith(u8, ov.name, prefix)) {
            i += 1;
            continue;
        }
        let rest = ov.name[prefix.len..ov.name.len];
        if (rest.len == 0) {
            i += 1;
            continue;
        }
        // Convert uppercase + nested_delim into lowercase dotted path
        let path_buf = OwnedBytes.init(allocator);
        defer path_buf.deinit();
        let p: usize = 0;
        while (p < rest.len) {
            if (nested_delim.len > 0 and p + nested_delim.len <= rest.len
                and std.mem.eql(u8, rest[p..p + nested_delim.len], nested_delim)) {
                path_buf.appendByte('.') catch return error.OutOfMemory;
                p += nested_delim.len;
            } else {
                let c = rest[p];
                if (c >= 'A' and c <= 'Z') {
                    path_buf.appendByte(c + 32) catch return error.OutOfMemory;
                } else {
                    path_buf.appendByte(c) catch return error.OutOfMemory;
                }
                p += 1;
            }
        }
        let parsed_val = try parseEnvScalar(allocator, ov.raw_value);
        try insertSeparatedPath(allocator, table, path_buf.items, '.', parsed_val);
        applied += 1;
        i += 1;
    }
    return applied;
}

/// Parses an environment variable string into a typed `TomlValue` (`bool`, `i64`, `f64`, or `String`).
pub fn parseEnvScalar(allocator: std.mem.Allocator, raw: []const u8): !TomlValue {
    if (std.mem.eql(u8, raw, "true")) {
        return TomlValue.fromBool(true);
    }
    if (std.mem.eql(u8, raw, "false")) {
        return TomlValue.fromBool(false);
    }
    if (raw.len > 0) {
        let iv_opt: i64? = std.fmt.parseInt(i64, raw, 10) catch null;
        if (iv := iv_opt) {
            return TomlValue.fromInt(iv);
        }
        let has_dot = false;
        let k: usize = 0;
        while (k < raw.len) {
            if (raw[k] == '.') {
                has_dot = true;
                break;
            }
            k += 1;
        }
        if (has_dot) {
            let fv_opt: f64? = std.fmt.parseFloat(f64, raw) catch null;
            if (fv := fv_opt) {
                return TomlValue.fromFloat(fv);
            }
        }
    }
    let dup = try unsafe { allocator.dupe(u8, raw) };
    return TomlValue.fromString(dup);
}
