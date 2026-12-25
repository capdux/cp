// Source: cp/lib/mime/whatwg.cp (WHATWG MIME Sniffing Standard §4.4 / §4.5 / §4.6 & Fetch MIME Extraction)
// Reference-aligned with moli-content-type (whatwg.rs / response.rs) & moli-web-mime (classification.rs / headers.rs)
// 100% Safe CP / Strict-RAII (zero unsafe, zero raw allocator calls) using cap:col OwnedBytes & ManagedVec.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

/// Errors returned by WHATWG MIME serialization or allocation helpers.
pub err WhatwgMimeError {
    OutOfMemory,
}

/// Borrowed view of a single parsed WHATWG MIME parameter.
pub struct WhatwgMimeParam {
    name: []const u8;
    value: []const u8;
}

struct ParamSpan {
    name_start: usize;
    name_len: usize;
    val_start: usize;
    val_len: usize;
}

fn buildHttpWsLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [0; 256];
    lut[0x09] = 1; // \t
    lut[0x0A] = 1; // \n
    lut[0x0D] = 1; // \r
    lut[0x20] = 1; // ' '
    return lut;
}

fn buildHttpTokenLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [0; 256];
    let c: usize = '0';
    while (c <= '9') : (c += 1) { lut[c] = 1; }
    c = 'A';
    while (c <= 'Z') : (c += 1) { lut[c] = 1; }
    c = 'a';
    while (c <= 'z') : (c += 1) { lut[c] = 1; }
    lut['!'] = 1;
    lut['#'] = 1;
    lut['$'] = 1;
    lut['%'] = 1;
    lut['&'] = 1;
    lut['\''] = 1;
    lut['*'] = 1;
    lut['+'] = 1;
    lut['-'] = 1;
    lut['.'] = 1;
    lut['^'] = 1;
    lut['_'] = 1;
    lut['`'] = 1;
    lut['|'] = 1;
    lut['~'] = 1;
    return lut;
}

const HTTP_WS_LUT: [256]u8 = buildHttpWsLut();
const HTTP_TOKEN_LUT: [256]u8 = buildHttpTokenLut();

/// WHATWG Fetch / MIME Sniffing HTTP whitespace: U+0009, U+000A, U+000D, U+0020.
pub fn isHttpWhitespace(c: u8): bool {
    return HTTP_WS_LUT[c as usize] != 0;
}

/// Removes leading and trailing HTTP whitespace (strictly \t, \n, \r, ' ').
pub fn trimHttpWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isHttpWhitespace(s[start])) {
        start += 1;
    }
    while (end > start && isHttpWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

/// Removes trailing HTTP whitespace only (strictly \t, \n, \r, ' ').
pub fn trimTrailingHttpWhitespace(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && isHttpWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

/// WHATWG HTTP token code point check for a single byte.
pub fn isHttpTokenByte(c: u8): bool {
    return HTTP_TOKEN_LUT[c as usize] != 0;
}

/// Returns true iff `s` is non-empty and solely contains HTTP token code points.
pub fn isHttpTokenString(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (HTTP_TOKEN_LUT[s[i] as usize] == 0) return false;
    }
    return true;
}

/// WHATWG HTTP quoted-string token code point check over a UTF-8 string:
/// every Unicode scalar value must be U+0009, U+0020..=U+007E, or U+0080..=U+00FF.
pub fn isHttpQuotedStringTokenString(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b < 0x80) {
            if (b != 0x09 && (b < 0x20 || b > 0x7E)) {
                return false;
            }
            i += 1;
        } else if (b == 0xC2 || b == 0xC3) {
            // UTF-8 2-byte encoding of U+0080..=U+00FF
            if (i + 1 >= s.len) return false;
            if ((s[i + 1] & 0xC0) != 0x80) return false;
            i += 2;
        } else {
            // Code points >= U+0100 or invalid UTF-8 bytes are not HTTP quoted-string token code points
            return false;
        }
    }
    return true;
}

fn toAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) return false;
    }
    return true;
}

fn asciiEndsWithIgnoreCase(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return asciiEqlIgnoreCase(s[(s.len - suffix.len)..], suffix);
}

fn utf8SeqLen(first: u8): usize {
    if (first < 0x80) return 1;
    if ((first & 0xE0) == 0xC0) return 2;
    if ((first & 0xF0) == 0xE0) return 3;
    if ((first & 0xF8) == 0xF0) return 4;
    return 1;
}

fn appendLowerSlice(buf: *OwnedBytes, s: []const u8): bool {
    buf.ensureUnusedCapacity(s.len) catch return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        buf.appendByte(toAsciiLower(s[i])) catch return false;
    }
    return true;
}

/// Collects an HTTP quoted string with the `extract-value` flag set (WHATWG Fetch §2.2.2).
/// `pos` must point at the opening U+0022 (`"`). Advances `pos` past the closing `"` (or to `input.len`).
fn collectHttpQuotedString(input: []const u8, pos: *usize, out: *OwnedBytes): bool {
    out.clearRetainingCapacity();
    if (pos.* >= input.len || input[pos.*] != '"') return false;
    pos.* += 1; // skip opening '"'

    while (pos.* < input.len) {
        const ch = input[pos.*];
        if (ch == '"') {
            pos.* += 1;
            break;
        }
        if (ch == '\\') {
            pos.* += 1;
            if (pos.* >= input.len) {
                out.appendByte('\\') catch return false;
                break;
            }
            const seq = utf8SeqLen(input[pos.*]);
            const end = if (pos.* + seq <= input.len) pos.* + seq else input.len;
            out.appendSlice(input[pos.*..end]) catch return false;
            pos.* = end;
            continue;
        }
        out.appendByte(ch) catch return false;
        pos.* += 1;
    }
    return true;
}

struct RawTypeSubtype {
    main_type: []const u8;
    subtype: []const u8;
}

/// Zero-allocation parser for only the WHATWG MIME type & subtype essence.
fn parseRawEssence(input: []const u8): RawTypeSubtype? {
    const trimmed = trimHttpWhitespace(input);
    if (trimmed.len == 0) return null;

    let pos: usize = 0;
    while (pos < trimmed.len && trimmed[pos] != '/') {
        if (!isHttpTokenByte(trimmed[pos])) return null;
        pos += 1;
    }
    if (pos == 0 || pos >= trimmed.len) return null;
    const main_type = trimmed[0..pos];
    pos += 1; // skip '/'

    const sub_start = pos;
    while (pos < trimmed.len && trimmed[pos] != ';') {
        pos += 1;
    }
    const subtype = trimTrailingHttpWhitespace(trimmed[sub_start..pos]);
    if (!isHttpTokenString(subtype)) return null;

    return RawTypeSubtype{
        main_type: main_type,
        subtype: subtype,
    };
}

fn isJavascriptPair(main_type: []const u8, subtype: []const u8): bool {
    if (asciiEqlIgnoreCase(main_type, "text")) {
        return asciiEqlIgnoreCase(subtype, "javascript")
            || asciiEqlIgnoreCase(subtype, "ecmascript")
            || asciiEqlIgnoreCase(subtype, "javascript1.0")
            || asciiEqlIgnoreCase(subtype, "javascript1.1")
            || asciiEqlIgnoreCase(subtype, "javascript1.2")
            || asciiEqlIgnoreCase(subtype, "javascript1.3")
            || asciiEqlIgnoreCase(subtype, "javascript1.4")
            || asciiEqlIgnoreCase(subtype, "javascript1.5")
            || asciiEqlIgnoreCase(subtype, "jscript")
            || asciiEqlIgnoreCase(subtype, "livescript")
            || asciiEqlIgnoreCase(subtype, "x-ecmascript")
            || asciiEqlIgnoreCase(subtype, "x-javascript");
    }
    if (asciiEqlIgnoreCase(main_type, "application")) {
        return asciiEqlIgnoreCase(subtype, "ecmascript")
            || asciiEqlIgnoreCase(subtype, "javascript")
            || asciiEqlIgnoreCase(subtype, "x-ecmascript")
            || asciiEqlIgnoreCase(subtype, "x-javascript");
    }
    return false;
}

fn isFontPair(main_type: []const u8, subtype: []const u8): bool {
    if (asciiEqlIgnoreCase(main_type, "font")) return true;
    if (asciiEqlIgnoreCase(main_type, "application")) {
        return asciiEqlIgnoreCase(subtype, "font-cff")
            || asciiEqlIgnoreCase(subtype, "font-off")
            || asciiEqlIgnoreCase(subtype, "font-otf")
            || asciiEqlIgnoreCase(subtype, "font-sfnt")
            || asciiEqlIgnoreCase(subtype, "font-ttf")
            || asciiEqlIgnoreCase(subtype, "font-woff")
            || asciiEqlIgnoreCase(subtype, "vnd.ms-fontobject")
            || asciiEqlIgnoreCase(subtype, "vnd.ms-opentype");
    }
    return false;
}

fn isXmlPair(main_type: []const u8, subtype: []const u8): bool {
    if (asciiEndsWithIgnoreCase(subtype, "+xml")) return true;
    if (asciiEqlIgnoreCase(subtype, "xml")) {
        return asciiEqlIgnoreCase(main_type, "text")
            || asciiEqlIgnoreCase(main_type, "application");
    }
    return false;
}

fn isJsonPair(main_type: []const u8, subtype: []const u8): bool {
    if (asciiEndsWithIgnoreCase(subtype, "+json")) return true;
    if (asciiEqlIgnoreCase(subtype, "json")) {
        return asciiEqlIgnoreCase(main_type, "application")
            || asciiEqlIgnoreCase(main_type, "text");
    }
    return false;
}

fn isAudioOrVideoPair(main_type: []const u8, subtype: []const u8): bool {
    if (asciiEqlIgnoreCase(main_type, "audio") || asciiEqlIgnoreCase(main_type, "video")) {
        return true;
    }
    return asciiEqlIgnoreCase(main_type, "application") && asciiEqlIgnoreCase(subtype, "ogg");
}

/// A MIME type record parsed strictly according to WHATWG MIME Sniffing Standard §4.4.
pub struct WhatwgMimeType {
    essence_buf: OwnedBytes;
    slash_idx: usize;
    param_arena: OwnedBytes;
    params: ManagedVec<ParamSpan>;

    /// Parses `input` per WHATWG MIME Sniffing Standard §4.4.
    /// Returns `null` if `input` is not a valid MIME type.
    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): WhatwgMimeType? {
        const trimmed = trimHttpWhitespace(input);
        if (trimmed.len == 0) return null;

        // Steps 2-5: collect type up to '/'
        let pos: usize = 0;
        while (pos < trimmed.len && trimmed[pos] != '/') {
            if (!isHttpTokenByte(trimmed[pos])) return null;
            pos += 1;
        }
        if (pos == 0 || pos >= trimmed.len) return null;
        const raw_type = trimmed[0..pos];
        pos += 1; // Step 6: skip '/'

        // Steps 7-9: collect subtype up to ';', trim trailing HTTP whitespace
        const sub_start = pos;
        while (pos < trimmed.len && trimmed[pos] != ';') {
            pos += 1;
        }
        const raw_subtype = trimTrailingHttpWhitespace(trimmed[sub_start..pos]);
        if (!isHttpTokenString(raw_subtype)) return null;

        // Step 10: construct normalized essence "<type>/<subtype>" in ASCII lowercase
        let essence_buf = OwnedBytes.init(alloc);
        errdefer essence_buf.deinit();
        if (!appendLowerSlice(&essence_buf, raw_type)) return null;
        const slash_idx = essence_buf.length();
        essence_buf.appendByte('/') catch return null;
        if (!appendLowerSlice(&essence_buf, raw_subtype)) return null;

        let param_arena = OwnedBytes.init(alloc);
        errdefer param_arena.deinit();
        let params = ManagedVec<ParamSpan>.init(alloc);
        errdefer params.deinit();

        let scratch_val = OwnedBytes.init(alloc);
        defer scratch_val.deinit();

        // Step 11: parse parameters
        while (pos < trimmed.len) {
            // 11.1: advance past ';'
            pos += 1;

            // 11.2: skip leading HTTP whitespace
            while (pos < trimmed.len && isHttpWhitespace(trimmed[pos])) {
                pos += 1;
            }

            // 11.3: collect parameterName until ';' or '='
            const name_start = pos;
            while (pos < trimmed.len && trimmed[pos] != ';' && trimmed[pos] != '=') {
                pos += 1;
            }
            const raw_name = trimmed[name_start..pos];

            // 11.5: if ';' continue; if '=' advance past '='
            if (pos < trimmed.len) {
                if (trimmed[pos] == ';') {
                    continue;
                }
                pos += 1; // skip '='
            }

            // 11.6: if past end, break
            if (pos >= trimmed.len) {
                break;
            }

            // 11.7-11.9: parse parameterValue
            let val_slice: []const u8 = "";
            if (trimmed[pos] == '"') {
                // 11.8: collect HTTP quoted string with extract-value flag
                if (!collectHttpQuotedString(trimmed, &pos, &scratch_val)) {
                    return null;
                }
                // Collect remaining code points up to ';' (discard trailing junk after closing quote)
                while (pos < trimmed.len && trimmed[pos] != ';') {
                    pos += 1;
                }
                val_slice = scratch_val.asSlice();
            } else {
                // 11.9: unquoted value up to ';', trim trailing HTTP whitespace only
                const val_start = pos;
                while (pos < trimmed.len && trimmed[pos] != ';') {
                    pos += 1;
                }
                val_slice = trimTrailingHttpWhitespace(trimmed[val_start..pos]);
                if (val_slice.len == 0) {
                    continue;
                }
            }

            // 11.10: validate parameterName, parameterValue, and check duplicates
            if (!isHttpTokenString(raw_name)) {
                continue;
            }
            if (!isHttpQuotedStringTokenString(val_slice)) {
                continue;
            }

            // Duplicate check (case-insensitive against already-lowercased stored names)
            let is_dup = false;
            const arena_slice = param_arena.asSlice();
            for (sp of params.asSlice()) {
                const existing = arena_slice[sp.name_start .. sp.name_start + sp.name_len];
                if (asciiEqlIgnoreCase(existing, raw_name)) {
                    is_dup = true;
                    break;
                }
            }
            if (is_dup) {
                continue;
            }

            // Store lowercased name and extracted value into param_arena
            const stored_name_start = param_arena.length();
            if (!appendLowerSlice(&param_arena, raw_name)) return null;
            const stored_name_len = raw_name.len;

            const stored_val_start = param_arena.length();
            param_arena.appendSlice(val_slice) catch return null;
            const stored_val_len = val_slice.len;

            params.push(ParamSpan{
                name_start: stored_name_start,
                name_len: stored_name_len,
                val_start: stored_val_start,
                val_len: stored_val_len,
            }) catch return null;
        }

        return WhatwgMimeType{
            essence_buf: essence_buf,
            slash_idx: slash_idx,
            param_arena: param_arena,
            params: params,
        };
    }

    /// Releases all memory owned by this WhatwgMimeType.
    pub fn deinit(*_) {
        _.essence_buf.deinit();
        _.param_arena.deinit();
        _.params.deinit();
        _.slash_idx = 0;
    }

    /// Lower-case MIME top-level type (e.g. `"text"`).
    pub fn typeName(): []const u8 {
        const s = _.essence_buf.asSlice();
        if (_.slash_idx > s.len) return "";
        return s[0.._.slash_idx];
    }

    /// Lower-case MIME subtype (e.g. `"html"`).
    pub fn subtypeName(): []const u8 {
        const s = _.essence_buf.asSlice();
        if (_.slash_idx + 1 > s.len) return "";
        return s[(_.slash_idx + 1)..];
    }

    /// Lower-case `"type/subtype"` MIME essence.
    pub fn essence(): []const u8 {
        return _.essence_buf.asSlice();
    }

    /// Number of valid parameters retained in insertion order.
    pub fn paramCount(): usize {
        return _.params.length();
    }

    /// Returns the parameter at `index`, or `null` if out of bounds.
    pub fn paramAt(index: usize): WhatwgMimeParam? {
        const sp = _.params.get(index) ?? return null;
        const arena = _.param_arena.asSlice();
        return WhatwgMimeParam{
            name: arena[sp.name_start .. sp.name_start + sp.name_len],
            value: arena[sp.val_start .. sp.val_start + sp.val_len],
        };
    }

    /// ASCII case-insensitive parameter lookup.
    pub fn getParam(name: []const u8): ([]const u8)? {
        const arena = _.param_arena.asSlice();
        for (sp of _.params.asSlice()) {
            const p_name = arena[sp.name_start .. sp.name_start + sp.name_len];
            if (asciiEqlIgnoreCase(p_name, name)) {
                return arena[sp.val_start .. sp.val_start + sp.val_len];
            }
        }
        return null;
    }

    /// Returns true if a parameter with the given ASCII case-insensitive name exists.
    pub fn hasParam(name: []const u8): bool {
        return _.getParam(name) != null;
    }

    /// Convenience helper for the `"charset"` parameter.
    pub fn charset(): ([]const u8)? {
        return _.getParam("charset");
    }

    /// Sets a parameter value without changing its position, or appends it if absent.
    /// Validates `name` as an HTTP token and `value` as an HTTP quoted-string token.
    pub fn setParam(*_, name: []const u8, value: []const u8): bool {
        if (!isHttpTokenString(name) || !isHttpQuotedStringTokenString(value)) {
            return false;
        }
        const arena = _.param_arena.asSlice();
        let i: usize = 0;
        const n = _.params.length();
        while (i < n) : (i += 1) {
            if (sp := _.params.atMut(i)) {
                const p_name = arena[sp.name_start .. sp.name_start + sp.name_len];
                if (asciiEqlIgnoreCase(p_name, name)) {
                    const new_val_start = _.param_arena.length();
                    _.param_arena.appendSlice(value) catch return false;
                    sp.val_start = new_val_start;
                    sp.val_len = value.len;
                    return true;
                }
            }
        }

        const stored_name_start = _.param_arena.length();
        if (!appendLowerSlice(&_.param_arena, name)) return false;
        const stored_val_start = _.param_arena.length();
        _.param_arena.appendSlice(value) catch return false;
        _.params.push(ParamSpan{
            name_start: stored_name_start,
            name_len: name.len,
            val_start: stored_val_start,
            val_len: value.len,
        }) catch return false;
        return true;
    }

    /// Removes a parameter by ASCII case-insensitive name while preserving the order of remaining parameters.
    pub fn deleteParam(*_, name: []const u8): bool {
        const arena = _.param_arena.asSlice();
        const n = _.params.length();
        let found_idx: usize? = null;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (sp := _.params.get(i)) {
                const p_name = arena[sp.name_start .. sp.name_start + sp.name_len];
                if (asciiEqlIgnoreCase(p_name, name)) {
                    found_idx = i;
                    break;
                }
            }
        }
        const idx = found_idx ?? return false;
        let slice = _.params.asMutSlice();
        let j = idx;
        while (j + 1 < n) : (j += 1) {
            slice[j] = slice[j + 1];
        }
        * = _.params.pop();
        return true;
    }

    /// Serializes per WHATWG MIME Sniffing Standard §4.5 into an owned RAII `OwnedBytes`.
    pub fn serialize(alloc: std.mem.Allocator): OwnedBytes ! WhatwgMimeError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice(_.essence_buf.asSlice()) catch return WhatwgMimeError.OutOfMemory;
        const arena = _.param_arena.asSlice();
        for (sp of _.params.asSlice()) {
            const p_name = arena[sp.name_start .. sp.name_start + sp.name_len];
            const p_val = arena[sp.val_start .. sp.val_start + sp.val_len];

            out.appendByte(';') catch return WhatwgMimeError.OutOfMemory;
            out.appendSlice(p_name) catch return WhatwgMimeError.OutOfMemory;
            out.appendByte('=') catch return WhatwgMimeError.OutOfMemory;

            if (isHttpTokenString(p_val)) {
                out.appendSlice(p_val) catch return WhatwgMimeError.OutOfMemory;
            } else {
                out.appendByte('"') catch return WhatwgMimeError.OutOfMemory;
                for (ch of p_val) {
                    if (ch == '"' || ch == '\\') {
                        out.appendByte('\\') catch return WhatwgMimeError.OutOfMemory;
                    }
                    out.appendByte(ch) catch return WhatwgMimeError.OutOfMemory;
                }
                out.appendByte('"') catch return WhatwgMimeError.OutOfMemory;
            }
        }
        return out;
    }

    /// Serializes per WHATWG §4.5 into a caller-provided fixed buffer, returning bytes written.
    pub fn serializeToBuf(out: []u8): usize {
        let pos: usize = 0;
        const ess = _.essence_buf.asSlice();
        pos = copyTrunc(out, pos, ess);

        const arena = _.param_arena.asSlice();
        for (sp of _.params.asSlice()) {
            const p_name = arena[sp.name_start .. sp.name_start + sp.name_len];
            const p_val = arena[sp.val_start .. sp.val_start + sp.val_len];
            pos = pushByteTrunc(out, pos, ';');
            pos = copyTrunc(out, pos, p_name);
            pos = pushByteTrunc(out, pos, '=');
            if (isHttpTokenString(p_val)) {
                pos = copyTrunc(out, pos, p_val);
            } else {
                pos = pushByteTrunc(out, pos, '"');
                for (ch of p_val) {
                    if (ch == '"' || ch == '\\') {
                        pos = pushByteTrunc(out, pos, '\\');
                    }
                    pos = pushByteTrunc(out, pos, ch);
                }
                pos = pushByteTrunc(out, pos, '"');
            }
        }
        return pos;
    }

    // ---- WHATWG MIME Sniffing §4.6 Group Predicates ----

    pub fn isHtml(): bool {
        return std.mem.eql(u8, _.essence(), "text/html");
    }

    pub fn isXml(): bool {
        return isXmlPair(_.typeName(), _.subtypeName());
    }

    pub fn isJavascript(): bool {
        return isJavascriptPair(_.typeName(), _.subtypeName());
    }

    pub fn isJson(): bool {
        return isJsonPair(_.typeName(), _.subtypeName());
    }

    pub fn isFont(): bool {
        return isFontPair(_.typeName(), _.subtypeName());
    }

    pub fn isImage(): bool {
        return std.mem.eql(u8, _.typeName(), "image");
    }

    pub fn isAudioOrVideo(): bool {
        return isAudioOrVideoPair(_.typeName(), _.subtypeName());
    }

    pub fn isCss(): bool {
        return std.mem.eql(u8, _.essence(), "text/css");
    }

    pub fn isZipBased(): bool {
        return std.mem.eql(u8, _.essence(), "application/zip")
            || asciiEndsWithIgnoreCase(_.subtypeName(), "+zip");
    }

    pub fn isArchive(): bool {
        const ess = _.essence();
        return std.mem.eql(u8, ess, "application/x-rar-compressed")
            || std.mem.eql(u8, ess, "application/zip")
            || std.mem.eql(u8, ess, "application/x-gzip");
    }
}

fn copyTrunc(out: []u8, pos: usize, src: []const u8): usize {
    if (pos >= out.len || src.len == 0) return pos;
    const avail = out.len - pos;
    const n = if (src.len < avail) src.len else avail;
    @memcpy(out[pos .. pos + n], src[0..n]);
    return pos + n;
}

fn pushByteTrunc(out: []u8, pos: usize, b: u8): usize {
    if (pos >= out.len) return pos;
    out[pos] = b;
    return pos + 1;
}

// ============================================================================
// Top-level WHATWG Convenience Functions
// ============================================================================

/// Parses a MIME type string per WHATWG MIME Sniffing Standard §4.4.
pub fn parseWhatwgMime(alloc: std.mem.Allocator, input: []const u8): WhatwgMimeType? {
    return WhatwgMimeType.parse(alloc, input);
}

/// Parses and immediately serializes `input` per WHATWG §4.4 + §4.5.
/// Returns `null` if `input` fails to parse.
pub fn serializeWhatwgMime(alloc: std.mem.Allocator, input: []const u8): OwnedBytes? {
    let mt = WhatwgMimeType.parse(alloc, input) ?? return null;
    defer mt.deinit();
    return mt.serialize(alloc) catch return null;
}

/// Returns the normalized `"type/subtype"` essence of a valid WHATWG MIME string.
pub fn essence(alloc: std.mem.Allocator, input: []const u8): OwnedBytes? {
    const raw = parseRawEssence(input) ?? return null;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (!appendLowerSlice(&out, raw.main_type)) return null;
    out.appendByte('/') catch return null;
    if (!appendLowerSlice(&out, raw.subtype)) return null;
    return out;
}

/// Alias for `essence`.
pub fn whatwgMimeEssence(alloc: std.mem.Allocator, input: []const u8): OwnedBytes? {
    return essence(alloc, input);
}

/// Returns one parsed MIME parameter by ASCII case-insensitive name.
pub fn whatwgMimeParam(alloc: std.mem.Allocator, input: []const u8, name: []const u8): OwnedBytes? {
    let mt = WhatwgMimeType.parse(alloc, input) ?? return null;
    defer mt.deinit();
    const val = mt.getParam(name) ?? return null;
    return OwnedBytes.fromSlice(alloc, val) catch return null;
}

/// Returns the parsed `"charset"` MIME parameter if present.
pub fn whatwgMimeCharset(alloc: std.mem.Allocator, input: []const u8): OwnedBytes? {
    return whatwgMimeParam(alloc, input, "charset");
}

/// Normalizes a Blob/File Web API MIME type string:
/// returns empty if `raw` is empty or contains any byte outside `0x20..=0x7E`;
/// otherwise returns ASCII-lowercased `raw`.
pub fn normalizeWebApiMimeType(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes ! WhatwgMimeError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (raw.len == 0) return out;
    for (b of raw) {
        if (b < 0x20 || b > 0x7E) {
            return out;
        }
    }
    if (!appendLowerSlice(&out, raw)) return WhatwgMimeError.OutOfMemory;
    return out;
}

// ============================================================================
// Zero-Allocation WHATWG §4.6 Classification Helpers on Raw MIME Strings
// ============================================================================

pub fn isHtml(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return asciiEqlIgnoreCase(raw.main_type, "text")
        && asciiEqlIgnoreCase(raw.subtype, "html");
}

pub fn isXml(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return isXmlPair(raw.main_type, raw.subtype);
}

pub fn isDomParserXml(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    if (asciiEqlIgnoreCase(raw.main_type, "text")) {
        return asciiEqlIgnoreCase(raw.subtype, "xml");
    }
    if (asciiEqlIgnoreCase(raw.main_type, "application")) {
        return asciiEqlIgnoreCase(raw.subtype, "xml")
            || asciiEqlIgnoreCase(raw.subtype, "xhtml+xml");
    }
    if (asciiEqlIgnoreCase(raw.main_type, "image")) {
        return asciiEqlIgnoreCase(raw.subtype, "svg+xml");
    }
    return false;
}

pub fn isJavascript(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return isJavascriptPair(raw.main_type, raw.subtype);
}

pub fn isJson(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return isJsonPair(raw.main_type, raw.subtype);
}

pub fn isFont(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return isFontPair(raw.main_type, raw.subtype);
}

pub fn isImage(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return asciiEqlIgnoreCase(raw.main_type, "image");
}

pub fn isAudioOrVideo(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return isAudioOrVideoPair(raw.main_type, raw.subtype);
}

pub fn isCss(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return asciiEqlIgnoreCase(raw.main_type, "text")
        && asciiEqlIgnoreCase(raw.subtype, "css");
}

pub fn isTextMime(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return asciiEqlIgnoreCase(raw.main_type, "text");
}

pub fn isWebAssembly(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return asciiEqlIgnoreCase(raw.main_type, "application")
        && asciiEqlIgnoreCase(raw.subtype, "wasm");
}

pub fn isZipBased(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    return (asciiEqlIgnoreCase(raw.main_type, "application") && asciiEqlIgnoreCase(raw.subtype, "zip"))
        || asciiEndsWithIgnoreCase(raw.subtype, "+zip");
}

pub fn isArchive(input: []const u8): bool {
    const raw = parseRawEssence(input) ?? return false;
    if (!asciiEqlIgnoreCase(raw.main_type, "application")) return false;
    return asciiEqlIgnoreCase(raw.subtype, "x-rar-compressed")
        || asciiEqlIgnoreCase(raw.subtype, "zip")
        || asciiEqlIgnoreCase(raw.subtype, "x-gzip");
}

// ============================================================================
// Fetch "extract a MIME type" Algorithm (from Content-Type header values)
// ============================================================================

/// Implements Fetch's "extract a MIME type" over a pre-combined `Content-Type` header string.
/// Splits on unquoted commas, ignores invalid MIME types and `*/*`, and preserves charset
/// when consecutive valid values share the same essence and the later value omits `charset`.
pub fn extractFromCombinedHeader(alloc: std.mem.Allocator, combined: []const u8): WhatwgMimeType? {
    let last_essence = OwnedBytes.init(alloc);
    defer last_essence.deinit();
    let has_essence = false;

    let saved_charset = OwnedBytes.init(alloc);
    defer saved_charset.deinit();
    let has_charset = false;

    let result: WhatwgMimeType? = null;

    let quoted = false;
    let escaped = false;
    let seg_start: usize = 0;
    let i: usize = 0;

    while (i <= combined.len) : (i += 1) {
        let is_split = (i == combined.len);
        if (!is_split) {
            const ch = combined[i];
            if (escaped) {
                escaped = false;
            } else if (quoted && ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                quoted = !quoted;
            } else if (ch == ',' && !quoted) {
                is_split = true;
            }
        }

        if (!is_split) continue;

        const segment = combined[seg_start..i];
        seg_start = i + 1;

        let parsed = WhatwgMimeType.parse(alloc, segment) ?? continue;
        const parsed_ess = parsed.essence();
        if (std.mem.eql(u8, parsed_ess, "*/*")) {
            parsed.deinit();
            continue;
        }

        if (!has_essence || !std.mem.eql(u8, last_essence.asSlice(), parsed_ess)) {
            last_essence.clearRetainingCapacity();
            last_essence.appendSlice(parsed_ess) catch {
                parsed.deinit();
                if (*prev := result) { prev.deinit(); }
                return null;
            };
            has_essence = true;

            saved_charset.clearRetainingCapacity();
            if (cs := parsed.charset()) {
                saved_charset.appendSlice(cs) catch {
                    parsed.deinit();
                    if (*prev := result) { prev.deinit(); }
                    return null;
                };
                has_charset = true;
            } else {
                has_charset = false;
            }
        } else if (parsed.charset() == null && has_charset) {
            * = parsed.setParam("charset", saved_charset.asSlice());
        }

        if (*prev := result) {
            prev.deinit();
        }
        result = parsed;
    }

    return result;
}

/// Implements Fetch's "extract a MIME type" over multiple `Content-Type` header values.
/// Combines fields with `", "` before splitting so quoted strings (including unterminated ones)
/// can span header lines per Fetch §2.2.4 / `moli-web-mime`.
pub fn extractFromHeaderValues(
    alloc: std.mem.Allocator,
    values: []const []const u8,
): WhatwgMimeType? {
    if (values.len == 0) return null;
    if (values.len == 1) {
        return extractFromCombinedHeader(alloc, values[0]);
    }

    let combined = OwnedBytes.init(alloc);
    defer combined.deinit();

    let idx: usize = 0;
    while (idx < values.len) : (idx += 1) {
        if (idx > 0) {
            combined.appendSlice(", ") catch return null;
        }
        combined.appendSlice(values[idx]) catch return null;
    }
    return extractFromCombinedHeader(alloc, combined.asSlice());
}

// ============================================================================
// Chromium Network-Layer Response Content-Type Parser (moli-content-type/response.rs)
// ============================================================================

fn isHttpLws(b: u8): bool {
    return b == ' ' || b == '\t';
}

fn skipHttpLws(bytes: []const u8, start: usize): usize {
    let off = start;
    while (off < bytes.len && isHttpLws(bytes[off])) {
        off += 1;
    }
    return off;
}

fn trimTrailingHttpLws(bytes: []const u8, start: usize, end: usize): usize {
    let e = end;
    while (e > start && isHttpLws(bytes[e - 1])) {
        e -= 1;
    }
    return e;
}

fn trimHttpLwsSlice(s: []const u8): []const u8 {
    let a: usize = 0;
    let b: usize = s.len;
    while (a < b && isHttpLws(s[a])) { a += 1; }
    while (b > a && isHttpLws(s[b - 1])) { b -= 1; }
    return s[a..b];
}

/// A response `Content-Type` parsed with Chromium network-layer tolerances.
pub struct ResponseContentType {
    mime_buf: OwnedBytes;
    charset_buf: OwnedBytes;
    has_charset: bool;
    boundary_buf: OwnedBytes;
    has_boundary: bool;

    pub fn deinit(*_) {
        _.mime_buf.deinit();
        _.charset_buf.deinit();
        _.boundary_buf.deinit();
        _.has_charset = false;
        _.has_boundary = false;
    }

    pub fn mimeType(): []const u8 {
        return _.mime_buf.asSlice();
    }

    pub fn charset(): ([]const u8)? {
        if (!_.has_charset) return null;
        return _.charset_buf.asSlice();
    }

    pub fn boundary(): ([]const u8)? {
        if (!_.has_boundary) return null;
        return _.boundary_buf.asSlice();
    }
}

/// Parses a raw HTTP response `Content-Type` field matching Chromium's
/// `net::HttpUtil::ParseContentType` tolerances.
pub fn parseResponseContentType(
    alloc: std.mem.Allocator,
    input: []const u8,
): ResponseContentType? {
    if (std.mem.eql(u8, input, "*/*")) return null;

    const input_len = input.len;
    const type_start = skipHttpLws(input, 0);
    let type_end = type_start;
    while (type_end < input_len) : (type_end += 1) {
        const b = input[type_end];
        if (isHttpLws(b) || b == ';' || b == '(') break;
    }

    let slash: usize? = null;
    let s_i: usize = 0;
    while (s_i < input_len) : (s_i += 1) {
        if (input[s_i] == '/') {
            slash = s_i;
            break;
        }
    }
    const sl = slash ?? return null;
    if (sl > type_end) return null;

    let mime_buf = OwnedBytes.init(alloc);
    errdefer mime_buf.deinit();
    if (!appendLowerSlice(&mime_buf, input[type_start..type_end])) return null;

    let charset_buf = OwnedBytes.init(alloc);
    errdefer charset_buf.deinit();
    let has_charset = false;

    let boundary_buf = OwnedBytes.init(alloc);
    errdefer boundary_buf.deinit();
    let has_boundary = false;

    let val_tmp = OwnedBytes.init(alloc);
    defer val_tmp.deinit();

    let offset = type_end;
    while (offset < input_len && input[offset] != ';') : (offset += 1) {}

    while (offset < input_len) {
        offset = skipHttpLws(input, offset + 1);
        const name_start = offset;
        let delim: usize? = null;
        let d_i = offset;
        while (d_i < input_len) : (d_i += 1) {
            if (input[d_i] == ';' || input[d_i] == '=') {
                delim = d_i;
                break;
            }
        }
        const del = delim ?? break;
        offset = del;
        if (input[offset] == ';') continue;

        const name = input[name_start..offset];
        offset = skipHttpLws(input, offset + 1);
        if (offset >= input_len || input[offset] == ';') continue;

        let value_slice: []const u8 = "";
        if (input[offset] == '"') {
            val_tmp.clearRetainingCapacity();
            offset += 1;
            while (offset < input_len && input[offset] != '"') {
                if (input[offset] == '\\' && offset + 1 < input_len) {
                    offset += 1;
                }
                const seq = utf8SeqLen(input[offset]);
                const end = if (offset + seq <= input_len) offset + seq else input_len;
                val_tmp.appendSlice(input[offset..end]) catch return null;
                offset = end;
            }
            while (offset < input_len && input[offset] != ';') : (offset += 1) {}
            value_slice = val_tmp.asSlice();
        } else {
            const val_start = offset;
            while (offset < input_len && input[offset] != ';') : (offset += 1) {}
            const val_end = trimTrailingHttpLws(input, val_start, offset);
            value_slice = input[val_start..val_end];
        }

        if (!has_charset && asciiEqlIgnoreCase(name, "charset")) {
            const trimmed_cs = trimHttpLwsSlice(value_slice);
            if (!appendLowerSlice(&charset_buf, trimmed_cs)) return null;
            has_charset = true;
        } else if (!has_boundary && asciiEqlIgnoreCase(name, "boundary")) {
            const trimmed_b = trimHttpLwsSlice(value_slice);
            boundary_buf.appendSlice(trimmed_b) catch return null;
            has_boundary = true;
        }
    }

    return ResponseContentType{
        mime_buf: mime_buf,
        charset_buf: charset_buf,
        has_charset: has_charset,
        boundary_buf: boundary_buf,
        has_boundary: has_boundary,
    };
}
