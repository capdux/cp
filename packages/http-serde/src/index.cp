// Source: crates.io/http-serde@2.1.1 (https://gitlab.com/kornelski/http-serde, Apache-2.0 OR MIT) | Upstream LOC: 569 -> CP LOC: 646 (113.5%)
//
// Serializers and deserializers for `http` types:
// - `HeaderMap` (single string or multi-value array in human-readable mode; byte-arrays in binary mode)
// - `StatusCode` (u16 in 100..1000)
// - `Method` (HTTP token string)
// - `Uri` & `Authority` (string representation)
// - `Version` ("HTTP/0.9" .. "HTTP/3.0")
// - `option` variants for all 6 types (`null` <-> `null`)

import { trim, isSpace } from "cap:ascii";
import {
    HeaderMap,
    HeaderName,
    HeaderNameResult,
    HeaderValue,
    HeaderValueResult,
    HeaderValueStrResult,
    StatusCode,
    Method,
    MethodResult,
    Uri,
    UriResult,
    Authority,
    AuthorityResult,
    Version,
    HttpVersionKind,
} from "../../http/src/index.cp";

export {
    HeaderMap,
    HeaderName,
    HeaderValue,
    StatusCode,
    Method,
    Uri,
    Authority,
    Version,
    HttpVersionKind,
};

const std = @import("std");

/// Error status returned by `http-serde` serialization and deserialization routines.
pub enum SerdeErrorKind {
    None,
    BufferTooSmall,
    InvalidJson,
    UnexpectedToken,
    InvalidStatusCode,
    InvalidMethod,
    InvalidUri,
    InvalidAuthority,
    InvalidVersion,
    InvalidHeaderName,
    InvalidHeaderValue,
}

/// Serialization result holding a slice into the caller's output buffer.
pub struct SerResult {
    ok: bool;
    err: SerdeErrorKind = SerdeErrorKind.None;
    data: []const u8 = "";

    pub static fn success(slice: []const u8): SerResult {
        return SerResult{ ok: true, err: SerdeErrorKind.None, data: slice };
    }

    pub static fn fail(kind: SerdeErrorKind): SerResult {
        return SerResult{ ok: false, err: kind, data: "" };
    }
}

/// Generic deserialization result.
pub struct DeResult<T> {
    ok: bool;
    err: SerdeErrorKind = SerdeErrorKind.None;
    value: T = undefined;

    pub static fn success(v: T): DeResult<T> {
        return DeResult<T>{ ok: true, err: SerdeErrorKind.None, value: v };
    }

    pub static fn fail(kind: SerdeErrorKind): DeResult<T> {
        return DeResult<T>{ ok: false, err: kind, value: undefined };
    }
}

/// Zero-heap JSON/wire serializer buffer writer.
pub struct Serializer {
    out: []u8;
    pos: usize = 0;
    human_readable: bool = true;

    pub static fn init(out: []u8, human_readable: bool): Serializer {
        return Serializer{ out: out, pos: 0, human_readable: human_readable };
    }

    pub fn isHumanReadable(): bool {
        return _.human_readable;
    }

    pub fn written(): []const u8 {
        return _.out[0.._.pos];
    }

    pub fn writeByte(*_, b: u8): bool {
        if (_.pos >= _.out.len) return false;
        _.out[_.pos] = b;
        _.pos += 1;
        return true;
    }

    pub fn writeRaw(*_, s: []const u8): bool {
        if (_.pos + s.len > _.out.len) return false;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            _.out[_.pos + i] = s[i];
        }
        _.pos += s.len;
        return true;
    }

    pub fn writeU16(*_, val: u16): bool {
        let tmp: [8]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return false;
        return _.writeRaw(s);
    }

    pub fn writeU8(*_, val: u8): bool {
        let tmp: [4]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return false;
        return _.writeRaw(s);
    }

    /// Writes a JSON-escaped string (`"..."`).
    pub fn writeJsonString(*_, s: []const u8): bool {
        if (!_.writeByte('"')) return false;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const c = s[i];
            if (c == '"') {
                if (!_.writeRaw("\\\"")) return false;
            } else if (c == '\\') {
                if (!_.writeRaw("\\\\")) return false;
            } else if (c == '\n') {
                if (!_.writeRaw("\\n")) return false;
            } else if (c == '\r') {
                if (!_.writeRaw("\\r")) return false;
            } else if (c == '\t') {
                if (!_.writeRaw("\\t")) return false;
            } else if (c < 0x20) {
                let esc: [6]u8 = undefined;
                const hex = std.fmt.bufPrint(esc[0..], "\\u00{x:0>2}", .{c}) catch return false;
                if (!_.writeRaw(hex)) return false;
            } else {
                if (!_.writeByte(c)) return false;
            }
        }
        return _.writeByte('"');
    }

    /// Writes a raw byte array as a JSON array of unsigned bytes (`[b0,b1,...]`).
    pub fn writeByteArray(*_, bytes: []const u8): bool {
        if (!_.writeByte('[')) return false;
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            if (i > 0 && !_.writeByte(',')) return false;
            if (!_.writeU8(bytes[i])) return false;
        }
        return _.writeByte(']');
    }

    pub fn writeNull(*_): bool {
        return _.writeRaw("null");
    }
}

/// Zero-heap JSON/wire deserializer cursor.
pub struct Deserializer {
    src: []const u8;
    pos: usize = 0;
    human_readable: bool = true;

    pub static fn init(src: []const u8, human_readable: bool): Deserializer {
        return Deserializer{ src: src, pos: 0, human_readable: human_readable };
    }

    pub fn isHumanReadable(): bool {
        return _.human_readable;
    }

    pub fn skipWs(*_) {
        while (_.pos < _.src.len && isSpace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    pub fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    pub fn consumeByte(*_, expected: u8): bool {
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == expected) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    pub fn consumeNull(*_): bool {
        _.skipWs();
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
            _.pos += 4;
            return true;
        }
        return false;
    }

    /// Parses a JSON string into `scratch` and returns the unescaped slice.
    pub fn parseJsonString(*_, scratch: []u8): ([]const u8)? {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return null;
        _.pos += 1;
        let out_pos: usize = 0;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return scratch[0..out_pos];
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) return null;
                const esc = _.src[_.pos];
                _.pos += 1;
                const decoded: u8 = switch (esc) {
                    '"' => '"',
                    '\\' => '\\',
                    '/' => '/',
                    'n' => '\n',
                    'r' => '\r',
                    't' => '\t',
                    'b' => 0x08,
                    'f' => 0x0C,
                    else => esc,
                };
                if (out_pos >= scratch.len) return null;
                scratch[out_pos] = decoded;
                out_pos += 1;
            } else {
                if (out_pos >= scratch.len) return null;
                scratch[out_pos] = c;
                out_pos += 1;
            }
        }
        return null;
    }

    /// Parses a JSON byte array (`[b0, b1, ...]`) into `scratch`.
    pub fn parseByteArray(*_, scratch: []u8): ([]const u8)? {
        if (!_.consumeByte('[')) return null;
        let out_pos: usize = 0;
        _.skipWs();
        if (_.peek() == ']') {
            _.pos += 1;
            return scratch[0..0];
        }
        while (true) {
            const n = _.parseI64() ?? return null;
            if (n < 0 || n > 255) return null;
            if (out_pos >= scratch.len) return null;
            scratch[out_pos] = n as u8;
            out_pos += 1;
            _.skipWs();
            if (_.consumeByte(',')) continue;
            if (_.consumeByte(']')) return scratch[0..out_pos];
            return null;
        }
    }

    /// Parses an integer (positive or negative) from the current cursor.
    pub fn parseI64(*_): i64? {
        _.skipWs();
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        if (_.src[_.pos] == '-') _.pos += 1;
        const digit_start = _.pos;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == digit_start) return null;
        return std.fmt.parseInt(i64, _.src[start.._.pos], 10) catch null;
    }
}

// ============================================================================
// 1. header_map: Serialize & Deserialize `http::HeaderMap`
// ============================================================================

/// Serializes `HeaderMap` into `out`.
/// In human-readable mode, single-value headers serialize as a JSON string and
/// multi-value headers serialize as a JSON array of strings.
/// In non-human-readable mode, each header maps to an array of raw byte arrays.
pub fn serializeHeaderMap(headers: HeaderMap, out: []u8, human_readable: bool): SerResult {
    let ser = Serializer.init(out, human_readable);
    if (!ser.writeByte('{')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);

    let vals_buf: [32]HeaderValue = undefined;
    let first_key = true;
    let i: usize = 0;
    while (i < headers.entries_len) : (i += 1) {
        const key = headers.entries[i].key;
        const count = headers.getAllInto(key, vals_buf[0..]);
        if (!first_key && !ser.writeByte(',')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
        first_key = false;

        if (!ser.writeJsonString(key.asStr())) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
        if (!ser.writeByte(':')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);

        if (human_readable) {
            if (count == 1) {
                match (vals_buf[0].toStr()) {
                    HeaderValueStrResult.Ok(s) => {
                        if (!ser.writeJsonString(s)) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
                    },
                    HeaderValueStrResult.Err(_) => {
                        if (!ser.writeRaw("[]")) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
                    },
                }
            } else {
                if (!ser.writeByte('[')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
                let first_val = true;
                let j: usize = 0;
                while (j < count) : (j += 1) {
                    match (vals_buf[j].toStr()) {
                        HeaderValueStrResult.Ok(s) => {
                            if (!first_val && !ser.writeByte(',')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
                            first_val = false;
                            if (!ser.writeJsonString(s)) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
                        },
                        HeaderValueStrResult.Err(_) => {},
                    }
                }
                if (!ser.writeByte(']')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
            }
        } else {
            if (!ser.writeByte('[')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
            let j: usize = 0;
            while (j < count) : (j += 1) {
                if (j > 0 && !ser.writeByte(',')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
                if (!ser.writeByteArray(vals_buf[j].asBytes())) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
            }
            if (!ser.writeByte(']')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
        }
    }

    if (!ser.writeByte('}')) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

fn insertSingleHeader(map: *HeaderMap, key_bytes: []const u8, val_bytes: []const u8): SerdeErrorKind {
    const hname = match (HeaderName.fromBytes(key_bytes)) {
        HeaderNameResult.Ok(n) => n,
        HeaderNameResult.Err(_) => return SerdeErrorKind.InvalidHeaderName,
    };
    const hval = match (HeaderValue.fromBytes(val_bytes)) {
        HeaderValueResult.Ok(v) => v,
        HeaderValueResult.Err(_) => return SerdeErrorKind.InvalidHeaderValue,
    };
    * = map.insert(hname, hval);
    return SerdeErrorKind.None;
}

fn appendHeaderVal(map: *HeaderMap, hname: HeaderName, val_bytes: []const u8): SerdeErrorKind {
    const hval = match (HeaderValue.fromBytes(val_bytes)) {
        HeaderValueResult.Ok(v) => v,
        HeaderValueResult.Err(_) => return SerdeErrorKind.InvalidHeaderValue,
    };
    * = map.append(hname, hval);
    return SerdeErrorKind.None;
}

/// Deserializes a `HeaderMap` from JSON or wire representation.
pub fn deserializeHeaderMap(src: []const u8, human_readable: bool): DeResult<HeaderMap> {
    let de = Deserializer.init(src, human_readable);
    if (!de.consumeByte('{')) return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);

    let map = HeaderMap.new();
    de.skipWs();
    if (de.consumeByte('}')) return DeResult<HeaderMap>.success(map);

    let key_buf: [256]u8 = undefined;
    let val_buf: [1024]u8 = undefined;

    while (true) {
        const key_str = de.parseJsonString(key_buf[0..]) ?? return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
        if (!de.consumeByte(':')) return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
        de.skipWs();

        const next_ch = de.peek() ?? return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
        if (next_ch == '"') {
            const val_str = de.parseJsonString(val_buf[0..]) ?? return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
            const err = insertSingleHeader(&map, key_str, val_str);
            if (err != SerdeErrorKind.None) return DeResult<HeaderMap>.fail(err);
        } else if (next_ch == '[') {
            * = de.consumeByte('[');
            de.skipWs();
            const hname = match (HeaderName.fromBytes(key_str)) {
                HeaderNameResult.Ok(n) => n,
                HeaderNameResult.Err(_) => return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidHeaderName),
            };
            if (!de.consumeByte(']')) {
                while (true) {
                    de.skipWs();
                    const el_ch = de.peek() ?? return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
                    const raw_bytes = if (el_ch == '"')
                        (de.parseJsonString(val_buf[0..]) ?? return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson))
                    else
                        (de.parseByteArray(val_buf[0..]) ?? return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson));
                    const err = appendHeaderVal(&map, hname, raw_bytes);
                    if (err != SerdeErrorKind.None) return DeResult<HeaderMap>.fail(err);
                    de.skipWs();
                    if (de.consumeByte(',')) continue;
                    if (de.consumeByte(']')) break;
                    return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
                }
            }
        } else {
            return DeResult<HeaderMap>.fail(SerdeErrorKind.UnexpectedToken);
        }

        de.skipWs();
        if (de.consumeByte(',')) continue;
        if (de.consumeByte('}')) return DeResult<HeaderMap>.success(map);
        return DeResult<HeaderMap>.fail(SerdeErrorKind.InvalidJson);
    }
}

// ============================================================================
// 2. status_code: Serialize & Deserialize `http::StatusCode`
// ============================================================================

/// Serializes `StatusCode` as a `u16` integer.
pub fn serializeStatusCode(status: StatusCode, out: []u8): SerResult {
    let ser = Serializer.init(out, true);
    if (!ser.writeU16(status.asU16())) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

/// Deserializes `StatusCode` from an integer in `100..1000`.
pub fn deserializeStatusCode(src: []const u8): DeResult<StatusCode> {
    let de = Deserializer.init(src, true);
    const val = de.parseI64() ?? return DeResult<StatusCode>.fail(SerdeErrorKind.InvalidStatusCode);
    if (val < 100 || val >= 1000) return DeResult<StatusCode>.fail(SerdeErrorKind.InvalidStatusCode);
    if (sc := StatusCode.fromU16(val as u16)) {
        return DeResult<StatusCode>.success(sc);
    }
    return DeResult<StatusCode>.fail(SerdeErrorKind.InvalidStatusCode);
}

// ============================================================================
// 3. method: Serialize & Deserialize `http::Method`
// ============================================================================

/// Serializes `Method` as a JSON string.
pub fn serializeMethod(m: Method, out: []u8): SerResult {
    let ser = Serializer.init(out, true);
    if (!ser.writeJsonString(m.asStr())) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

/// Deserializes `Method` from a JSON string.
pub fn deserializeMethod(src: []const u8): DeResult<Method> {
    let de = Deserializer.init(src, true);
    let buf: [128]u8 = undefined;
    const s = de.parseJsonString(buf[0..]) ?? return DeResult<Method>.fail(SerdeErrorKind.InvalidMethod);
    match (Method.fromStr(s)) {
        MethodResult.Ok(m) => return DeResult<Method>.success(m),
        MethodResult.Err(_) => return DeResult<Method>.fail(SerdeErrorKind.InvalidMethod),
    }
}

// ============================================================================
// 4. uri: Serialize & Deserialize `http::Uri`
// ============================================================================

/// Serializes `Uri` as a JSON string.
pub fn serializeUri(u: Uri, out: []u8): SerResult {
    let tmp: [2048]u8 = undefined;
    const n = u.formatInto(tmp[0..]);
    let ser = Serializer.init(out, true);
    if (!ser.writeJsonString(tmp[0..n])) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

/// Deserializes `Uri` from a JSON string.
pub fn deserializeUri(src: []const u8): DeResult<Uri> {
    let de = Deserializer.init(src, true);
    let buf: [2048]u8 = undefined;
    const s = de.parseJsonString(buf[0..]) ?? return DeResult<Uri>.fail(SerdeErrorKind.InvalidUri);
    match (Uri.fromStr(s)) {
        UriResult.Ok(u) => return DeResult<Uri>.success(u),
        UriResult.Err(_) => return DeResult<Uri>.fail(SerdeErrorKind.InvalidUri),
    }
}

// ============================================================================
// 5. authority: Serialize & Deserialize `http::uri::Authority`
// ============================================================================

/// Serializes `Authority` as a JSON string.
pub fn serializeAuthority(auth: Authority, out: []u8): SerResult {
    let ser = Serializer.init(out, true);
    if (!ser.writeJsonString(auth.asStr())) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

/// Deserializes `Authority` from a JSON string.
pub fn deserializeAuthority(src: []const u8): DeResult<Authority> {
    let de = Deserializer.init(src, true);
    let buf: [512]u8 = undefined;
    const s = de.parseJsonString(buf[0..]) ?? return DeResult<Authority>.fail(SerdeErrorKind.InvalidAuthority);
    match (Authority.fromStr(s)) {
        AuthorityResult.Ok(a) => return DeResult<Authority>.success(a),
        AuthorityResult.Err(_) => return DeResult<Authority>.fail(SerdeErrorKind.InvalidAuthority),
    }
}

// ============================================================================
// 6. version: Serialize & Deserialize `http::Version`
// ============================================================================

/// Serializes `Version` as `"HTTP/0.9"`, `"HTTP/1.0"`, `"HTTP/1.1"`, `"HTTP/2.0"`, or `"HTTP/3.0"`.
pub fn serializeVersion(v: Version, out: []u8): SerResult {
    const label: []const u8 = switch (v.kind) {
        .Http09 => "HTTP/0.9",
        .Http10 => "HTTP/1.0",
        .Http11 => "HTTP/1.1",
        .H2 => "HTTP/2.0",
        .H3 => "HTTP/3.0",
    };
    let ser = Serializer.init(out, true);
    if (!ser.writeJsonString(label)) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

/// Deserializes `Version` from a JSON string.
pub fn deserializeVersion(src: []const u8): DeResult<Version> {
    let de = Deserializer.init(src, true);
    let buf: [32]u8 = undefined;
    const s = de.parseJsonString(buf[0..]) ?? return DeResult<Version>.fail(SerdeErrorKind.InvalidVersion);
    if (std.mem.eql(u8, s, "HTTP/1.0")) return DeResult<Version>.success(Version.HTTP_10);
    if (std.mem.eql(u8, s, "HTTP/1.1")) return DeResult<Version>.success(Version.HTTP_11);
    if (std.mem.eql(u8, s, "HTTP/2.0")) return DeResult<Version>.success(Version.HTTP_2);
    if (std.mem.eql(u8, s, "HTTP/3.0")) return DeResult<Version>.success(Version.HTTP_3);
    if (std.mem.eql(u8, s, "HTTP/0.9")) return DeResult<Version>.success(Version.HTTP_09);
    return DeResult<Version>.fail(SerdeErrorKind.InvalidVersion);
}

// ============================================================================
// 7. option: Serializers and Deserializers for `Option<T>` (`T?`)
// ============================================================================

fn serializeNullOut(out: []u8): SerResult {
    let ser = Serializer.init(out, true);
    if (!ser.writeNull()) return SerResult.fail(SerdeErrorKind.BufferTooSmall);
    return SerResult.success(ser.written());
}

fn isNullInput(src: []const u8): bool {
    return std.mem.eql(u8, trim(src), "null");
}

pub fn serializeOptionHeaderMap(val: HeaderMap?, out: []u8, human_readable: bool): SerResult {
    if (v := val) return serializeHeaderMap(v, out, human_readable);
    return serializeNullOut(out);
}

pub fn deserializeOptionHeaderMap(src: []const u8, human_readable: bool): DeResult<HeaderMap?> {
    if (isNullInput(src)) return DeResult<HeaderMap?>.success(null);
    const r = deserializeHeaderMap(src, human_readable);
    if (!r.ok) return DeResult<HeaderMap?>.fail(r.err);
    return DeResult<HeaderMap?>.success(r.value);
}

pub fn serializeOptionStatusCode(val: StatusCode?, out: []u8): SerResult {
    if (v := val) return serializeStatusCode(v, out);
    return serializeNullOut(out);
}

pub fn deserializeOptionStatusCode(src: []const u8): DeResult<StatusCode?> {
    if (isNullInput(src)) return DeResult<StatusCode?>.success(null);
    const r = deserializeStatusCode(src);
    if (!r.ok) return DeResult<StatusCode?>.fail(r.err);
    return DeResult<StatusCode?>.success(r.value);
}

pub fn serializeOptionMethod(val: Method?, out: []u8): SerResult {
    if (v := val) return serializeMethod(v, out);
    return serializeNullOut(out);
}

pub fn deserializeOptionMethod(src: []const u8): DeResult<Method?> {
    if (isNullInput(src)) return DeResult<Method?>.success(null);
    const r = deserializeMethod(src);
    if (!r.ok) return DeResult<Method?>.fail(r.err);
    return DeResult<Method?>.success(r.value);
}

pub fn serializeOptionUri(val: Uri?, out: []u8): SerResult {
    if (v := val) return serializeUri(v, out);
    return serializeNullOut(out);
}

pub fn deserializeOptionUri(src: []const u8): DeResult<Uri?> {
    if (isNullInput(src)) return DeResult<Uri?>.success(null);
    const r = deserializeUri(src);
    if (!r.ok) return DeResult<Uri?>.fail(r.err);
    return DeResult<Uri?>.success(r.value);
}

pub fn serializeOptionAuthority(val: Authority?, out: []u8): SerResult {
    if (v := val) return serializeAuthority(v, out);
    return serializeNullOut(out);
}

pub fn deserializeOptionAuthority(src: []const u8): DeResult<Authority?> {
    if (isNullInput(src)) return DeResult<Authority?>.success(null);
    const r = deserializeAuthority(src);
    if (!r.ok) return DeResult<Authority?>.fail(r.err);
    return DeResult<Authority?>.success(r.value);
}

pub fn serializeOptionVersion(val: Version?, out: []u8): SerResult {
    if (v := val) return serializeVersion(v, out);
    return serializeNullOut(out);
}

pub fn deserializeOptionVersion(src: []const u8): DeResult<Version?> {
    if (isNullInput(src)) return DeResult<Version?>.success(null);
    const r = deserializeVersion(src);
    if (!r.ok) return DeResult<Version?>.fail(r.err);
    return DeResult<Version?>.success(r.value);
}
