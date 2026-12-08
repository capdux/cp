// Source: crates.io/serde_regex@1.2.0 (https://github.com/tailhook/serde-regex, MIT OR Apache-2.0) | Upstream LOC: 640 -> CP LOC: 740 (115.6%)
//
// A (de)serializer wrapper for `Regex`, `BytesRegex`, `RegexSet`, `BytesRegexSet`,
// and containers (`Option`, `Vec`, `HashMap`) involving them.

const std = @import("std");
import { RegexLite } from "regex-lite";
import { isSpace } from "cap:ascii";

/// Error set returned by `serde-regex` serialization and deserialization routines.
pub error SerdeRegexError {
    InvalidRegex,
    InvalidJson,
    ExpectedString,
    ExpectedSequence,
    ExpectedMap,
    ExpectedColon,
    UnexpectedToken,
    UnterminatedString,
    InvalidEscape,
    OutOfMemory,
}

/// Compiled UTF-8 regular expression backed by `regex-lite`.
pub struct Regex {
    pattern: []const u8,
    engine: RegexLite,

    pub static fn new(pattern: []const u8): !Regex {
        const eng = RegexLite.compile(pattern);
        if (!eng.isOk()) return SerdeRegexError.InvalidRegex;
        return Regex{ .pattern = pattern, .engine = eng };
    }

    pub fn asStr(): []const u8 {
        return _.pattern;
    }

    pub fn isMatch(haystack: []const u8): bool {
        return _.engine.isMatch(haystack);
    }
}

/// Compiled byte-oriented regular expression backed by `regex-lite`.
pub struct BytesRegex {
    pattern: []const u8,
    engine: RegexLite,

    pub static fn new(pattern: []const u8): !BytesRegex {
        const eng = RegexLite.compile(pattern);
        if (!eng.isOk()) return SerdeRegexError.InvalidRegex;
        return BytesRegex{ .pattern = pattern, .engine = eng };
    }

    pub fn asStr(): []const u8 {
        return _.pattern;
    }

    pub fn isMatch(haystack: []const u8): bool {
        return _.engine.isMatch(haystack);
    }
}

/// Compiled set of UTF-8 regular expressions backed by `regex-lite`.
pub struct RegexSet {
    pats: []const []const u8,
    engines: []RegexLite,

    pub static fn new(alloc: std.mem.Allocator, exprs: []const []const u8): !RegexSet {
        let engs = alloc.alloc(RegexLite, exprs.len)?;
        errdefer alloc.free(engs);
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            const eng = RegexLite.compile(exprs[i]);
            if (!eng.isOk()) return SerdeRegexError.InvalidRegex;
            engs[i] = eng;
        }
        return RegexSet{ .pats = exprs, .engines = engs };
    }

    pub fn patterns(): []const []const u8 {
        return _.pats;
    }

    pub fn len(): usize {
        return _.pats.len;
    }

    pub fn isEmpty(): bool {
        return _.pats.len == 0;
    }

    pub fn isMatch(haystack: []const u8): bool {
        let i: usize = 0;
        while (i < _.engines.len) : (i += 1) {
            if (_.engines[i].isMatch(haystack)) return true;
        }
        return false;
    }
}

/// Compiled set of byte-oriented regular expressions backed by `regex-lite`.
pub struct BytesRegexSet {
    pats: []const []const u8,
    engines: []RegexLite,

    pub static fn new(alloc: std.mem.Allocator, exprs: []const []const u8): !BytesRegexSet {
        let engs = alloc.alloc(RegexLite, exprs.len)?;
        errdefer alloc.free(engs);
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            const eng = RegexLite.compile(exprs[i]);
            if (!eng.isOk()) return SerdeRegexError.InvalidRegex;
            engs[i] = eng;
        }
        return BytesRegexSet{ .pats = exprs, .engines = engs };
    }

    pub fn patterns(): []const []const u8 {
        return _.pats;
    }

    pub fn len(): usize {
        return _.pats.len;
    }

    pub fn isEmpty(): bool {
        return _.pats.len == 0;
    }

    pub fn isMatch(haystack: []const u8): bool {
        let i: usize = 0;
        while (i < _.engines.len) : (i += 1) {
            if (_.engines[i].isMatch(haystack)) return true;
        }
        return false;
    }
}

/// A wrapper type which provides serialization and deserialization for types
/// involving `Regex`, `BytesRegex`, `RegexSet`, and `BytesRegexSet`.
pub fn Serde(comptime T: type): type {
    return struct {
        /// Inner wrapped value.
        pub inner: T,

        /// Wrap a value inside `Serde(T)`, mirroring `From<T> for Serde<T>`.
        pub static fn from(val: T): @This() {
            return @This(){ .inner = val };
        }

        /// Consume the wrapper and return the inner value.
        pub fn intoInner(): T {
            return _.inner;
        }

        /// Borrow the inner value immutably (`Deref`).
        pub fn deref(): *const T {
            return &_.inner;
        }

        /// Borrow the inner value mutably (`DerefMut`).
        pub fn derefMut(*_): *T {
            return &_.inner;
        }
    };
}

// ============================================================================
// Internal JSON String / Sequence / Map Reader & Writer Helpers
// ============================================================================

/// Append a JSON-escaped quoted string to `out`.
pub fn writeJsonString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice(alloc, "\\\"")?,
            '\\' => out.appendSlice(alloc, "\\\\")?,
            '\n' => out.appendSlice(alloc, "\\n")?,
            '\r' => out.appendSlice(alloc, "\\r")?,
            '\t' => out.appendSlice(alloc, "\\t")?,
            0x08 => out.appendSlice(alloc, "\\b")?,
            0x0c => out.appendSlice(alloc, "\\f")?,
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    let esc: [6]u8 = [ @as(u8, '\\'), @as(u8, 'u'), @as(u8, '0'), @as(u8, '0'), hex[c >> 4], hex[c & 0x0f] ];
                    out.appendSlice(alloc, &esc)?;
                } else {
                    out.append(alloc, c)?;
                }
            },
        }
    }
    out.append(alloc, '"')?;
}

/// Lightweight streaming JSON cursor used by `serde-regex` visitors.
pub struct JsonCursor {
    pub input: []const u8,
    pub pos: usize = 0,

    pub static fn init(input: []const u8): JsonCursor {
        return JsonCursor{ .input = input, .pos = 0 };
    }

    /// Skip ASCII whitespace characters.
    pub fn skipWs(*_) {
        while (_.pos < _.input.len && isSpace(_.input[_.pos])) {
            _.pos += 1;
        }
    }

    /// Peek at the next byte without consuming it.
    pub fn peek(*_): u8? {
        _.skipWs();
        if (_.pos >= _.input.len) return null;
        return _.input[_.pos];
    }

    /// Returns `true` and advances if the remaining input starts with `null`.
    pub fn tryConsumeNull(*_): bool {
        _.skipWs();
        if (_.pos + 4 <= _.input.len && std.mem.eql(u8, _.input[_.pos.._.pos + 4], "null")) {
            _.pos += 4;
            return true;
        }
        return false;
    }

    /// Expect and consume a single byte `expected`.
    pub fn expectByte(*_, expected: u8): !void {
        _.skipWs();
        if (_.pos >= _.input.len || _.input[_.pos] != expected) {
            return SerdeRegexError.UnexpectedToken;
        }
        _.pos += 1;
    }

    /// Ensure no trailing non-whitespace tokens remain.
    pub fn expectEof(*_): !void {
        _.skipWs();
        if (_.pos != _.input.len) {
            return SerdeRegexError.UnexpectedToken;
        }
    }

    /// Parse a JSON string literal into a newly allocated UTF-8 buffer.
    pub fn readString(*_, alloc: std.mem.Allocator): ![]u8 {
        _.skipWs();
        if (_.pos >= _.input.len || _.input[_.pos] != '"') {
            return SerdeRegexError.ExpectedString;
        }
        _.pos += 1;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);

        while (_.pos < _.input.len) {
            const c = _.input[_.pos];
            _.pos += 1;
            if (c == '"') {
                return buf.toOwnedSlice(alloc);
            }
            if (c == '\\') {
                if (_.pos >= _.input.len) return SerdeRegexError.UnterminatedString;
                const esc = _.input[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => buf.append(alloc, '"')?,
                    '\\' => buf.append(alloc, '\\')?,
                    '/' => buf.append(alloc, '/')?,
                    'b' => buf.append(alloc, 0x08)?,
                    'f' => buf.append(alloc, 0x0c)?,
                    'n' => buf.append(alloc, '\n')?,
                    'r' => buf.append(alloc, '\r')?,
                    't' => buf.append(alloc, '\t')?,
                    'u' => {
                        if (_.pos + 4 > _.input.len) return SerdeRegexError.InvalidEscape;
                        const hex_slice = _.input[_.pos.._.pos + 4];
                        _.pos += 4;
                        const cp = std.fmt.parseInt(u21, hex_slice, 16) catch return SerdeRegexError.InvalidEscape;
                        let utf8_buf: [4]u8 = undefined;
                        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return SerdeRegexError.InvalidEscape;
                        buf.appendSlice(alloc, utf8_buf[0..n])?;
                    },
                    else => return SerdeRegexError.InvalidEscape,
                }
            } else {
                buf.append(alloc, c)?;
            }
        }
        return SerdeRegexError.UnterminatedString;
    }
}

/// Internal helper to read a JSON array of strings into an owned slice of slices.
fn readStringArray(alloc: std.mem.Allocator, cur: *JsonCursor): ![]const []const u8 {
    cur.skipWs();
    if (cur.peek() != '[') return SerdeRegexError.ExpectedSequence;
    cur.pos += 1;
    let list: std.ArrayList([]const u8) = .empty;
    errdefer list.deinit(alloc);
    if (cur.peek() == ']') {
        cur.pos += 1;
        return list.toOwnedSlice(alloc);
    }
    while (true) {
        const s = cur.readString(alloc)?;
        list.append(alloc, s)?;
        const next_ch = cur.peek() orelse return SerdeRegexError.InvalidJson;
        if (next_ch == ',') { cur.pos += 1; continue; }
        if (next_ch == ']') { cur.pos += 1; break; }
        return SerdeRegexError.UnexpectedToken;
    }
    return list.toOwnedSlice(alloc);
}

// ============================================================================
// Deserialization Visitors (SeqAccess & MapAccess parity)
// ============================================================================

/// Visitor that deserializes a JSON array of pattern strings into `std.ArrayList(Regex)`.
pub struct RegexVecVisitor {
    pub static fn expecting(): []const u8 { return "valid sequence"; }

    pub static fn visitSeq(alloc: std.mem.Allocator, cur: *JsonCursor): !std.ArrayList(Regex) {
        const pats = readStringArray(alloc, cur)?;
        let vec: std.ArrayList(Regex) = .empty;
        errdefer vec.deinit(alloc);
        let i: usize = 0;
        while (i < pats.len) : (i += 1) {
            vec.append(alloc, Regex.new(pats[i])?)?;
        }
        return vec;
    }
}

/// Visitor that deserializes a JSON array of pattern strings into `std.ArrayList(BytesRegex)`.
pub struct BytesRegexVecVisitor {
    pub static fn expecting(): []const u8 { return "valid sequence"; }

    pub static fn visitSeq(alloc: std.mem.Allocator, cur: *JsonCursor): !std.ArrayList(BytesRegex) {
        const pats = readStringArray(alloc, cur)?;
        let vec: std.ArrayList(BytesRegex) = .empty;
        errdefer vec.deinit(alloc);
        let i: usize = 0;
        while (i < pats.len) : (i += 1) {
            vec.append(alloc, BytesRegex.new(pats[i])?)?;
        }
        return vec;
    }
}

/// Visitor that deserializes a JSON object of `{ key: pattern }` into `std.StringHashMap(Regex)`.
pub struct RegexHashMapVisitor {
    pub static fn expecting(): []const u8 { return "valid map"; }

    pub static fn visitMap(alloc: std.mem.Allocator, cur: *JsonCursor): !std.StringHashMap(Regex) {
        cur.skipWs();
        if (cur.peek() != '{') return SerdeRegexError.ExpectedMap;
        cur.pos += 1;
        let map = std.StringHashMap(Regex).init(alloc);
        errdefer map.deinit();
        if (cur.peek() == '}') { cur.pos += 1; return map; }
        while (true) {
            const key = cur.readString(alloc)?;
            cur.expectByte(':')?;
            const pat = cur.readString(alloc)?;
            map.put(key, Regex.new(pat)?)?;
            const next_ch = cur.peek() orelse return SerdeRegexError.InvalidJson;
            if (next_ch == ',') { cur.pos += 1; continue; }
            if (next_ch == '}') { cur.pos += 1; break; }
            return SerdeRegexError.UnexpectedToken;
        }
        return map;
    }
}

/// Visitor that deserializes a JSON object of `{ key: pattern }` into `std.StringHashMap(BytesRegex)`.
pub struct BytesRegexHashMapVisitor {
    pub static fn expecting(): []const u8 { return "valid map"; }

    pub static fn visitMap(alloc: std.mem.Allocator, cur: *JsonCursor): !std.StringHashMap(BytesRegex) {
        cur.skipWs();
        if (cur.peek() != '{') return SerdeRegexError.ExpectedMap;
        cur.pos += 1;
        let map = std.StringHashMap(BytesRegex).init(alloc);
        errdefer map.deinit();
        if (cur.peek() == '}') { cur.pos += 1; return map; }
        while (true) {
            const key = cur.readString(alloc)?;
            cur.expectByte(':')?;
            const pat = cur.readString(alloc)?;
            map.put(key, BytesRegex.new(pat)?)?;
            const next_ch = cur.peek() orelse return SerdeRegexError.InvalidJson;
            if (next_ch == ',') { cur.pos += 1; continue; }
            if (next_ch == '}') { cur.pos += 1; break; }
            return SerdeRegexError.UnexpectedToken;
        }
        return map;
    }
}

// ============================================================================
// Deserialization Functions (all upstream Serde<T> Deserialize impls)
// ============================================================================

/// Deserialize a JSON string into a compiled `Regex`.
pub fn deserializeRegex(alloc: std.mem.Allocator, json_str: []const u8): !Regex {
    let cur = JsonCursor.init(json_str);
    const pat = cur.readString(alloc)?;
    cur.expectEof()?;
    return Regex.new(pat);
}

/// Deserialize a JSON string or `null` into `Regex?`.
pub fn deserializeOptionRegex(alloc: std.mem.Allocator, json_str: []const u8): !Regex? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const pat = cur.readString(alloc)?;
    cur.expectEof()?;
    return Regex.new(pat)?;
}

/// Deserialize a JSON array of pattern strings into a compiled `RegexSet`.
pub fn deserializeRegexSet(alloc: std.mem.Allocator, json_str: []const u8): !RegexSet {
    let cur = JsonCursor.init(json_str);
    const patterns = readStringArray(alloc, &cur)?;
    cur.expectEof()?;
    return RegexSet.new(alloc, patterns);
}

/// Deserialize a JSON array of pattern strings or `null` into `RegexSet?`.
pub fn deserializeOptionRegexSet(alloc: std.mem.Allocator, json_str: []const u8): !RegexSet? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const patterns = readStringArray(alloc, &cur)?;
    cur.expectEof()?;
    return RegexSet.new(alloc, patterns)?;
}

/// Deserialize a JSON array of pattern strings into `std.ArrayList(Regex)`.
pub fn deserializeRegexVec(alloc: std.mem.Allocator, json_str: []const u8): !std.ArrayList(Regex) {
    let cur = JsonCursor.init(json_str);
    const vec = RegexVecVisitor.visitSeq(alloc, &cur)?;
    cur.expectEof()?;
    return vec;
}

/// Deserialize a JSON array of pattern strings or `null` into `std.ArrayList(Regex)?`.
pub fn deserializeOptionRegexVec(alloc: std.mem.Allocator, json_str: []const u8): !std.ArrayList(Regex)? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const vec = RegexVecVisitor.visitSeq(alloc, &cur)?;
    cur.expectEof()?;
    return vec;
}

/// Deserialize a JSON object into `std.StringHashMap(Regex)`.
pub fn deserializeRegexMap(alloc: std.mem.Allocator, json_str: []const u8): !std.StringHashMap(Regex) {
    let cur = JsonCursor.init(json_str);
    const map = RegexHashMapVisitor.visitMap(alloc, &cur)?;
    cur.expectEof()?;
    return map;
}

/// Deserialize a JSON object or `null` into `std.StringHashMap(Regex)?`.
pub fn deserializeOptionRegexMap(alloc: std.mem.Allocator, json_str: []const u8): !std.StringHashMap(Regex)? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const map = RegexHashMapVisitor.visitMap(alloc, &cur)?;
    cur.expectEof()?;
    return map;
}

/// Deserialize a JSON string into a compiled `BytesRegex`.
pub fn deserializeBytesRegex(alloc: std.mem.Allocator, json_str: []const u8): !BytesRegex {
    let cur = JsonCursor.init(json_str);
    const pat = cur.readString(alloc)?;
    cur.expectEof()?;
    return BytesRegex.new(pat);
}

/// Deserialize a JSON string or `null` into `BytesRegex?`.
pub fn deserializeOptionBytesRegex(alloc: std.mem.Allocator, json_str: []const u8): !BytesRegex? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const pat = cur.readString(alloc)?;
    cur.expectEof()?;
    return BytesRegex.new(pat)?;
}

/// Deserialize a JSON array of pattern strings into a compiled `BytesRegexSet`.
pub fn deserializeBytesRegexSet(alloc: std.mem.Allocator, json_str: []const u8): !BytesRegexSet {
    let cur = JsonCursor.init(json_str);
    const patterns = readStringArray(alloc, &cur)?;
    cur.expectEof()?;
    return BytesRegexSet.new(alloc, patterns);
}

/// Deserialize a JSON array of pattern strings or `null` into `BytesRegexSet?`.
pub fn deserializeOptionBytesRegexSet(alloc: std.mem.Allocator, json_str: []const u8): !BytesRegexSet? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const patterns = readStringArray(alloc, &cur)?;
    cur.expectEof()?;
    return BytesRegexSet.new(alloc, patterns)?;
}

/// Deserialize a JSON array of pattern strings into `std.ArrayList(BytesRegex)`.
pub fn deserializeBytesRegexVec(alloc: std.mem.Allocator, json_str: []const u8): !std.ArrayList(BytesRegex) {
    let cur = JsonCursor.init(json_str);
    const vec = BytesRegexVecVisitor.visitSeq(alloc, &cur)?;
    cur.expectEof()?;
    return vec;
}

/// Deserialize a JSON array of pattern strings or `null` into `std.ArrayList(BytesRegex)?`.
pub fn deserializeOptionBytesRegexVec(alloc: std.mem.Allocator, json_str: []const u8): !std.ArrayList(BytesRegex)? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const vec = BytesRegexVecVisitor.visitSeq(alloc, &cur)?;
    cur.expectEof()?;
    return vec;
}

/// Deserialize a JSON object into `std.StringHashMap(BytesRegex)`.
pub fn deserializeBytesRegexMap(alloc: std.mem.Allocator, json_str: []const u8): !std.StringHashMap(BytesRegex) {
    let cur = JsonCursor.init(json_str);
    const map = BytesRegexHashMapVisitor.visitMap(alloc, &cur)?;
    cur.expectEof()?;
    return map;
}

/// Deserialize a JSON object or `null` into `std.StringHashMap(BytesRegex)?`.
pub fn deserializeOptionBytesRegexMap(alloc: std.mem.Allocator, json_str: []const u8): !std.StringHashMap(BytesRegex)? {
    let cur = JsonCursor.init(json_str);
    if (cur.tryConsumeNull()) { cur.expectEof()?; return null; }
    const map = BytesRegexHashMapVisitor.visitMap(alloc, &cur)?;
    cur.expectEof()?;
    return map;
}

// ============================================================================
// Serialization Functions (all upstream Serde<T> Serialize impls)
// ============================================================================

/// Serialize a `Regex` to a JSON string literal.
pub fn serializeRegex(alloc: std.mem.Allocator, re: Regex): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    writeJsonString(alloc, &out, re.asStr())?;
    return out.toOwnedSlice(alloc);
}

/// Serialize a `Regex?` to a JSON string literal or `"null"`.
pub fn serializeOptionRegex(alloc: std.mem.Allocator, opt: Regex?): ![]u8 {
    if (re := opt) return serializeRegex(alloc, re);
    return alloc.dupe(u8, "null");
}

/// Serialize a `RegexSet` to a JSON array of pattern strings.
pub fn serializeRegexSet(alloc: std.mem.Allocator, set: *const RegexSet): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    const pats = set.patterns();
    out.append(alloc, '[')?;
    let i: usize = 0;
    while (i < pats.len) : (i += 1) {
        if (i > 0) out.append(alloc, ',')?;
        writeJsonString(alloc, &out, pats[i])?;
    }
    out.append(alloc, ']')?;
    return out.toOwnedSlice(alloc);
}

/// Serialize a `RegexSet?` to a JSON array of pattern strings or `"null"`.
pub fn serializeOptionRegexSet(alloc: std.mem.Allocator, opt: (*const RegexSet)?): ![]u8 {
    if (set := opt) return serializeRegexSet(alloc, set);
    return alloc.dupe(u8, "null");
}

/// Serialize a slice of `Regex` values to a JSON array of pattern strings.
pub fn serializeRegexVec(alloc: std.mem.Allocator, items: []const Regex): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    out.append(alloc, '[')?;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) out.append(alloc, ',')?;
        writeJsonString(alloc, &out, items[i].asStr())?;
    }
    out.append(alloc, ']')?;
    return out.toOwnedSlice(alloc);
}

/// Serialize an optional slice of `Regex` values to JSON or `"null"`.
pub fn serializeOptionRegexVec(alloc: std.mem.Allocator, opt: ([]const Regex)?): ![]u8 {
    if (items := opt) return serializeRegexVec(alloc, items);
    return alloc.dupe(u8, "null");
}

/// Serialize a `StringHashMap(Regex)` to a JSON object `{ "key": "pattern", ... }`.
pub fn serializeRegexMap(alloc: std.mem.Allocator, map: *const std.StringHashMap(Regex)): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    out.append(alloc, '{')?;
    let it = map.iterator();
    let first = true;
    while (entry := it.next()) {
        if (!first) out.append(alloc, ',')?;
        first = false;
        writeJsonString(alloc, &out, entry.key_ptr.*)?;
        out.append(alloc, ':')?;
        writeJsonString(alloc, &out, entry.value_ptr.*.asStr())?;
    }
    out.append(alloc, '}')?;
    return out.toOwnedSlice(alloc);
}

/// Serialize a `BytesRegex` to a JSON string literal.
pub fn serializeBytesRegex(alloc: std.mem.Allocator, re: BytesRegex): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    writeJsonString(alloc, &out, re.asStr())?;
    return out.toOwnedSlice(alloc);
}

/// Serialize a `BytesRegex?` to a JSON string literal or `"null"`.
pub fn serializeOptionBytesRegex(alloc: std.mem.Allocator, opt: BytesRegex?): ![]u8 {
    if (re := opt) return serializeBytesRegex(alloc, re);
    return alloc.dupe(u8, "null");
}

/// Serialize a `BytesRegexSet` to a JSON array of pattern strings.
pub fn serializeBytesRegexSet(alloc: std.mem.Allocator, set: *const BytesRegexSet): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    const pats = set.patterns();
    out.append(alloc, '[')?;
    let i: usize = 0;
    while (i < pats.len) : (i += 1) {
        if (i > 0) out.append(alloc, ',')?;
        writeJsonString(alloc, &out, pats[i])?;
    }
    out.append(alloc, ']')?;
    return out.toOwnedSlice(alloc);
}

/// Serialize a `BytesRegexSet?` to a JSON array of pattern strings or `"null"`.
pub fn serializeOptionBytesRegexSet(alloc: std.mem.Allocator, opt: (*const BytesRegexSet)?): ![]u8 {
    if (set := opt) return serializeBytesRegexSet(alloc, set);
    return alloc.dupe(u8, "null");
}

/// Serialize a slice of `BytesRegex` values to a JSON array of pattern strings.
pub fn serializeBytesRegexVec(alloc: std.mem.Allocator, items: []const BytesRegex): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    out.append(alloc, '[')?;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) out.append(alloc, ',')?;
        writeJsonString(alloc, &out, items[i].asStr())?;
    }
    out.append(alloc, ']')?;
    return out.toOwnedSlice(alloc);
}

/// Serialize an optional slice of `BytesRegex` values to JSON or `"null"`.
pub fn serializeOptionBytesRegexVec(alloc: std.mem.Allocator, opt: ([]const BytesRegex)?): ![]u8 {
    if (items := opt) return serializeBytesRegexVec(alloc, items);
    return alloc.dupe(u8, "null");
}

/// Serialize a `StringHashMap(BytesRegex)` to a JSON object `{ "key": "pattern", ... }`.
pub fn serializeBytesRegexMap(alloc: std.mem.Allocator, map: *const std.StringHashMap(BytesRegex)): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    out.append(alloc, '{')?;
    let it = map.iterator();
    let first = true;
    while (entry := it.next()) {
        if (!first) out.append(alloc, ',')?;
        first = false;
        writeJsonString(alloc, &out, entry.key_ptr.*)?;
        out.append(alloc, ':')?;
        writeJsonString(alloc, &out, entry.value_ptr.*.asStr())?;
    }
    out.append(alloc, '}')?;
    return out.toOwnedSlice(alloc);
}

// ============================================================================
// Top-Level Generic Dispatch (`serde_regex::serialize` / `deserialize`)
// ============================================================================

/// Generic deserialize entrypoint dispatching by target type `T`.
pub fn deserialize(comptime T: type, alloc: std.mem.Allocator, json_str: []const u8): !T {
    zig {
        if (T == Regex) return deserializeRegex(alloc, json_str);
        if (T == ?Regex) return deserializeOptionRegex(alloc, json_str);
        if (T == RegexSet) return deserializeRegexSet(alloc, json_str);
        if (T == ?RegexSet) return deserializeOptionRegexSet(alloc, json_str);
        if (T == std.ArrayList(Regex)) return deserializeRegexVec(alloc, json_str);
        if (T == ?std.ArrayList(Regex)) return deserializeOptionRegexVec(alloc, json_str);
        if (T == std.StringHashMap(Regex)) return deserializeRegexMap(alloc, json_str);
        if (T == ?std.StringHashMap(Regex)) return deserializeOptionRegexMap(alloc, json_str);
        if (T == BytesRegex) return deserializeBytesRegex(alloc, json_str);
        if (T == ?BytesRegex) return deserializeOptionBytesRegex(alloc, json_str);
        if (T == BytesRegexSet) return deserializeBytesRegexSet(alloc, json_str);
        if (T == ?BytesRegexSet) return deserializeOptionBytesRegexSet(alloc, json_str);
        if (T == std.ArrayList(BytesRegex)) return deserializeBytesRegexVec(alloc, json_str);
        if (T == ?std.ArrayList(BytesRegex)) return deserializeOptionBytesRegexVec(alloc, json_str);
        if (T == std.StringHashMap(BytesRegex)) return deserializeBytesRegexMap(alloc, json_str);
        if (T == ?std.StringHashMap(BytesRegex)) return deserializeOptionBytesRegexMap(alloc, json_str);
        @compileError("serde-regex: unsupported type for deserialize");
    }
}

/// Generic serialize entrypoint dispatching by value type.
pub fn serialize(alloc: std.mem.Allocator, value: anytype): ![]u8 {
    zig {
        const T = @TypeOf(value);
        if (T == Regex) return serializeRegex(alloc, value);
        if (T == ?Regex) return serializeOptionRegex(alloc, value);
        if (T == *const RegexSet) return serializeRegexSet(alloc, value);
        if (T == []const Regex) return serializeRegexVec(alloc, value);
        if (T == *const std.StringHashMap(Regex)) return serializeRegexMap(alloc, value);
        if (T == BytesRegex) return serializeBytesRegex(alloc, value);
        if (T == ?BytesRegex) return serializeOptionBytesRegex(alloc, value);
        if (T == *const BytesRegexSet) return serializeBytesRegexSet(alloc, value);
        if (T == []const BytesRegex) return serializeBytesRegexVec(alloc, value);
        if (T == *const std.StringHashMap(BytesRegex)) return serializeBytesRegexMap(alloc, value);
        @compileError("serde-regex: unsupported type for serialize");
    }
}
