// clean-css/src/utils.cp — Core tokens, markers, source metadata, string & URI utilities
import { isSpace, isDigit, isAlpha, isAlnum, isHexDigit, toLowerByte, toUpperByte, strEq, eqIgnoreCase, startsWith, endsWith, trim, trimStart, trimEnd, findByte, rfindByte } from "cap:ascii";
import { writeStr, writeU64, writeI64, parseU64, parseI64 } from "cap:fmt";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

// ---------------------------------------------------------------------------
// Marker constants (mirrors lib/tokenizer/marker.js)
// ---------------------------------------------------------------------------
pub const MARKER_ASTERISK: u8 = '*';
pub const MARKER_AT: u8 = '@';
pub const MARKER_BACK_SLASH: u8 = '\\';
pub const MARKER_CARRIAGE_RETURN: u8 = '\r';
pub const MARKER_CLOSE_CURLY: u8 = '}';
pub const MARKER_CLOSE_ROUND: u8 = ')';
pub const MARKER_CLOSE_SQUARE: u8 = ']';
pub const MARKER_COLON: u8 = ':';
pub const MARKER_COMMA: u8 = ',';
pub const MARKER_DOUBLE_QUOTE: u8 = '"';
pub const MARKER_EXCLAMATION: u8 = '!';
pub const MARKER_FORWARD_SLASH: u8 = '/';
pub const MARKER_INTERNAL_PREFIX: string = "-clean-css-";
pub const MARKER_NEW_LINE: u8 = '\n';
pub const MARKER_OPEN_CURLY: u8 = '{';
pub const MARKER_OPEN_ROUND: u8 = '(';
pub const MARKER_OPEN_SQUARE: u8 = '[';
pub const MARKER_SEMICOLON: u8 = ';';
pub const MARKER_SINGLE_QUOTE: u8 = '\'';
pub const MARKER_SPACE: u8 = ' ';
pub const MARKER_TAB: u8 = '\t';
pub const MARKER_UNDERSCORE: u8 = '_';

// ---------------------------------------------------------------------------
// Token kinds (mirrors lib/tokenizer/token.js)
// ---------------------------------------------------------------------------
pub enum TokenKind {
    AtRule,
    AtRuleBlock,
    AtRuleBlockScope,
    Comment,
    NestedBlock,
    NestedBlockScope,
    Property,
    PropertyBlock,
    PropertyName,
    PropertyValue,
    Raw,
    Rule,
    RuleScope,
    Invalid,
}

pub fn tokenKindName(kind: TokenKind): string {
    switch (kind) {
        .AtRule => { return "at-rule"; }
        .AtRuleBlock => { return "at-rule-block"; }
        .AtRuleBlockScope => { return "at-rule-block-scope"; }
        .Comment => { return "comment"; }
        .NestedBlock => { return "nested-block"; }
        .NestedBlockScope => { return "nested-block-scope"; }
        .Property => { return "property"; }
        .PropertyBlock => { return "property-block"; }
        .PropertyName => { return "property-name"; }
        .PropertyValue => { return "property-value"; }
        .Raw => { return "raw"; }
        .Rule => { return "rule"; }
        .RuleScope => { return "rule-scope"; }
        .Invalid => { return "invalid"; }
    }
}

// ---------------------------------------------------------------------------
// Source metadata for diagnostics & source-maps
// ---------------------------------------------------------------------------
pub struct SourceMeta {
    pub line: usize = 1,
    pub column: usize = 0,
    pub source: string = "",

    pub static fn init(line: usize, column: usize, source: string): SourceMeta {
        return SourceMeta{
            line: line,
            column: column,
            source: source,
        };
    }

    pub fn formatPosition(allocator: std.mem.Allocator): string! {
        let out = OwnedBytes.init(allocator);
        if (_.source.len > 0) {
            out.appendSlice(_.source)?;
            out.appendByte(':')?;
        }
        let line_buf: [32]u8 = undefined;
        let line_end = writeU64(_.line as u64, line_buf[0..], 0);
        out.appendSlice(line_buf[0..line_end])?;
        out.appendByte(':')?;
        let col_buf: [32]u8 = undefined;
        let col_end = writeU64(_.column as u64, col_buf[0..], 0);
        out.appendSlice(col_buf[0..col_end])?;
        return out.toOwnedSlice();
    }
}

// ---------------------------------------------------------------------------
// CSS Token AST Node
// ---------------------------------------------------------------------------
pub struct CssToken {
    pub kind: TokenKind = TokenKind.Invalid,
    pub value: string = "",
    pub owns_value: bool = false,
    pub scopes: ManagedVec<CssToken> = ManagedVec<CssToken>.init(std.heap.page_allocator),
    pub body: ManagedVec<CssToken> = ManagedVec<CssToken>.init(std.heap.page_allocator),
    pub meta: SourceMeta = SourceMeta{},
    pub unused: bool = false,
    pub is_special_comment: bool = false,
    pub is_important: bool = false,
    pub dirty: bool = false,

    pub static fn initLeaf(kind: TokenKind, value: string, meta: SourceMeta): CssToken {
        return CssToken{
            kind: kind,
            value: value,
            owns_value: false,
            scopes: ManagedVec<CssToken>.init(std.heap.page_allocator),
            body: ManagedVec<CssToken>.init(std.heap.page_allocator),
            meta: meta,
        };
    }

    pub static fn initOwnedLeaf(allocator: std.mem.Allocator, kind: TokenKind, value: string, meta: SourceMeta): CssToken! {
        let dup = unsafe { allocator.dupe(u8, value) }?;
        return CssToken{
            kind: kind,
            value: dup,
            owns_value: true,
            scopes: ManagedVec<CssToken>.init(allocator),
            body: ManagedVec<CssToken>.init(allocator),
            meta: meta,
        };
    }

    pub static fn initContainer(kind: TokenKind, meta: SourceMeta): CssToken {
        return CssToken{
            kind: kind,
            value: "",
            owns_value: false,
            scopes: ManagedVec<CssToken>.init(std.heap.page_allocator),
            body: ManagedVec<CssToken>.init(std.heap.page_allocator),
            meta: meta,
        };
    }

    pub static fn initContainerWithAlloc(allocator: std.mem.Allocator, kind: TokenKind, meta: SourceMeta): CssToken {
        return CssToken{
            kind: kind,
            value: "",
            owns_value: false,
            scopes: ManagedVec<CssToken>.init(allocator),
            body: ManagedVec<CssToken>.init(allocator),
            meta: meta,
        };
    }

    pub fn setValue(*_, allocator: std.mem.Allocator, new_val: string)! {
        let dup = unsafe { allocator.dupe(u8, new_val) }?;
        if (_.owns_value && _.value.len > 0) {
            unsafe { allocator.free(_.value); }
        }
        _.value = dup;
        _.owns_value = true;
    }

    pub fn setStaticValue(*_, allocator: std.mem.Allocator, new_val: string) {
        if (_.owns_value && _.value.len > 0) {
            unsafe { allocator.free(_.value); }
        }
        _.value = new_val;
        _.owns_value = false;
    }

    pub fn clone(allocator: std.mem.Allocator): CssToken! {
        let copy = CssToken{
            kind: _.kind,
            value: "",
            owns_value: false,
            scopes: ManagedVec<CssToken>.init(allocator),
            body: ManagedVec<CssToken>.init(allocator),
            meta: _.meta,
            unused: _.unused,
            is_special_comment: _.is_special_comment,
            is_important: _.is_important,
            dirty: _.dirty,
        };
        errdefer copy.deinit(allocator);

        if (_.value.len > 0) {
            copy.value = unsafe { allocator.dupe(u8, _.value) }?;
            copy.owns_value = true;
        }
        let i: usize = 0;
        while (i < _.scopes.items.len) {
            let sc = _.scopes.items[i].clone(allocator)?;
            copy.scopes.push(sc)?;
            i += 1;
        }
        let j: usize = 0;
        while (j < _.body.items.len) {
            let bd = _.body.items[j].clone(allocator)?;
            copy.body.push(bd)?;
            j += 1;
        }
        return copy;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_value && _.value.len > 0) {
            unsafe { allocator.free(_.value); }
        }
        _.value = "";
        _.owns_value = false;
        let i: usize = 0;
        while (i < _.scopes.items.len) {
            _.scopes.items[i].deinit(allocator);
            i += 1;
        }
        _.scopes.deinit();
        let j: usize = 0;
        while (j < _.body.items.len) {
            _.body.items[j].deinit(allocator);
            j += 1;
        }
        _.body.deinit();
    }

    pub fn propertyName(): string {
        if (_.kind == TokenKind.Property && _.body.items.len > 0) {
            return _.body.items[0].value;
        }
        return _.value;
    }
}

pub fn deinitTokenList(allocator: std.mem.Allocator, list: *ManagedVec<CssToken>) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(allocator);
        i += 1;
    }
    list.deinit();
}

pub fn cloneTokenList(allocator: std.mem.Allocator, src: []const CssToken): ManagedVec<CssToken>! {
    let out = ManagedVec<CssToken>.init(allocator);
    errdefer deinitTokenList(allocator, *out);
    let i: usize = 0;
    while (i < src.len) {
        let c = src[i].clone(allocator)?;
        out.push(c)?;
        i += 1;
    }
    return out;
}

// ---------------------------------------------------------------------------
// Hack kinds (mirrors lib/optimizer/hack.js)
// ---------------------------------------------------------------------------
pub enum HackKind {
    None,
    Asterisk,
    Backslash,
    Bang,
    Underscore,
}

// ---------------------------------------------------------------------------
// String & URI utilities (mirrors lib/utils/*.js)
// ---------------------------------------------------------------------------
pub fn isWhitespaceByte(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

pub fn isNewLineByte(b: u8): bool {
    return b == '\n' || b == '\r';
}

pub fn indexOfByteFrom(s: string, ch: u8, start: usize): usize? {
    let i = start;
    while (i < s.len) {
        if (s[i] == ch) return i;
        i += 1;
    }
    return null;
}

pub fn indexOfSlice(haystack: string, needle: string, start: usize): usize? {
    if (needle.len == 0) return start;
    if (needle.len > haystack.len || start > haystack.len - needle.len) return null;
    let i = start;
    let limit = haystack.len - needle.len;
    while (i <= limit) {
        if (strEq(haystack[i..(i + needle.len)], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn indexOfSliceIgnoreCase(haystack: string, needle: string, start: usize): usize? {
    if (needle.len == 0) return start;
    if (needle.len > haystack.len || start > haystack.len - needle.len) return null;
    let i = start;
    let limit = haystack.len - needle.len;
    while (i <= limit) {
        if (eqIgnoreCase(haystack[i..(i + needle.len)], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn startsWithIgnoreCase(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    return eqIgnoreCase(s[0..prefix.len], prefix);
}

pub fn endsWithIgnoreCase(s: string, suffix: string): bool {
    if (s.len < suffix.len) return false;
    return eqIgnoreCase(s[(s.len - suffix.len)..], suffix);
}

pub fn toLowerAlloc(allocator: std.mem.Allocator, s: string): string! {
    let out = unsafe { allocator.alloc(u8, s.len) }?;
    let i: usize = 0;
    while (i < s.len) {
        out[i] = toLowerByte(s[i]);
        i += 1;
    }
    return out;
}

pub fn containsByte(s: string, ch: u8): bool {
    return findByte(s, ch, 0) != null;
}

pub fn containsSlice(haystack: string, needle: string): bool {
    return indexOfSlice(haystack, needle, 0) != null;
}

pub fn containsSliceIgnoreCase(haystack: string, needle: string): bool {
    return indexOfSliceIgnoreCase(haystack, needle, 0) != null;
}

// Mirrors lib/utils/has-protocol.js
pub fn hasProtocol(uri: string): bool {
    if (startsWith(uri, "//")) return true;
    let i: usize = 0;
    while (i < uri.len) {
        let ch = uri[i];
        if (ch == ':') {
            return i > 0 && i + 2 < uri.len && uri[i + 1] == '/' && uri[i + 2] == '/';
        }
        if (!isAlpha(ch) && !isDigit(ch) && ch != '+' && ch != '-' && ch != '.') {
            return false;
        }
        i += 1;
    }
    return false;
}

// Mirrors lib/utils/is-http-resource.js
pub fn isHttpResource(uri: string): bool {
    return startsWithIgnoreCase(uri, "http://");
}

// Mirrors lib/utils/is-https-resource.js
pub fn isHttpsResource(uri: string): bool {
    return startsWithIgnoreCase(uri, "https://");
}

// Mirrors lib/utils/is-remote-resource.js
pub fn isRemoteResource(uri: string): bool {
    return isHttpResource(uri) || isHttpsResource(uri) || startsWith(uri, "//");
}

// Mirrors lib/utils/is-data-uri-resource.js
pub fn isDataUriResource(uri: string): bool {
    return startsWithIgnoreCase(uri, "data:");
}

// Mirrors lib/utils/is-import.js
pub fn isImportRule(value: string): bool {
    return startsWithIgnoreCase(value, "@import");
}

// Mirrors lib/reader/match-data-uri.js
pub fn matchDataUri(uri: string): bool {
    if (!startsWithIgnoreCase(uri, "data:")) return false;
    return containsByte(uri, ',');
}

// Mirrors lib/utils/natural-compare.js
pub fn naturalCompare(a: string, b: string): i32 {
    let i: usize = 0;
    let j: usize = 0;
    while (i < a.len && j < b.len) {
        let ca = a[i];
        let cb = b[j];
        if (isDigit(ca) && isDigit(cb)) {
            let na: u64 = 0;
            while (i < a.len && isDigit(a[i])) {
                na = na *| 10 +| (a[i] - '0') as u64;
                i += 1;
            }
            let nb: u64 = 0;
            while (j < b.len && isDigit(b[j])) {
                nb = nb *| 10 +| (b[j] - '0') as u64;
                j += 1;
            }
            if (na < nb) return -1;
            if (na > nb) return 1;
        } else {
            if (ca < cb) return -1;
            if (ca > cb) return 1;
            i += 1;
            j += 1;
        }
    }
    if (i < a.len) return 1;
    if (j < b.len) return -1;
    return 0;
}

pub fn standardCompare(a: string, b: string): i32 {
    let min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
        i += 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

// Mirrors lib/utils/split.js: split by delimiter respecting quotes, parens, and escapes
pub fn splitRespectingQuotes(
    allocator: std.mem.Allocator,
    value: string,
    separator: u8,
    include_separator: bool,
    open_level_char: u8,
    close_level_char: u8,
): ManagedVec<string>! {
    let tokens = ManagedVec<string>.init(allocator);

    if (value.len == 0) {
        return tokens;
    }

    let in_single = false;
    let in_double = false;
    let escaped = false;
    let level: i32 = 0;
    let start: usize = 0;
    let i: usize = 0;

    while (i < value.len) {
        let ch = value[i];
        if (escaped) {
            escaped = false;
        } else if (ch == '\\') {
            escaped = true;
        } else if (in_single) {
            if (ch == '\'') in_single = false;
        } else if (in_double) {
            if (ch == '"') in_double = false;
        } else if (ch == '\'') {
            in_single = true;
        } else if (ch == '"') {
            in_double = true;
        } else if (open_level_char != 0 && ch == open_level_char) {
            level += 1;
        } else if (close_level_char != 0 && ch == close_level_char) {
            if (level > 0) level -= 1;
        } else if (ch == separator && level == 0) {
            let end_idx = if (include_separator) i + 1 else i;
            tokens.push(value[start..end_idx])?;
            start = i + 1;
        }
        i += 1;
    }

    if (start <= value.len) {
        let tail = value[start..];
        if (tail.len > 0 || tokens.items.len > 0) {
            tokens.push(tail)?;
        }
    }

    return tokens;
}

pub fn splitTopLevel(allocator: std.mem.Allocator, value: string, separator: u8): ManagedVec<string>! {
    return splitRespectingQuotes(allocator, value, separator, false, '(', ')');
}

// Split by whitespace respecting quotes and parentheses
pub fn splitWhitespaceTopLevel(allocator: std.mem.Allocator, value: string): ManagedVec<string>! {
    let tokens = ManagedVec<string>.init(allocator);

    let in_single = false;
    let in_double = false;
    let escaped = false;
    let level: i32 = 0;
    let start: usize = 0;
    let in_token = false;
    let i: usize = 0;

    while (i < value.len) {
        let ch = value[i];
        if (escaped) {
            escaped = false;
            if (!in_token) {
                start = i;
                in_token = true;
            }
        } else if (ch == '\\') {
            escaped = true;
            if (!in_token) {
                start = i;
                in_token = true;
            }
        } else if (in_single) {
            if (ch == '\'') in_single = false;
        } else if (in_double) {
            if (ch == '"') in_double = false;
        } else if (ch == '\'') {
            if (!in_token) {
                start = i;
                in_token = true;
            }
            in_single = true;
        } else if (ch == '"') {
            if (!in_token) {
                start = i;
                in_token = true;
            }
            in_double = true;
        } else if (ch == '(') {
            if (!in_token) {
                start = i;
                in_token = true;
            }
            level += 1;
        } else if (ch == ')') {
            if (level > 0) level -= 1;
        } else if (isWhitespaceByte(ch) && level == 0) {
            if (in_token) {
                tokens.push(value[start..i])?;
                in_token = false;
            }
        } else {
            if (!in_token) {
                start = i;
                in_token = true;
            }
        }
        i += 1;
    }

    if (in_token && start < value.len) {
        tokens.push(value[start..])?;
    }

    return tokens;
}

// Join string slices with a separator
pub fn joinStrings(allocator: std.mem.Allocator, parts: []const string, sep: string): string! {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < parts.len) {
        if (i > 0 && sep.len > 0) {
            out.appendSlice(sep)?;
        }
        out.appendSlice(parts[i])?;
        i += 1;
    }
    return out.toOwnedSlice();
}

// Parse floating point number strictly from ASCII slice
pub fn parseFloatStrict(s: string): f64? {
    let t = trim(s);
    if (t.len == 0) return null;
    let res = std.fmt.parseFloat(f64, t) catch return null;
    if (std.math.isNan(res) || std.math.isInf(res)) return null;
    return res;
}

// Format a float with given decimal precision, trimming trailing zeros
pub fn formatFloatPrecision(allocator: std.mem.Allocator, val: f64, precision: i32): string! {
    if (val == 0.0) {
        return unsafe { allocator.dupe(u8, "0") };
    }
    let out = OwnedBytes.init(allocator);

    let v = val;
    if (v < 0.0) {
        out.appendByte('-')?;
        v = -v;
    }

    let p: i32 = if (precision < 0) 6 else if (precision > 10) 10 else precision;
    let scale: f64 = 1.0;
    let k: i32 = 0;
    while (k < p) {
        scale = scale * 10.0;
        k += 1;
    }

    let scaled = @round(v * scale);
    if (scaled == 0.0) {
        out.clearRetainingCapacity();
        out.appendByte('0')?;
        return out.toOwnedSlice();
    }

    let int_scaled: u64 = @intFromFloat(scaled);
    let scale_u64: u64 = @intFromFloat(scale);
    let whole: u64 = int_scaled / scale_u64;
    let frac: u64 = int_scaled % scale_u64;

    let buf: [32]u8 = undefined;
    let w_end = writeU64(whole, buf[0..], 0);
    if (whole > 0 || frac == 0) {
        out.appendSlice(buf[0..w_end])?;
    }

    if (frac > 0 && p > 0) {
        out.appendByte('.')?;
        let f_buf: [32]u8 = undefined;
        let f_len = writeU64(frac, f_buf[0..], 0);
        let pad: usize = (p as usize) - f_len;
        let z: usize = 0;
        while (z < pad) {
            out.appendByte('0')?;
            z += 1;
        }
        let trim_len = f_len;
        while (trim_len > 0 && f_buf[trim_len - 1] == '0') {
            trim_len -= 1;
        }
        out.appendSlice(f_buf[0..trim_len])?;
    }

    return out.toOwnedSlice();
}

// Parse hex byte from two ASCII hex chars
pub fn cssParseHexByte(hi: u8, lo: u8): u8? {
    let h = cssHexNibble(hi) ?? return null;
    let l = cssHexNibble(lo) ?? return null;
    return (h << 4) | l;
}

pub fn cssHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn hexDigitLower(n: u8): u8 {
    let v = n & 0x0F;
    if (v < 10) return '0' + v;
    return 'a' + (v - 10);
}

// Check if string is in a static slice of strings (exact match)
pub fn inStringList(target: string, list: []const string): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (strEq(target, list[i])) return true;
        i += 1;
    }
    return false;
}

// Check if string is in a static slice of strings (case-insensitive)
pub fn inStringListIgnoreCase(target: string, list: []const string): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (eqIgnoreCase(target, list[i])) return true;
        i += 1;
    }
    return false;
}

// Strip surrounding single or double quotes if matched
pub fn stripQuotes(s: string): string {
    if (s.len >= 2) {
        if ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\'')) {
            return s[1..(s.len - 1)];
        }
    }
    return s;
}

// Check if string starts with any CSS vendor prefix (-webkit-, -moz-, -ms-, -o-)
pub fn extractVendorPrefix(s: string): string {
    if (s.len < 4 || s[0] != '-') return "";
    if (startsWithIgnoreCase(s, "-webkit-")) return s[0..8];
    if (startsWithIgnoreCase(s, "-moz-")) return s[0..5];
    if (startsWithIgnoreCase(s, "-ms-")) return s[0..4];
    if (startsWithIgnoreCase(s, "-o-")) return s[0..3];
    if (startsWithIgnoreCase(s, "-khtml-")) return s[0..7];
    return "";
}

pub fn hasVendorPrefix(s: string): bool {
    return extractVendorPrefix(s).len > 0;
}

// Strip leading vendor prefix from property/value name
pub fn stripVendorPrefix(s: string): string {
    let p = extractVendorPrefix(s);
    if (p.len > 0) return s[p.len..];
    return s;
}
