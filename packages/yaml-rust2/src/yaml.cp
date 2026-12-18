// YAML DOM representation (`YamlKind`, `YamlNode`, `YamlDoc`) and `YamlLoader`.
// Ported 1:1 from `yaml-rust2@0.13.2/src/yaml.rs`.

import { bytesEq, isDigit, isHex, asHex } from "./char_traits.cp";
import {
    TScalarStyle,
    Marker,
    ScanError,
    StringSpan,
    StringArena,
} from "./scanner_types.cp";
import {
    EventKind,
    Tag,
    Event as YamlEvent,
    Parser,
} from "./parser.cp";

/// Maximum YAML nodes stored in a `YamlDoc` arena.
pub const MAX_YAML_NODES: usize = 2048;

/// Maximum documents stored in a single `YamlDoc` stream.
pub const MAX_YAML_DOCS: usize = 64;

/// Maximum elements stored across all sequences in a `YamlDoc`.
pub const MAX_ARRAY_ITEMS: usize = 2048;

/// Maximum key-value entries stored across all mappings in a `YamlDoc`.
pub const MAX_HASH_ENTRIES: usize = 2048;

/// Maximum builder stack depth during `YamlLoader` event consumption.
pub const MAX_LOADER_DEPTH: usize = 128;

/// Maximum anchors resolved in a document.
pub const MAX_LOADER_ANCHORS: usize = 256;

/// Invalid/sentinel node index (`Yaml::BadValue`).
pub const BAD_NODE_ID: usize = 0;

/// Discriminant for a YAML node (`yaml_rust2::Yaml`).
pub enum YamlKind: u8 {
    /// Accessing a nonexistent node returns `BadValue`.
    BadValue = 0,
    /// YAML null (`null`, `Null`, `NULL`, `~`, or empty scalar).
    Null = 1,
    /// YAML boolean (`true`, `false`, `True`, `False`, `TRUE`, `FALSE`).
    Boolean = 2,
    /// YAML 64-bit signed integer.
    Integer = 3,
    /// YAML floating-point real (stored as both original string span and parsed `f64`).
    Real = 4,
    /// YAML UTF-8 string scalar.
    String = 5,
    /// YAML sequence (array of node IDs).
    Array = 6,
    /// YAML mapping (ordered list of key-value node ID pairs, preserving insertion order).
    Hash = 7,
    /// Unresolved YAML alias (`anchor_id`).
    Alias = 8,
}

/// A single key-value entry in a YAML mapping (`LinkedHashMap<Yaml, Yaml>` equivalent).
pub struct HashEntry {
    pub key_id: usize,
    pub val_id: usize,
    pub next_entry: usize,

    pub static fn empty(): HashEntry {
        return HashEntry { key_id: 0, val_id: 0, next_entry: 0 };
    }
}

/// An array element link in a YAML sequence.
pub struct ArrayItem {
    pub node_id: usize,
    pub next_item: usize,

    pub static fn empty(): ArrayItem {
        return ArrayItem { node_id: 0, next_item: 0 };
    }
}

/// A YAML DOM node stored in `YamlDoc`.
pub struct YamlNode {
    pub kind: YamlKind,
    pub bool_val: bool,
    pub int_val: i64,
    pub float_val: f64,
    pub str_span: StringSpan,
    pub alias_id: usize,
    /// Head index (1-based; 0 = empty) into `YamlDoc.array_items` or `YamlDoc.hash_entries`.
    pub first_child: usize,
    /// Tail index (1-based; 0 = empty) for O(1) insertion-order append.
    pub last_child: usize,
    /// Number of elements in `Array` or key-value pairs in `Hash`.
    pub child_count: usize,

    pub static fn badValue(): YamlNode {
        return YamlNode {
            kind: YamlKind.BadValue,
            bool_val: false,
            int_val: 0,
            float_val: 0.0,
            str_span: StringSpan.empty(),
            alias_id: 0,
            first_child: 0,
            last_child: 0,
            child_count: 0,
        };
    }

    pub static fn nullNode(): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Null;
        return n;
    }

    pub static fn boolNode(v: bool): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Boolean;
        n.bool_val = v;
        return n;
    }

    pub static fn intNode(v: i64): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Integer;
        n.int_val = v;
        return n;
    }

    pub static fn realNode(span: StringSpan, v: f64): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Real;
        n.str_span = span;
        n.float_val = v;
        return n;
    }

    pub static fn stringNode(span: StringSpan): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.String;
        n.str_span = span;
        return n;
    }

    pub static fn arrayNode(): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Array;
        return n;
    }

    pub static fn hashNode(): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Hash;
        return n;
    }

    pub static fn aliasNode(aid: usize): YamlNode {
        let n = YamlNode.badValue();
        n.kind = YamlKind.Alias;
        n.alias_id = aid;
        return n;
    }
}

/// Discriminant for `LoadError` (`yaml_rust2::yaml::LoadError`).
pub enum LoadErrorKind: u8 {
    None = 0,
    Scan = 1,
    Decode = 2,
    Overflow = 3,
}

/// An error that occurred while loading a YAML document (`yaml_rust2::yaml::LoadError`).
pub struct LoadError {
    pub kind: LoadErrorKind,
    pub scan_err: ScanError,
    pub message: string,

    pub static fn none(): LoadError {
        return LoadError {
            kind: LoadErrorKind.None,
            scan_err: ScanError.none(),
            message: "",
        };
    }

    pub static fn fromScan(e: ScanError): LoadError {
        return LoadError {
            kind: LoadErrorKind.Scan,
            scan_err: e,
            message: e.info,
        };
    }

    pub static fn decode(msg: string): LoadError {
        return LoadError {
            kind: LoadErrorKind.Decode,
            scan_err: ScanError.none(),
            message: msg,
        };
    }

    pub static fn overflow(msg: string): LoadError {
        return LoadError {
            kind: LoadErrorKind.Overflow,
            scan_err: ScanError.none(),
            message: msg,
        };
    }

    pub fn isActive(): bool {
        return _.kind != LoadErrorKind.None;
    }
}

/// Result of parsing a 64-bit signed integer under YAML 1.2 Core Schema.
pub struct ParseIntResult {
    pub ok: bool,
    pub value: i64,
}

/// Result of parsing an `f64` under YAML 1.2 Core Schema (`parse_f64` in `yaml.rs`).
pub struct ParseFloatResult {
    pub ok: bool,
    pub value: f64,
}

/// Checks whether `v` is a YAML 1.2 Core Schema null scalar (`null`, `Null`, `NULL`, `~`, or empty).
pub fn isNullScalar(v: []const u8): bool {
    if (v.len == 0) {
        return true;
    }
    return bytesEq(v, "~") || bytesEq(v, "null") || bytesEq(v, "Null") || bytesEq(v, "NULL");
}

/// Parses a YAML 1.2 Core Schema boolean (`true`/`True`/`TRUE`/`false`/`False`/`FALSE`).
pub fn parseBoolScalar(v: []const u8): bool? {
    if (bytesEq(v, "true") || bytesEq(v, "True") || bytesEq(v, "TRUE")) {
        return true;
    }
    if (bytesEq(v, "false") || bytesEq(v, "False") || bytesEq(v, "FALSE")) {
        return false;
    }
    return null;
}

/// Parses a YAML 1.2 Core Schema integer (decimal, `0x` hex, `0o` octal).
pub fn parseIntScalar(v: []const u8): ParseIntResult {
    if (v.len == 0) {
        return ParseIntResult { ok: false, value: 0 };
    }
    let idx: usize = 0;
    let neg = false;
    if (v[0] == '+') {
        idx = 1;
    } else if (v[0] == '-') {
        neg = true;
        idx = 1;
    }
    if (idx >= v.len) {
        return ParseIntResult { ok: false, value: 0 };
    }

    // Hexadecimal: `0x...` (only without sign in YAML 1.2 Core Schema, though we allow optional sign)
    if (v.len - idx >= 3 && v[idx] == '0' && v[idx + 1] == 'x') {
        idx += 2;
        let acc: i64 = 0;
        while (idx < v.len) {
            const c: u32 = @as(u32, @intCast(v[idx]));
            if (!isHex(c)) {
                return ParseIntResult { ok: false, value: 0 };
            }
            acc = acc * 16 + @as(i64, @intCast(asHex(c)));
            idx += 1;
        }
        return ParseIntResult { ok: true, value: if (neg) { -acc } else { acc } };
    }

    // Octal: `0o...`
    if (v.len - idx >= 3 && v[idx] == '0' && v[idx + 1] == 'o') {
        idx += 2;
        let acc: i64 = 0;
        while (idx < v.len) {
            const b = v[idx];
            if (b < '0' || b > '7') {
                return ParseIntResult { ok: false, value: 0 };
            }
            acc = acc * 8 + @as(i64, @intCast(b - '0'));
            idx += 1;
        }
        return ParseIntResult { ok: true, value: if (neg) { -acc } else { acc } };
    }

    // Decimal integer
    let acc: i64 = 0;
    let digits: usize = 0;
    while (idx < v.len) {
        const b = v[idx];
        if (b < '0' || b > '9') {
            return ParseIntResult { ok: false, value: 0 };
        }
        acc = acc * 10 + @as(i64, @intCast(b - '0'));
        digits += 1;
        idx += 1;
    }
    if (digits == 0) {
        return ParseIntResult { ok: false, value: 0 };
    }
    return ParseIntResult { ok: true, value: if (neg) { -acc } else { acc } };
}

/// Parses a YAML 1.2 Core Schema float (`.inf`, `-.inf`, `.nan`, or decimal float with `.` or `e`/`E`).
pub fn parseFloatScalar(v: []const u8): ParseFloatResult {
    if (v.len == 0) {
        return ParseFloatResult { ok: false, value: 0.0 };
    }
    if (bytesEq(v, ".inf") || bytesEq(v, ".Inf") || bytesEq(v, ".INF")
        || bytesEq(v, "+.inf") || bytesEq(v, "+.Inf") || bytesEq(v, "+.INF"))
    {
        return ParseFloatResult { ok: true, value: std.math.inf(f64) };
    }
    if (bytesEq(v, "-.inf") || bytesEq(v, "-.Inf") || bytesEq(v, "-.INF")) {
        return ParseFloatResult { ok: true, value: -std.math.inf(f64) };
    }
    if (bytesEq(v, ".nan") || bytesEq(v, ".NaN") || bytesEq(v, ".NAN")) {
        return ParseFloatResult { ok: true, value: std.math.nan(f64) };
    }

    let idx: usize = 0;
    let neg = false;
    if (v[0] == '+') {
        idx = 1;
    } else if (v[0] == '-') {
        neg = true;
        idx = 1;
    }
    if (idx >= v.len) {
        return ParseFloatResult { ok: false, value: 0.0 };
    }

    let int_part: f64 = 0.0;
    let frac_part: f64 = 0.0;
    let frac_scale: f64 = 0.1;
    let saw_digit = false;
    let saw_dot = false;
    let saw_exp = false;

    while (idx < v.len && v[idx] >= '0' && v[idx] <= '9') {
        int_part = int_part * 10.0 + @as(f64, @floatFromInt(@as(i64, @intCast(v[idx] - '0'))));
        saw_digit = true;
        idx += 1;
    }

    if (idx < v.len && v[idx] == '.') {
        saw_dot = true;
        idx += 1;
        while (idx < v.len && v[idx] >= '0' && v[idx] <= '9') {
            frac_part = frac_part + @as(f64, @floatFromInt(@as(i64, @intCast(v[idx] - '0')))) * frac_scale;
            frac_scale = frac_scale * 0.1;
            saw_digit = true;
            idx += 1;
        }
    }

    let exp_neg = false;
    let exp_val: i64 = 0;
    if (idx < v.len && (v[idx] == 'e' || v[idx] == 'E')) {
        saw_exp = true;
        idx += 1;
        if (idx < v.len && (v[idx] == '+' || v[idx] == '-')) {
            exp_neg = (v[idx] == '-');
            idx += 1;
        }
        let exp_digits: usize = 0;
        while (idx < v.len && v[idx] >= '0' && v[idx] <= '9') {
            exp_val = exp_val * 10 + @as(i64, @intCast(v[idx] - '0'));
            exp_digits += 1;
            idx += 1;
        }
        if (exp_digits == 0) {
            return ParseFloatResult { ok: false, value: 0.0 };
        }
    }

    if (idx != v.len || !saw_digit || (!saw_dot && !saw_exp)) {
        return ParseFloatResult { ok: false, value: 0.0 };
    }

    let result = int_part + frac_part;
    if (saw_exp && exp_val > 0) {
        let mult: f64 = 1.0;
        let k: i64 = 0;
        const limit: i64 = if (exp_val > 308) { 308 } else { exp_val };
        while (k < limit) {
            mult = mult * 10.0;
            k += 1;
        }
        if (exp_neg) {
            result = result / mult;
        } else {
            result = result * mult;
        }
    }
    if (neg) {
        result = -result;
    }
    return ParseFloatResult { ok: true, value: result };
}

/// Arena-backed YAML document collection (`Vec<Yaml>` + arena storage).
pub struct YamlDoc {
    pub nodes: [MAX_YAML_NODES]YamlNode,
    pub nodes_len: usize,
    pub docs: [MAX_YAML_DOCS]usize,
    pub docs_len: usize,
    pub array_items: [MAX_ARRAY_ITEMS]ArrayItem,
    pub array_items_len: usize,
    pub hash_entries: [MAX_HASH_ENTRIES]HashEntry,
    pub hash_entries_len: usize,
    pub arena: StringArena,

    pub static fn new(): YamlDoc {
        let d = YamlDoc {
            nodes: [YamlNode.badValue(); MAX_YAML_NODES],
            nodes_len: 1, // index 0 reserved for BAD_NODE_ID
            docs: [0; MAX_YAML_DOCS],
            docs_len: 0,
            array_items: [ArrayItem.empty(); MAX_ARRAY_ITEMS],
            array_items_len: 1, // 1-based linked list indices
            hash_entries: [HashEntry.empty(); MAX_HASH_ENTRIES],
            hash_entries_len: 1, // 1-based linked list indices
            arena: StringArena.new(),
        };
        return d;
    }

    /// Allocates a new node in the arena and returns its node ID (`0` on overflow).
    pub fn allocNode(*_, node: YamlNode): usize {
        if (_.nodes_len >= MAX_YAML_NODES) {
            return BAD_NODE_ID;
        }
        const id = _.nodes_len;
        _.nodes[id] = node;
        _.nodes_len += 1;
        return id;
    }

    /// Interns a byte slice into this document's string arena.
    pub fn internStr(*_, s: []const u8): StringSpan {
        return _.arena.pushSlice(s);
    }

    /// Appends an element `elem_id` to an `Array` node `arr_id`.
    pub fn arrayPush(*_, arr_id: usize, elem_id: usize): bool {
        if (arr_id == 0 || arr_id >= _.nodes_len || _.nodes[arr_id].kind != YamlKind.Array) {
            return false;
        }
        if (_.array_items_len >= MAX_ARRAY_ITEMS) {
            return false;
        }
        const item_idx = _.array_items_len;
        _.array_items[item_idx] = ArrayItem { node_id: elem_id, next_item: 0 };
        _.array_items_len += 1;
        if (_.nodes[arr_id].first_child == 0) {
            _.nodes[arr_id].first_child = item_idx;
            _.nodes[arr_id].last_child = item_idx;
        } else {
            _.array_items[_.nodes[arr_id].last_child].next_item = item_idx;
            _.nodes[arr_id].last_child = item_idx;
        }
        _.nodes[arr_id].child_count += 1;
        return true;
    }

    /// Inserts or updates a `(key_id, val_id)` entry in a `Hash` node `hash_id` (preserving insertion order).
    pub fn hashInsert(*_, hash_id: usize, key_id: usize, val_id: usize): bool {
        if (hash_id == 0 || hash_id >= _.nodes_len || _.nodes[hash_id].kind != YamlKind.Hash) {
            return false;
        }
        // Check if key already exists; if so, overwrite value (YAML 1.2 / LinkedHashMap semantics)
        let cur = _.nodes[hash_id].first_child;
        while (cur != 0) {
            if (_.nodesEqual(_.hash_entries[cur].key_id, key_id)) {
                _.hash_entries[cur].val_id = val_id;
                return true;
            }
            cur = _.hash_entries[cur].next_entry;
        }
        if (_.hash_entries_len >= MAX_HASH_ENTRIES) {
            return false;
        }
        const entry_idx = _.hash_entries_len;
        _.hash_entries[entry_idx] = HashEntry { key_id: key_id, val_id: val_id, next_entry: 0 };
        _.hash_entries_len += 1;
        if (_.nodes[hash_id].first_child == 0) {
            _.nodes[hash_id].first_child = entry_idx;
            _.nodes[hash_id].last_child = entry_idx;
        } else {
            _.hash_entries[_.nodes[hash_id].last_child].next_entry = entry_idx;
            _.nodes[hash_id].last_child = entry_idx;
        }
        _.nodes[hash_id].child_count += 1;
        return true;
    }

    /// Deep-clones a node subtree (used when resolving YAML aliases `*anchor`).
    pub fn cloneNode(*_, src_id: usize): usize {
        if (src_id == 0 || src_id >= _.nodes_len) {
            return BAD_NODE_ID;
        }
        const n = _.nodes[src_id];
        if (n.kind == YamlKind.Array) {
            const new_arr = _.allocNode(YamlNode.arrayNode());
            if (new_arr == 0) {
                return 0;
            }
            let cur = n.first_child;
            while (cur != 0) {
                const cloned_item = _.cloneNode(_.array_items[cur].node_id);
                _.arrayPush(new_arr, cloned_item);
                cur = _.array_items[cur].next_item;
            }
            return new_arr;
        }
        if (n.kind == YamlKind.Hash) {
            const new_hash = _.allocNode(YamlNode.hashNode());
            if (new_hash == 0) {
                return 0;
            }
            let cur = n.first_child;
            while (cur != 0) {
                const ck = _.cloneNode(_.hash_entries[cur].key_id);
                const cv = _.cloneNode(_.hash_entries[cur].val_id);
                _.hashInsert(new_hash, ck, cv);
                cur = _.hash_entries[cur].next_entry;
            }
            return new_hash;
        }
        return _.allocNode(n);
    }

    /// Returns the number of YAML documents loaded.
    pub fn docCount(): usize {
        return _.docs_len;
    }

    /// Returns the root node ID of document `idx` (or `BAD_NODE_ID` if out of bounds).
    pub fn docRoot(idx: usize): usize {
        if (idx >= _.docs_len) {
            return BAD_NODE_ID;
        }
        return _.docs[idx];
    }

    /// Returns the `YamlKind` of node `id`.
    pub fn nodeKind(id: usize): YamlKind {
        if (id >= _.nodes_len) {
            return YamlKind.BadValue;
        }
        return _.nodes[id].kind;
    }

    /// Returns `true` if node `id` is `YamlKind.Null` (`Yaml::is_null`).
    pub fn isNull(id: usize): bool {
        return _.nodeKind(id) == YamlKind.Null;
    }

    /// Returns `true` if node `id` is `YamlKind.BadValue` (`Yaml::is_badvalue`).
    pub fn isBadValue(id: usize): bool {
        return _.nodeKind(id) == YamlKind.BadValue;
    }

    /// Returns `true` if node `id` is `YamlKind.Array` (`Yaml::is_array`).
    pub fn isArray(id: usize): bool {
        return _.nodeKind(id) == YamlKind.Array;
    }

    /// Returns `true` if node `id` is `YamlKind.Hash`.
    pub fn isHash(id: usize): bool {
        return _.nodeKind(id) == YamlKind.Hash;
    }

    /// Returns `bool?` if node `id` is `YamlKind.Boolean` (`Yaml::as_bool`).
    pub fn asBool(id: usize): bool? {
        if (id < _.nodes_len && _.nodes[id].kind == YamlKind.Boolean) {
            return _.nodes[id].bool_val;
        }
        return null;
    }

    /// Returns `i64?` if node `id` is `YamlKind.Integer` (`Yaml::as_i64`).
    pub fn asI64(id: usize): i64? {
        if (id < _.nodes_len && _.nodes[id].kind == YamlKind.Integer) {
            return _.nodes[id].int_val;
        }
        return null;
    }

    /// Returns `f64?` if node `id` is `YamlKind.Real` (`Yaml::as_f64`).
    pub fn asF64(id: usize): f64? {
        if (id < _.nodes_len && _.nodes[id].kind == YamlKind.Real) {
            return _.nodes[id].float_val;
        }
        return null;
    }

    /// Returns `([]const u8)?` if node `id` is `YamlKind.String` or `YamlKind.Real` (`Yaml::as_str`).
    pub fn asStr(id: usize): ([]const u8)? {
        if (id < _.nodes_len && (_.nodes[id].kind == YamlKind.String || _.nodes[id].kind == YamlKind.Real)) {
            return _.arena.getSpan(_.nodes[id].str_span);
        }
        return null;
    }

    /// Returns the raw string bytes for a `String` or `Real` node, or empty slice otherwise.
    pub fn strBytes(id: usize): []const u8 {
        if (id < _.nodes_len && (_.nodes[id].kind == YamlKind.String || _.nodes[id].kind == YamlKind.Real)) {
            return _.arena.getSpan(_.nodes[id].str_span);
        }
        return _.arena.buf[0..0];
    }

    /// Returns the number of elements in an `Array` node (`0` if not an array).
    pub fn arrayLen(id: usize): usize {
        if (id < _.nodes_len && _.nodes[id].kind == YamlKind.Array) {
            return _.nodes[id].child_count;
        }
        return 0;
    }

    /// Returns the `idx`-th element node ID in an `Array` node (`BAD_NODE_ID` if out of bounds).
    pub fn arrayGet(id: usize, idx: usize): usize {
        if (id >= _.nodes_len || _.nodes[id].kind != YamlKind.Array) {
            return BAD_NODE_ID;
        }
        let cur = _.nodes[id].first_child;
        let i: usize = 0;
        while (cur != 0) {
            if (i == idx) {
                return _.array_items[cur].node_id;
            }
            cur = _.array_items[cur].next_item;
            i += 1;
        }
        return BAD_NODE_ID;
    }

    /// Returns the number of key-value pairs in a `Hash` node (`0` if not a hash).
    pub fn hashLen(id: usize): usize {
        if (id < _.nodes_len && _.nodes[id].kind == YamlKind.Hash) {
            return _.nodes[id].child_count;
        }
        return 0;
    }

    /// Looks up a string key in a `Hash` node (`doc["key"]` equivalent).
    pub fn hashGet(id: usize, key: string): usize {
        if (id >= _.nodes_len || _.nodes[id].kind != YamlKind.Hash) {
            return BAD_NODE_ID;
        }
        let cur = _.nodes[id].first_child;
        while (cur != 0) {
            const kid = _.hash_entries[cur].key_id;
            if (kid < _.nodes_len && _.nodes[kid].kind == YamlKind.String) {
                if (bytesEq(_.arena.getSpan(_.nodes[kid].str_span), key)) {
                    return _.hash_entries[cur].val_id;
                }
            }
            cur = _.hash_entries[cur].next_entry;
        }
        return BAD_NODE_ID;
    }

    /// Returns the key node ID at position `idx` in a `Hash` node.
    pub fn hashKeyAt(id: usize, idx: usize): usize {
        if (id >= _.nodes_len || _.nodes[id].kind != YamlKind.Hash) {
            return BAD_NODE_ID;
        }
        let cur = _.nodes[id].first_child;
        let i: usize = 0;
        while (cur != 0) {
            if (i == idx) {
                return _.hash_entries[cur].key_id;
            }
            cur = _.hash_entries[cur].next_entry;
            i += 1;
        }
        return BAD_NODE_ID;
    }

    /// Returns the value node ID at position `idx` in a `Hash` node.
    pub fn hashValAt(id: usize, idx: usize): usize {
        if (id >= _.nodes_len || _.nodes[id].kind != YamlKind.Hash) {
            return BAD_NODE_ID;
        }
        let cur = _.nodes[id].first_child;
        let i: usize = 0;
        while (cur != 0) {
            if (i == idx) {
                return _.hash_entries[cur].val_id;
            }
            cur = _.hash_entries[cur].next_entry;
            i += 1;
        }
        return BAD_NODE_ID;
    }

    /// Compares two scalar/collection nodes for equality.
    pub fn nodesEqual(a: usize, b: usize): bool {
        if (a == b) {
            return true;
        }
        if (a >= _.nodes_len || b >= _.nodes_len) {
            return false;
        }
        const na = _.nodes[a];
        const nb = _.nodes[b];
        if (na.kind != nb.kind) {
            return false;
        }
        return match (na.kind) {
            YamlKind.BadValue => true,
            YamlKind.Null => true,
            YamlKind.Boolean => na.bool_val == nb.bool_val,
            YamlKind.Integer => na.int_val == nb.int_val,
            YamlKind.Real => bytesEq(_.arena.getSpan(na.str_span), _.arena.getSpan(nb.str_span)),
            YamlKind.String => bytesEq(_.arena.getSpan(na.str_span), _.arena.getSpan(nb.str_span)),
            YamlKind.Alias => na.alias_id == nb.alias_id,
            YamlKind.Array => na.child_count == nb.child_count && na.first_child == nb.first_child,
            YamlKind.Hash => na.child_count == nb.child_count && na.first_child == nb.first_child,
        };
    }

    /// Navigates a dot-separated path (e.g. `"server.http.port"`) from document 0 root.
    pub fn getPath(path: string): usize {
        if (_.docs_len == 0) {
            return BAD_NODE_ID;
        }
        return _.getPathFrom(_.docs[0], path);
    }

    /// Navigates a dot-separated path starting from `root_id`.
    pub fn getPathFrom(root_id: usize, path: string): usize {
        let cur = root_id;
        let seg_start: usize = 0;
        let i: usize = 0;
        while (i <= path.len) {
            if (i == path.len || path[i] == '.') {
                if (i > seg_start) {
                    const seg = path[seg_start..i];
                    if (cur >= _.nodes_len || _.nodes[cur].kind != YamlKind.Hash) {
                        return BAD_NODE_ID;
                    }
                    let found: usize = BAD_NODE_ID;
                    let entry = _.nodes[cur].first_child;
                    while (entry != 0) {
                        const kid = _.hash_entries[entry].key_id;
                        if (kid < _.nodes_len && _.nodes[kid].kind == YamlKind.String) {
                            if (bytesEq(_.arena.getSpan(_.nodes[kid].str_span), seg)) {
                                found = _.hash_entries[entry].val_id;
                                break;
                            }
                        }
                        entry = _.hash_entries[entry].next_entry;
                    }
                    if (found == BAD_NODE_ID) {
                        return BAD_NODE_ID;
                    }
                    cur = found;
                }
                seg_start = i + 1;
            }
            i += 1;
        }
        return cur;
    }

    /// Resolves a scalar string with optional YAML style & tag into a `YamlNode` (`Yaml::from_str` + Core Schema).
    pub fn makeScalarNode(*_, text: []const u8, style: TScalarStyle, tag_present: bool, tag_suffix: []const u8): usize {
        // Explicit `!!str` or quoted/block scalars always become `YamlKind.String`
        if (style != TScalarStyle.Plain) {
            const sp = _.internStr(text);
            return _.allocNode(YamlNode.stringNode(sp));
        }

        if (tag_present) {
            if (bytesEq(tag_suffix, "str")) {
                const sp = _.internStr(text);
                return _.allocNode(YamlNode.stringNode(sp));
            }
            if (bytesEq(tag_suffix, "null")) {
                return _.allocNode(YamlNode.nullNode());
            }
            if (bytesEq(tag_suffix, "bool")) {
                const b = parseBoolScalar(text);
                if (bv := b) {
                    return _.allocNode(YamlNode.boolNode(bv));
                }
                return _.allocNode(YamlNode.badValue());
            }
            if (bytesEq(tag_suffix, "int")) {
                const ir = parseIntScalar(text);
                if (ir.ok) {
                    return _.allocNode(YamlNode.intNode(ir.value));
                }
                return _.allocNode(YamlNode.badValue());
            }
            if (bytesEq(tag_suffix, "float")) {
                const fr = parseFloatScalar(text);
                if (fr.ok) {
                    const sp = _.internStr(text);
                    return _.allocNode(YamlNode.realNode(sp, fr.value));
                }
                return _.allocNode(YamlNode.badValue());
            }
        }

        // YAML 1.2 Core Schema implicit typing for plain scalars
        if (isNullScalar(text)) {
            return _.allocNode(YamlNode.nullNode());
        }
        const b_opt = parseBoolScalar(text);
        if (bv := b_opt) {
            return _.allocNode(YamlNode.boolNode(bv));
        }
        const ir = parseIntScalar(text);
        if (ir.ok) {
            return _.allocNode(YamlNode.intNode(ir.value));
        }
        const fr = parseFloatScalar(text);
        if (fr.ok) {
            const sp = _.internStr(text);
            return _.allocNode(YamlNode.realNode(sp, fr.value));
        }
        const sp = _.internStr(text);
        return _.allocNode(YamlNode.stringNode(sp));
    }
}

/// Result returned by `YamlLoader.loadFromStr` / `YamlLoader.loadFromSlice`.
pub struct YamlLoadResult {
    pub ok: bool,
    pub doc: YamlDoc,
    pub err: LoadError,

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Stack entry used by `YamlLoader` while assembling nested collections.
struct LoaderFrame {
    pub node_id: usize,
    pub anchor_id: usize,
    pub has_pending_key: bool,
    pub pending_key_id: usize,

    pub static fn new(node_id: usize, anchor_id: usize): LoaderFrame {
        return LoaderFrame {
            node_id: node_id,
            anchor_id: anchor_id,
            has_pending_key: false,
            pending_key_id: 0,
        };
    }
}

/// Anchor-to-node mapping inside `YamlLoader`.
struct LoaderAnchor {
    pub anchor_id: usize,
    pub node_id: usize,

    pub static fn empty(): LoaderAnchor {
        return LoaderAnchor { anchor_id: 0, node_id: 0 };
    }
}

/// Main YAML loader (`yaml_rust2::YamlLoader`).
///
/// Consumes events from `Parser` and builds one or more YAML documents inside a `YamlDoc`.
pub struct YamlLoader {
    pub doc: YamlDoc,
    pub stack: [MAX_LOADER_DEPTH]LoaderFrame,
    pub stack_len: usize,
    pub anchors: [MAX_LOADER_ANCHORS]LoaderAnchor,
    pub anchors_len: usize,
    pub load_err: LoadError,

    pub static fn new(): YamlLoader {
        return YamlLoader {
            doc: YamlDoc.new(),
            stack: [LoaderFrame.new(0, 0); MAX_LOADER_DEPTH],
            stack_len: 0,
            anchors: [LoaderAnchor.empty(); MAX_LOADER_ANCHORS],
            anchors_len: 0,
            load_err: LoadError.none(),
        };
    }

    /// Loads all YAML documents from a string (`YamlLoader::load_from_str`).
    pub static fn loadFromStr(source: string): YamlLoadResult {
        return YamlLoader.loadFromSlice(source);
    }

    /// Loads all YAML documents from a UTF-8 byte slice.
    pub static fn loadFromSlice(source: []const u8): YamlLoadResult {
        let parser = Parser.newFromSlice(source);
        let loader = YamlLoader.new();
        while (true) {
            const res = parser.nextEvent();
            if (!res.ok) {
                return YamlLoadResult {
                    ok: false,
                    doc: loader.doc,
                    err: LoadError.fromScan(res.err),
                };
            }
            if (res.done) {
                break;
            }
            const ev = res.marked.event;
            const text_slice = if (ev.kind == EventKind.Scalar) { parser.getText(ev.text) } else { source[0..0] };
            const tag_suffix = if (ev.tag.present) { parser.getText(ev.tag.suffix) } else { source[0..0] };
            loader.onEvent(ev, text_slice, tag_suffix);
            if (loader.load_err.isActive()) {
                return YamlLoadResult {
                    ok: false,
                    doc: loader.doc,
                    err: loader.load_err,
                };
            }
            if (ev.kind == EventKind.StreamEnd) {
                break;
            }
        }
        return YamlLoadResult {
            ok: true,
            doc: loader.doc,
            err: LoadError.none(),
        };
    }

    fn recordAnchor(*_, aid: usize, node_id: usize) {
        if (aid == 0) {
            return;
        }
        let i: usize = 0;
        while (i < _.anchors_len) {
            if (_.anchors[i].anchor_id == aid) {
                _.anchors[i].node_id = node_id;
                return;
            }
            i += 1;
        }
        if (_.anchors_len < MAX_LOADER_ANCHORS) {
            _.anchors[_.anchors_len] = LoaderAnchor { anchor_id: aid, node_id: node_id };
            _.anchors_len += 1;
        }
    }

    fn findAnchor(aid: usize): usize {
        let i: usize = 0;
        while (i < _.anchors_len) {
            if (_.anchors[i].anchor_id == aid) {
                return _.anchors[i].node_id;
            }
            i += 1;
        }
        return BAD_NODE_ID;
    }

    fn insertNewNode(*_, node_id: usize, aid: usize) {
        if (aid > 0) {
            _.recordAnchor(aid, node_id);
        }
        if (_.stack_len == 0) {
            if (_.stack_len < MAX_LOADER_DEPTH) {
                _.stack[0] = LoaderFrame.new(node_id, aid);
                _.stack_len = 1;
            }
            return;
        }
        const top_idx = _.stack_len - 1;
        const parent_id = _.stack[top_idx].node_id;
        const parent_kind = _.doc.nodeKind(parent_id);
        if (parent_kind == YamlKind.Array) {
            _.doc.arrayPush(parent_id, node_id);
        } else if (parent_kind == YamlKind.Hash) {
            if (!_.stack[top_idx].has_pending_key) {
                _.stack[top_idx].has_pending_key = true;
                _.stack[top_idx].pending_key_id = node_id;
            } else {
                const kid = _.stack[top_idx].pending_key_id;
                _.stack[top_idx].has_pending_key = false;
                _.stack[top_idx].pending_key_id = 0;
                _.doc.hashInsert(parent_id, kid, node_id);
            }
        }
    }

    fn onEvent(*_, ev: YamlEvent, text_slice: []const u8, tag_suffix: []const u8) {
        if (ev.kind == EventKind.StreamStart || ev.kind == EventKind.StreamEnd || ev.kind == EventKind.DocumentStart || ev.kind == EventKind.Nothing) {
            return;
        }
        if (ev.kind == EventKind.DocumentEnd) {
            if (_.docsCapacityOk()) {
                if (_.stack_len == 0) {
                    const bad = _.doc.allocNode(YamlNode.badValue());
                    _.doc.docs[_.doc.docs_len] = bad;
                    _.doc.docs_len += 1;
                } else {
                    _.doc.docs[_.doc.docs_len] = _.stack[0].node_id;
                    _.doc.docs_len += 1;
                }
            }
            _.stack_len = 0;
            _.anchors_len = 0;
            return;
        }
        if (ev.kind == EventKind.SequenceStart) {
            const arr_id = _.doc.allocNode(YamlNode.arrayNode());
            if (arr_id == 0) {
                _.load_err = LoadError.overflow("YAML node arena overflow");
                return;
            }
            if (_.stack_len >= MAX_LOADER_DEPTH) {
                _.load_err = LoadError.overflow("YAML nesting depth exceeded");
                return;
            }
            _.stack[_.stack_len] = LoaderFrame.new(arr_id, ev.anchor_id);
            _.stack_len += 1;
            return;
        }
        if (ev.kind == EventKind.SequenceEnd) {
            if (_.stack_len > 0) {
                _.stack_len -= 1;
                const finished = _.stack[_.stack_len];
                _.insertNewNode(finished.node_id, finished.anchor_id);
            }
            return;
        }
        if (ev.kind == EventKind.MappingStart) {
            const hash_id = _.doc.allocNode(YamlNode.hashNode());
            if (hash_id == 0) {
                _.load_err = LoadError.overflow("YAML node arena overflow");
                return;
            }
            if (_.stack_len >= MAX_LOADER_DEPTH) {
                _.load_err = LoadError.overflow("YAML nesting depth exceeded");
                return;
            }
            _.stack[_.stack_len] = LoaderFrame.new(hash_id, ev.anchor_id);
            _.stack_len += 1;
            return;
        }
        if (ev.kind == EventKind.MappingEnd) {
            if (_.stack_len > 0) {
                _.stack_len -= 1;
                const finished = _.stack[_.stack_len];
                _.insertNewNode(finished.node_id, finished.anchor_id);
            }
            return;
        }
        if (ev.kind == EventKind.Scalar) {
            const nid = _.doc.makeScalarNode(text_slice, ev.style, ev.tag.present, tag_suffix);
            if (nid == 0) {
                _.load_err = LoadError.overflow("YAML node arena overflow");
                return;
            }
            _.insertNewNode(nid, ev.anchor_id);
            return;
        }
        if (ev.kind == EventKind.Alias) {
            const target = _.findAnchor(ev.anchor_id);
            let nid: usize = BAD_NODE_ID;
            if (target != BAD_NODE_ID) {
                nid = _.doc.cloneNode(target);
            } else {
                nid = _.doc.allocNode(YamlNode.badValue());
            }
            _.insertNewNode(nid, 0);
            return;
        }
    }

    fn docsCapacityOk(): bool {
        return _.doc.docs_len < MAX_YAML_DOCS;
    }
}

/// Iterator over elements of a `YamlKind.Array` node (`yaml_rust2::yaml::YamlIter`).
pub struct YamlIter {
    pub cur_item: usize,

    pub static fn fromArray(doc: YamlDoc, arr_id: usize): YamlIter {
        if (arr_id < doc.nodes_len && doc.nodes[arr_id].kind == YamlKind.Array) {
            return YamlIter { cur_item: doc.nodes[arr_id].first_child };
        }
        return YamlIter { cur_item: 0 };
    }

    pub fn hasNext(): bool {
        return _.cur_item != 0;
    }

    pub fn nextNodeId(*_, doc: YamlDoc): usize {
        if (_.cur_item == 0) {
            return BAD_NODE_ID;
        }
        const nid = doc.array_items[_.cur_item].node_id;
        _.cur_item = doc.array_items[_.cur_item].next_item;
        return nid;
    }
}
