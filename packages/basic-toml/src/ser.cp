// Pure-CP TOML v0.5.0 serializer, ported 1:1 from `basic-toml/src/ser.rs`.
// Emits scalar key-value pairs before sub-tables, quotes non-bare keys, escapes
// basic strings, formats integers/floats/booleans/arrays/inline tables, and
// emits `[table]` and `[[array.of.tables]]` headers.

import { SerErrorKind, TomlError } from "./error.cp";
import { isValidBareKey } from "./tokens.cp";
import { TomlValueKind, TomlDoc, INVALID_NODE } from "./value.cp";

pub const MAX_SER_BUF: usize = 8192;

/// Result of serializing a `TomlDoc` to TOML text.
pub struct SerializeResult {
    pub buf: [8192]u8;
    pub len: usize;
    pub err: TomlError;

    pub static fn init(): SerializeResult {
        return SerializeResult {
            buf: [0; 8192],
            len: 0,
            err: TomlError.none(),
        };
    }

    pub static fn fail(err: TomlError): SerializeResult {
        return SerializeResult {
            buf: [0; 8192],
            len: 0,
            err: err,
        };
    }

    pub fn isOk(): bool {
        return !_.err.isErr();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }

    pub fn asSlice(): []const u8 {
        return _.buf[0.._.len];
    }
}

/// Internal path prefix stack for `[a.b.c]` section headers.
struct HeaderPrefix {
    buf: [512]u8;
    len: usize;

    static fn empty(): HeaderPrefix {
        return HeaderPrefix { buf: [0; 512], len: 0 };
    }

    fn asSlice(): []const u8 {
        return _.buf[0.._.len];
    }
}

/// TOML serializer writing into an 8KB fixed output buffer (mirrors `basic_toml::ser::Serializer`).
pub struct Serializer {
    pub out: SerializeResult;

    pub static fn init(): Serializer {
        return Serializer { out: SerializeResult.init() };
    }

    fn pushByte(*_, b: u8): bool {
        if (_.out.len >= MAX_SER_BUF) {
            _.out.err = TomlError.fromSer(SerErrorKind.BufferOverflow, "output buffer overflow");
            return false;
        }
        _.out.buf[_.out.len] = b;
        _.out.len += 1;
        return true;
    }

    fn pushBytes(*_, s: []const u8): bool {
        if (_.out.len + s.len > MAX_SER_BUF) {
            _.out.err = TomlError.fromSer(SerErrorKind.BufferOverflow, "output buffer overflow");
            return false;
        }
        let i: usize = 0;
        while (i < s.len) {
            _.out.buf[_.out.len + i] = s[i];
            i += 1;
        }
        _.out.len += s.len;
        return true;
    }

    fn pushHexDigit(*_, nibble: u8): bool {
        let ch: u8 = '0' + nibble;
        if (nibble >= 10) {
            ch = 'A' + (nibble - 10);
        }
        return _.pushByte(ch);
    }

    /// Writes a TOML key (bare if `[A-Za-z0-9_-]+`, otherwise escaped basic string).
    pub fn writeKey(*_, key: []const u8): bool {
        if (isValidBareKey(key)) {
            return _.pushBytes(key);
        }
        return _.writeString(key);
    }

    /// Writes a TOML basic string `"..."` with standard escapes.
    pub fn writeString(*_, s: []const u8): bool {
        if (!_.pushByte('"')) { return false; }
        let i: usize = 0;
        while (i < s.len) {
            let b = s[i];
            if (b == 0x08) {
                if (!_.pushBytes("\\b")) { return false; }
            } else if (b == '\t') {
                if (!_.pushBytes("\\t")) { return false; }
            } else if (b == '\n') {
                if (!_.pushBytes("\\n")) { return false; }
            } else if (b == 0x0C) {
                if (!_.pushBytes("\\f")) { return false; }
            } else if (b == '\r') {
                if (!_.pushBytes("\\r")) { return false; }
            } else if (b == '"') {
                if (!_.pushBytes("\\\"")) { return false; }
            } else if (b == '\\') {
                if (!_.pushBytes("\\\\")) { return false; }
            } else if (b < 0x20 || b == 0x7F) {
                if (!_.pushBytes("\\u00")) { return false; }
                if (!_.pushHexDigit((b >> 4) & 0x0F)) { return false; }
                if (!_.pushHexDigit(b & 0x0F)) { return false; }
            } else {
                if (!_.pushByte(b)) { return false; }
            }
            i += 1;
        }
        return _.pushByte('"');
    }

    /// Writes a signed 64-bit integer in base 10.
    pub fn writeInt(*_, v: i64): bool {
        if (v == 0) {
            return _.pushByte('0');
        }
        let mag: u64 = 0;
        if (v < 0) {
            if (!_.pushByte('-')) { return false; }
            // Handle i64::MIN safely
            mag = (-(v + 1)) as u64 + 1;
        } else {
            mag = v as u64;
        }
        let digits: [24]u8 = [0; 24];
        let count: usize = 0;
        while (mag > 0) {
            digits[count] = ('0' as u8) + ((mag % 10) as u8);
            mag = mag / 10;
            count += 1;
        }
        while (count > 0) {
            count -= 1;
            if (!_.pushByte(digits[count])) { return false; }
        }
        return true;
    }

    /// Writes a 64-bit floating-point number (handling `inf`, `-inf`, `nan`, and decimal point).
    pub fn writeFloat(*_, v: f64): bool {
        if (v != v) {
            return _.pushBytes("nan");
        }
        let z: f64 = 0.0;
        let inf = 1.0 / z;
        if (v == inf) {
            return _.pushBytes("inf");
        }
        if (v == -inf) {
            return _.pushBytes("-inf");
        }
        let val = v;
        if (val < 0.0) {
            if (!_.pushByte('-')) { return false; }
            val = -val;
        }
        let int_part = val as i64;
        if (!_.writeInt(int_part)) { return false; }
        if (!_.pushByte('.')) { return false; }
        let frac = val - (int_part as f64);
        // Emit up to 6 fractional digits, trimming trailing zeros (keeping at least 1 digit)
        let fbuf: [8]u8 = [0; 8];
        let flen: usize = 0;
        let i: usize = 0;
        while (i < 6) {
            frac = frac * 10.0;
            let d = frac as i64;
            if (d < 0) { d = 0; }
            if (d > 9) { d = 9; }
            fbuf[flen] = ('0' as u8) + (d as u8);
            flen += 1;
            frac = frac - (d as f64);
            i += 1;
        }
        while (flen > 1 && fbuf[flen - 1] == '0') {
            flen -= 1;
        }
        return _.pushBytes(fbuf[0..flen]);
    }

    /// Writes a TOML boolean (`true` or `false`).
    pub fn writeBool(*_, v: bool): bool {
        if (v) {
            return _.pushBytes("true");
        }
        return _.pushBytes("false");
    }

    /// Writes an inline value (scalar, array, or inline table).
    pub fn writeValue(*_, doc: TomlDoc, node: i32): bool {
        if (node < 0 || (node as usize) >= doc.node_count) {
            _.out.err = TomlError.fromSer(SerErrorKind.UnsupportedNone, "invalid node index");
            return false;
        }
        let n = doc.nodes[node as usize];
        if (n.kind == TomlValueKind.String) {
            return _.writeString(doc.asString(node));
        }
        if (n.kind == TomlValueKind.Integer) {
            return _.writeInt(n.int_val);
        }
        if (n.kind == TomlValueKind.Float) {
            return _.writeFloat(n.float_val);
        }
        if (n.kind == TomlValueKind.Boolean) {
            return _.writeBool(n.bool_val);
        }
        if (n.kind == TomlValueKind.Array) {
            return _.writeArray(doc, node);
        }
        if (n.kind == TomlValueKind.Table) {
            return _.writeInlineTable(doc, node);
        }
        return false;
    }

    /// Writes an inline array `[v1, v2, ...]`.
    pub fn writeArray(*_, doc: TomlDoc, arr_node: i32): bool {
        if (!_.pushByte('[')) { return false; }
        let cur = doc.nodes[arr_node as usize].first_elem;
        let first = true;
        while (cur >= 0) {
            if (!first) {
                if (!_.pushBytes(", ")) { return false; }
            }
            let e = doc.elems[cur as usize];
            if (!_.writeValue(doc, e.val_node)) { return false; }
            first = false;
            cur = e.next_elem;
        }
        return _.pushByte(']');
    }

    /// Writes an inline table `{ k1 = v1, k2 = v2 }`.
    pub fn writeInlineTable(*_, doc: TomlDoc, tbl_node: i32): bool {
        if (!_.pushBytes("{ ")) { return false; }
        let cur = doc.nodes[tbl_node as usize].first_entry;
        let first = true;
        while (cur >= 0) {
            if (!first) {
                if (!_.pushBytes(", ")) { return false; }
            }
            let e = doc.entries[cur as usize];
            if (!_.writeKey(doc.entryKey(cur))) { return false; }
            if (!_.pushBytes(" = ")) { return false; }
            if (!_.writeValue(doc, e.val_node)) { return false; }
            first = false;
            cur = e.next_entry;
        }
        if (first) {
            // Trim space for empty inline table `{}`
            _.out.len -= 1;
            return _.pushByte('}');
        }
        return _.pushBytes(" }");
    }

    fn buildChildPrefix(prefix: HeaderPrefix, key: []const u8): HeaderPrefix {
        let next = HeaderPrefix.empty();
        let i: usize = 0;
        while (i < prefix.len && next.len < 512) {
            next.buf[next.len] = prefix.buf[i];
            next.len += 1;
            i += 1;
        }
        if (next.len > 0 && next.len < 512) {
            next.buf[next.len] = '.';
            next.len += 1;
        }
        if (isValidBareKey(key)) {
            let j: usize = 0;
            while (j < key.len && next.len < 512) {
                next.buf[next.len] = key[j];
                next.len += 1;
                j += 1;
            }
        } else {
            if (next.len < 512) { next.buf[next.len] = '"'; next.len += 1; }
            let j: usize = 0;
            while (j < key.len && next.len < 512) {
                next.buf[next.len] = key[j];
                next.len += 1;
                j += 1;
            }
            if (next.len < 512) { next.buf[next.len] = '"'; next.len += 1; }
        }
        return next;
    }

    fn isSectionEntry(doc: TomlDoc, val_node: i32): bool {
        if (val_node < 0 || (val_node as usize) >= doc.node_count) {
            return false;
        }
        let n = doc.nodes[val_node as usize];
        if (n.kind == TomlValueKind.Table && !n.is_inline) {
            return true;
        }
        if (n.kind == TomlValueKind.Array && n.is_array_of_tables) {
            return true;
        }
        return false;
    }

    /// Recursively serializes a TOML table node with section prefix `prefix`.
    pub fn writeTable(*_, doc: TomlDoc, tbl_node: i32, prefix: HeaderPrefix): bool {
        // Pass 1: emit all simple (non-section) key-value pairs first
        let cur = doc.nodes[tbl_node as usize].first_entry;
        while (cur >= 0) {
            let e = doc.entries[cur as usize];
            if (!_.isSectionEntry(doc, e.val_node)) {
                if (!_.writeKey(doc.entryKey(cur))) { return false; }
                if (!_.pushBytes(" = ")) { return false; }
                if (!_.writeValue(doc, e.val_node)) { return false; }
                if (!_.pushByte('\n')) { return false; }
            }
            cur = e.next_entry;
        }

        // Pass 2: emit sub-tables and arrays of tables
        cur = doc.nodes[tbl_node as usize].first_entry;
        while (cur >= 0) {
            let e = doc.entries[cur as usize];
            if (_.isSectionEntry(doc, e.val_node)) {
                let child_prefix = _.buildChildPrefix(prefix, doc.entryKey(cur));
                let vn = doc.nodes[e.val_node as usize];
                if (vn.kind == TomlValueKind.Table) {
                    if (_.out.len > 0) {
                        if (!_.pushByte('\n')) { return false; }
                    }
                    if (!_.pushByte('[')) { return false; }
                    if (!_.pushBytes(child_prefix.asSlice())) { return false; }
                    if (!_.pushBytes("]\n")) { return false; }
                    if (!_.writeTable(doc, e.val_node, child_prefix)) { return false; }
                } else if (vn.kind == TomlValueKind.Array && vn.is_array_of_tables) {
                    let aelem = vn.first_elem;
                    while (aelem >= 0) {
                        if (_.out.len > 0) {
                            if (!_.pushByte('\n')) { return false; }
                        }
                        if (!_.pushBytes("[[")) { return false; }
                        if (!_.pushBytes(child_prefix.asSlice())) { return false; }
                        if (!_.pushBytes("]]\n")) { return false; }
                        let sub_tbl = doc.elems[aelem as usize].val_node;
                        if (!_.writeTable(doc, sub_tbl, child_prefix)) { return false; }
                        aelem = doc.elems[aelem as usize].next_elem;
                    }
                }
            }
            cur = e.next_entry;
        }
        return true;
    }
}

/// Serializes a `TomlDoc` into a TOML string buffer (mirrors `basic_toml::to_string`).
pub fn toString(doc: TomlDoc): SerializeResult {
    let ser = Serializer.init();
    * = ser.writeTable(doc, 0, HeaderPrefix.empty());
    return ser.out;
}
