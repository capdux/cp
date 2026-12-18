// packages/chromium-bidi/src/bidi_codec_utils.cp
// W3C WebDriver BiDi `network.BytesValue` codec (`string` vs `base64`), JSON string unescaper,
// and timestamp conversion helpers (`src/utils/base64.js` + `src/utils/time.js`).

const std = @import("std");
import { Base64 } from "cap:encoding";
import { BytesValueType } from "./bidi_protocol_enums.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// W3C WebDriver BiDi `network.BytesValue` container.
pub struct BidiBytesValue {
    pub kind: BytesValueType = BytesValueType.String,
    pub value: string = "",

    /// Decode `BidiBytesValue` into raw bytes (base64-decoding when `kind == Base64`).
    pub fn toRawBytes(alloc: std.mem.Allocator): []u8! {
        if (_.kind == BytesValueType.Base64) {
            return Base64.decode(alloc, _.value);
        }
        return alloc.dupe(u8, _.value);
    }

    /// Format as BiDi JSON `{"type":"string"|"base64","value":"..."}`.
    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, if (_.kind == BytesValueType.Base64) "{\"type\":\"base64\",\"value\":" else "{\"type\":\"string\",\"value\":");
        try appendJsonQuoted(alloc, &out, _.value);
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Encode raw bytes as a `BytesValue` JSON string, automatically choosing `string` for valid UTF-8 or `base64` for binary.
pub fn encodeRawBytesToBidiJson(alloc: std.mem.Allocator, raw: []const u8): []u8! {
    if (std.unicode.utf8ValidateSlice(raw)) {
        const bv = BidiBytesValue{ kind: BytesValueType.String, value: raw };
        return bv.formatJson(alloc);
    }
    const b64 = try Base64.encode(alloc, raw);
    defer alloc.free(b64);
    const bv = BidiBytesValue{ kind: BytesValueType.Base64, value: b64 };
    return bv.formatJson(alloc);
}

/// Unescape a JSON string body (handling `\"`, `\\`, `\/`, `\b`, `\f`, `\n`, `\r`, `\t`).
pub fn unescapeJsonString(alloc: std.mem.Allocator, raw: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\\' && i + 1 < raw.len) {
            i += 1;
            switch (raw[i]) {
                '"' => try out.append(alloc, '"'),
                '\\' => try out.append(alloc, '\\'),
                '/' => try out.append(alloc, '/'),
                'b' => try out.append(alloc, 0x08),
                'f' => try out.append(alloc, 0x0c),
                'n' => try out.append(alloc, '\n'),
                'r' => try out.append(alloc, '\r'),
                't' => try out.append(alloc, '\t'),
                else => try out.append(alloc, raw[i]),
            }
        } else {
            try out.append(alloc, raw[i]);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Convert CDP floating-point Unix timestamp (seconds) into W3C WebDriver BiDi integer timestamp (milliseconds).
pub fn cdpSecondsToBidiTimestampMs(sec: f64): u64 {
    if (sec <= 0.0) return 0;
    return u64(@round(sec * 1000.0));
}
