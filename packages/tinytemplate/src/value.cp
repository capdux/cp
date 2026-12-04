// Source: crates.io/tinytemplate (https://github.com/bheisler/TinyTemplate)
// Zero-allocation structured context value model (`serde_json::Value` parity)
// and built-in value formatters (`escape`, `format`, `format_unescaped`).

import { bytesEq } from "cap:bin";
import { toUpper, toLower, trim } from "cap:ascii";
import { writeStr, writeI64, writeU64 } from "cap:fmt";
import {
    TinyError,
    TinyErrorKind,
    makeFormatError,
    unprintableError,
} from "./error.cp";

/// Maximum number of `TinyValue` nodes stored in a `ValueStore` arena.
pub const MAX_VALUE_NODES: usize = 256;
/// Maximum number of object key-value entries stored in a `ValueStore` arena.
pub const MAX_OBJECT_ENTRIES: usize = 256;
/// Maximum number of array element slots stored in a `ValueStore` arena.
pub const MAX_ARRAY_ITEMS: usize = 256;

/// Handle indexing a `TinyValue` node inside a `ValueStore`.
pub const VALUE_NULL_ID: usize = 0;

/// Discriminant for JSON-like template context values.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TinyValueKind {
    /// Null value (falsy, formats to empty string).
    Null,
    /// Boolean value (`true` / `false`).
    Bool,
    /// Signed 64-bit integer value.
    Int,
    /// IEEE-754 64-bit floating-point value.
    Float,
    /// Borrowed UTF-8 string slice.
    String,
    /// Ordered array of child `TinyValue` node IDs.
    Array,
    /// Key-value map of child `TinyValue` node IDs.
    Object,
}

/// A single structured value node in a `ValueStore`.
@[Copy, Clone, Debug]
pub struct TinyValue {
    /// Value variant.
    pub kind: TinyValueKind = TinyValueKind.Null,
    /// Boolean payload when `kind == TinyValueKind.Bool`.
    pub bool_val: bool = false,
    /// Integer payload when `kind == TinyValueKind.Int`.
    pub int_val: i64 = 0,
    /// Float payload when `kind == TinyValueKind.Float`.
    pub float_val: f64 = 0.0,
    /// String slice payload when `kind == TinyValueKind.String`.
    pub str_val: []const u8 = "",
    /// Start index in `ValueStore.array_items` or `ValueStore.object_entries`.
    pub children_start: usize = 0,
    /// Number of child elements/entries.
    pub children_len: usize = 0,
}

/// A key-value property entry belonging to a `TinyValueKind.Object` node.
@[Copy, Clone, Debug, Default]
pub struct ObjectEntry {
    /// Owner object node ID.
    pub owner_id: usize = 0,
    /// Property key name.
    pub key: []const u8 = "",
    /// Child `TinyValue` node ID.
    pub value_id: usize = 0,
}

/// An ordered array element slot belonging to a `TinyValueKind.Array` node.
@[Copy, Clone, Debug, Default]
pub struct ArrayItem {
    /// Owner array node ID.
    pub owner_id: usize = 0,
    /// Child `TinyValue` node ID.
    pub value_id: usize = 0,
}

/// Stack-resident arena holding a tree of `TinyValue` objects, arrays, and scalars
/// with zero heap allocations.
@[Copy, Clone, Debug]
pub struct ValueStore {
    /// Pool of value nodes; index 0 is always a canonical `Null` node.
    pub nodes: [256]TinyValue = undefined,
    /// Number of allocated nodes (always >= 1 after `init`).
    pub node_count: usize = 0,
    /// Pool of object key-value entries.
    pub entries: [256]ObjectEntry = undefined,
    /// Number of allocated object entries.
    pub entry_count: usize = 0,
    /// Pool of array element entries.
    pub array_items: [256]ArrayItem = undefined,
    /// Number of allocated array items.
    pub array_item_count: usize = 0,

    /// Initializes a new `ValueStore` with node 0 pre-populated as `Null`.
    pub static fn init(): ValueStore {
        let store = ValueStore{
            nodes: undefined,
            node_count: 1,
            entries: undefined,
            entry_count: 0,
            array_items: undefined,
            array_item_count: 0,
        };
        store.nodes[0] = TinyValue{
            kind: TinyValueKind.Null,
            bool_val: false,
            int_val: 0,
            float_val: 0.0,
            str_val: "",
            children_start: 0,
            children_len: 0,
        };
        return store;
    }

    /// Resets the arena while preserving canonical `Null` at node 0.
    pub fn clear(*_) {
        _.node_count = 1;
        _.entry_count = 0;
        _.array_item_count = 0;
    }

    /// Allocates a `Null` value node and returns its ID (always `VALUE_NULL_ID`).
    pub fn addNull(*_): usize {
        return VALUE_NULL_ID;
    }

    /// Allocates a `Bool` value node and returns its ID, or `null` if full.
    pub fn addBool(*_, val: bool): usize? {
        if (_.node_count >= MAX_VALUE_NODES) {
            return null;
        }
        const id = _.node_count;
        _.nodes[id] = TinyValue{
            kind: TinyValueKind.Bool,
            bool_val: val,
            int_val: 0,
            float_val: 0.0,
            str_val: "",
            children_start: 0,
            children_len: 0,
        };
        _.node_count += 1;
        return id;
    }

    /// Allocates an `Int` value node and returns its ID, or `null` if full.
    pub fn addInt(*_, val: i64): usize? {
        if (_.node_count >= MAX_VALUE_NODES) {
            return null;
        }
        const id = _.node_count;
        _.nodes[id] = TinyValue{
            kind: TinyValueKind.Int,
            bool_val: false,
            int_val: val,
            float_val: 0.0,
            str_val: "",
            children_start: 0,
            children_len: 0,
        };
        _.node_count += 1;
        return id;
    }

    /// Allocates a `Float` value node and returns its ID, or `null` if full.
    pub fn addFloat(*_, val: f64): usize? {
        if (_.node_count >= MAX_VALUE_NODES) {
            return null;
        }
        const id = _.node_count;
        _.nodes[id] = TinyValue{
            kind: TinyValueKind.Float,
            bool_val: false,
            int_val: 0,
            float_val: val,
            str_val: "",
            children_start: 0,
            children_len: 0,
        };
        _.node_count += 1;
        return id;
    }

    /// Allocates a `String` value node and returns its ID, or `null` if full.
    pub fn addString(*_, val: []const u8): usize? {
        if (_.node_count >= MAX_VALUE_NODES) {
            return null;
        }
        const id = _.node_count;
        _.nodes[id] = TinyValue{
            kind: TinyValueKind.String,
            bool_val: false,
            int_val: 0,
            float_val: 0.0,
            str_val: val,
            children_start: 0,
            children_len: 0,
        };
        _.node_count += 1;
        return id;
    }

    /// Allocates an empty `Object` value node and returns its ID, or `null` if full.
    pub fn addObject(*_): usize? {
        if (_.node_count >= MAX_VALUE_NODES) {
            return null;
        }
        const id = _.node_count;
        _.nodes[id] = TinyValue{
            kind: TinyValueKind.Object,
            bool_val: false,
            int_val: 0,
            float_val: 0.0,
            str_val: "",
            children_start: 0,
            children_len: 0,
        };
        _.node_count += 1;
        return id;
    }

    /// Allocates an empty `Array` value node and returns its ID, or `null` if full.
    pub fn addArray(*_): usize? {
        if (_.node_count >= MAX_VALUE_NODES) {
            return null;
        }
        const id = _.node_count;
        _.nodes[id] = TinyValue{
            kind: TinyValueKind.Array,
            bool_val: false,
            int_val: 0,
            float_val: 0.0,
            str_val: "",
            children_start: 0,
            children_len: 0,
        };
        _.node_count += 1;
        return id;
    }

    /// Sets or updates a named property `key` on object node `obj_id`.
    pub fn setObjectField(*_, obj_id: usize, key: []const u8, value_id: usize): bool {
        if (obj_id >= _.node_count || _.nodes[obj_id].kind != TinyValueKind.Object) {
            return false;
        }
        let i: usize = 0;
        while (i < _.entry_count) : (i += 1) {
            if (_.entries[i].owner_id == obj_id && bytesEq(_.entries[i].key, key)) {
                _.entries[i].value_id = value_id;
                return true;
            }
        }
        if (_.entry_count >= MAX_OBJECT_ENTRIES) {
            return false;
        }
        _.entries[_.entry_count] = ObjectEntry{
            owner_id: obj_id,
            key: key,
            value_id: value_id,
        };
        _.entry_count += 1;
        _.nodes[obj_id].children_len += 1;
        return true;
    }

    /// Appends a child value node `value_id` to array node `arr_id`.
    pub fn pushArrayItem(*_, arr_id: usize, value_id: usize): bool {
        if (arr_id >= _.node_count || _.nodes[arr_id].kind != TinyValueKind.Array) {
            return false;
        }
        if (_.array_item_count >= MAX_ARRAY_ITEMS) {
            return false;
        }
        _.array_items[_.array_item_count] = ArrayItem{
            owner_id: arr_id,
            value_id: value_id,
        };
        _.array_item_count += 1;
        _.nodes[arr_id].children_len += 1;
        return true;
    }

    /// Returns the `TinyValue` at `id`, or a canonical `Null` if out of bounds.
    pub fn getNode(id: usize): TinyValue {
        if (id >= _.node_count) {
            return _.nodes[0];
        }
        return _.nodes[id];
    }

    /// Looks up a named field on an object node `obj_id`.
    pub fn getField(obj_id: usize, key: []const u8): usize? {
        if (obj_id >= _.node_count || _.nodes[obj_id].kind != TinyValueKind.Object) {
            return null;
        }
        let i: usize = 0;
        while (i < _.entry_count) : (i += 1) {
            if (_.entries[i].owner_id == obj_id && bytesEq(_.entries[i].key, key)) {
                return _.entries[i].value_id;
            }
        }
        return null;
    }

    /// Returns the number of items in array node `arr_id` (0 if not an array).
    pub fn arrayLen(arr_id: usize): usize {
        if (arr_id >= _.node_count || _.nodes[arr_id].kind != TinyValueKind.Array) {
            return 0;
        }
        return _.nodes[arr_id].children_len;
    }

    /// Looks up the `idx`-th element of array node `arr_id`.
    pub fn getArrayIndex(arr_id: usize, idx: usize): usize? {
        if (arr_id >= _.node_count || _.nodes[arr_id].kind != TinyValueKind.Array) {
            return null;
        }
        let seen: usize = 0;
        let i: usize = 0;
        while (i < _.array_item_count) : (i += 1) {
            if (_.array_items[i].owner_id == arr_id) {
                if (seen == idx) {
                    return _.array_items[i].value_id;
                }
                seen += 1;
            }
        }
        return null;
    }

    /// Evaluates TinyTemplate truthiness rules for value node `id`:
    /// - `Null` -> `false`
    /// - `Bool(b)` -> `b`
    /// - `Int(n)` -> `n != 0`
    /// - `Float(f)` -> `f != 0.0`
    /// - `String(s)` -> `s.len > 0`
    /// - `Array(a)` -> `a.len > 0`
    /// - `Object(_)` -> `true`
    pub fn isTruthy(id: usize): bool {
        const v = _.getNode(id);
        if (v.kind == TinyValueKind.Null) return false;
        if (v.kind == TinyValueKind.Bool) return v.bool_val;
        if (v.kind == TinyValueKind.Int) return v.int_val != (0 as i64);
        if (v.kind == TinyValueKind.Float) return v.float_val != 0.0;
        if (v.kind == TinyValueKind.String) return v.str_val.len > 0;
        if (v.kind == TinyValueKind.Array) return v.children_len > 0;
        return true;
    }
}

/// Output writer buffer used by TinyTemplate rendering and formatters.
@[Copy, Clone, Debug]
pub struct OutputWriter {
    /// Destination byte buffer.
    pub buf: []u8,
    /// Current write cursor.
    pub pos: usize = 0,

    /// Creates an `OutputWriter` over `buf`.
    pub static fn init(buf: []u8): OutputWriter {
        return OutputWriter{ buf: buf, pos: 0 };
    }

    /// Appends raw bytes `data` to the output buffer.
    pub fn pushStr(*_, data: []const u8): bool {
        if (data.len > _.buf.len - _.pos) {
            return false;
        }
        _.pos = writeStr(data, _.buf, _.pos);
        return true;
    }

    /// Appends a single byte `ch` to the output buffer.
    pub fn pushByte(*_, ch: u8): bool {
        if (_.pos >= _.buf.len) {
            return false;
        }
        _.buf[_.pos] = ch;
        _.pos += 1;
        return true;
    }

    /// Appends an unsigned `usize` formatted in decimal.
    pub fn pushUsize(*_, n: usize): bool {
        let tmp: [32]u8 = undefined;
        const len = writeU64(n as u64, tmp[0..32], 0);
        return _.pushStr(tmp[0..len]);
    }

    /// Appends a signed `i64` formatted in decimal.
    pub fn pushI64(*_, n: i64): bool {
        let tmp: [32]u8 = undefined;
        const len = writeI64(n, tmp[0..32], 0);
        return _.pushStr(tmp[0..len]);
    }

    /// Returns the written slice `buf[0..pos]`.
    pub fn asSlice(): []const u8 {
        return _.buf[0.._.pos];
    }
}

/// Appends `value` to `output`, performing HTML-escaping (`<`, `>`, `&`, `'`, `"`).
/// Mirrors `tinytemplate::escape` (rustdoc fast-path chunked copy algorithm).
pub fn escape(value: []const u8, output: *OutputWriter): bool {
    let last_emitted: usize = 0;
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const ch = value[i];
        if (ch == ('<' as u8)
            || ch == ('>' as u8)
            || ch == ('&' as u8)
            || ch == ('\'' as u8)
            || ch == ('"' as u8))
        {
            if (i > last_emitted) {
                if (!output.pushStr(value[last_emitted..i])) {
                    return false;
                }
            }
            let esc: []const u8 = "&amp;";
            if (ch == ('>' as u8)) {
                esc = "&gt;";
            } else if (ch == ('<' as u8)) {
                esc = "&lt;";
            } else if (ch == ('&' as u8)) {
                esc = "&amp;";
            } else if (ch == ('\'' as u8)) {
                esc = "&#39;";
            } else {
                esc = "&quot;";
            }
            if (!output.pushStr(esc)) {
                return false;
            }
            last_emitted = i + 1;
        }
    }
    if (last_emitted < value.len) {
        if (!output.pushStr(value[last_emitted..value.len])) {
            return false;
        }
    }
    return true;
}

/// Formats an `f64` value into `output` (integer part + up to 6 fractional digits without trailing zeros).
fn writeFloatValue(val: f64, output: *OutputWriter): bool {
    let x = val;
    if (x < 0.0) {
        if (!output.pushByte('-' as u8)) {
            return false;
        }
        x = -x;
    }
    const int_part = x as i64;
    if (!output.pushI64(int_part)) {
        return false;
    }
    const frac = x - (int_part as f64);
    const scaled = ((frac * 1000000.0) + 0.5) as i64;
    if (scaled == (0 as i64)) {
        return true;
    }
    if (!output.pushByte('.' as u8)) {
        return false;
    }
    let digits: [6]u8 = undefined;
    let rem = scaled;
    let d: usize = 6;
    while (d > 0) {
        d -= 1;
        digits[d] = ((rem % (10 as i64)) as u8) + ('0' as u8);
        rem = rem / (10 as i64);
    }
    let end: usize = 6;
    while (end > 1 && digits[end - 1] == ('0' as u8)) {
        end -= 1;
    }
    return output.pushStr(digits[0..end]);
}

/// Default TinyTemplate value formatter (`tinytemplate::format` parity):
/// - `Null` -> empty string
/// - `Bool` -> `"true"` / `"false"`
/// - `Int` / `Float` -> decimal representation
/// - `String` -> HTML-escaped string
/// - `Array` / `Object` -> `unprintableError()`
pub fn formatValue(val: TinyValue, output: *OutputWriter): TinyError {
    if (val.kind == TinyValueKind.Null) {
        return TinyError{};
    }
    if (val.kind == TinyValueKind.Bool) {
        const s: []const u8 = if (val.bool_val) "true" else "false";
        if (!output.pushStr(s)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    if (val.kind == TinyValueKind.Int) {
        if (!output.pushI64(val.int_val)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    if (val.kind == TinyValueKind.Float) {
        if (!writeFloatValue(val.float_val, output)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    if (val.kind == TinyValueKind.String) {
        if (!escape(val.str_val, output)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    return unprintableError();
}

/// Unescaped TinyTemplate value formatter (`tinytemplate::format_unescaped` parity).
/// Identical to `formatValue` except strings are written verbatim without HTML escaping.
pub fn formatValueUnescaped(val: TinyValue, output: *OutputWriter): TinyError {
    if (val.kind == TinyValueKind.Null) {
        return TinyError{};
    }
    if (val.kind == TinyValueKind.Bool) {
        const s: []const u8 = if (val.bool_val) "true" else "false";
        if (!output.pushStr(s)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    if (val.kind == TinyValueKind.Int) {
        if (!output.pushI64(val.int_val)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    if (val.kind == TinyValueKind.Float) {
        if (!writeFloatValue(val.float_val, output)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    if (val.kind == TinyValueKind.String) {
        if (!output.pushStr(val.str_val)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
    return unprintableError();
}

/// Built-in formatter kinds selectable in `TinyTemplate` without dynamic closure allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BuiltinFormatterKind {
    /// Default HTML-escaped formatter (`formatValue`).
    Escaped,
    /// Unescaped verbatim formatter (`formatValueUnescaped`).
    Unescaped,
    /// ASCII uppercase string formatter.
    Upper,
    /// ASCII lowercase string formatter.
    Lower,
    /// Leading/trailing whitespace trim formatter.
    Trim,
    /// String/array length formatter.
    Len,
}

/// Trait representing a value formatter (`tinytemplate::ValueFormatter` parity).
pub trait ValueFormatterTrait {
    /// Formats `val` into `output`, returning `TinyError{}` (`kind == None`) on success.
    pub fn applyFormat(val: TinyValue, output: *OutputWriter): TinyError;
}

/// Concrete formatter dispatcher implementing `ValueFormatterTrait`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct BuiltinFormatter {
    /// Selected built-in formatting strategy.
    pub kind: BuiltinFormatterKind = BuiltinFormatterKind.Escaped,
}

impl ValueFormatterTrait for BuiltinFormatter {
    pub fn applyFormat(val: TinyValue, output: *OutputWriter): TinyError {
        if (_.kind == BuiltinFormatterKind.Escaped) {
            return formatValue(val, output);
        }
        if (_.kind == BuiltinFormatterKind.Unescaped) {
            return formatValueUnescaped(val, output);
        }
        if (_.kind == BuiltinFormatterKind.Len) {
            let n: usize = 0;
            if (val.kind == TinyValueKind.String) {
                n = val.str_val.len;
            } else if (val.kind == TinyValueKind.Array || val.kind == TinyValueKind.Object) {
                n = val.children_len;
            }
            if (!output.pushUsize(n)) {
                return makeFormatError("Output buffer too small");
            }
            return TinyError{};
        }
        if (val.kind != TinyValueKind.String) {
            return formatValue(val, output);
        }
        if (_.kind == BuiltinFormatterKind.Trim) {
            if (!escape(trim(val.str_val), output)) {
                return makeFormatError("Output buffer too small");
            }
            return TinyError{};
        }
        let tmp: [2048]u8 = undefined;
        if (val.str_val.len > 2048) {
            return makeFormatError("Formatter scratch buffer too small");
        }
        if (_.kind == BuiltinFormatterKind.Upper) {
            const n = toUpper(val.str_val, tmp[0..2048]);
            if (!escape(tmp[0..n], output)) {
                return makeFormatError("Output buffer too small");
            }
            return TinyError{};
        }
        const n = toLower(val.str_val, tmp[0..2048]);
        if (!escape(tmp[0..n], output)) {
            return makeFormatError("Output buffer too small");
        }
        return TinyError{};
    }
}
