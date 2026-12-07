// RFC 2397 `data:` URI parser and builder (reuses `cap:base64` for `;base64` decoding & encoding).
const std = @import("std");
import {
    encodeAlloc,
    decodeAlloc,
    Base64Variant,
} from "cap:base64";
import { percentDecode, percentEncodeUnreserved } from "./utility.cp";

pub error DataUriError {
    NotDataScheme,
    MissingComma,
    InvalidMediaType,
    InvalidBase64,
    InvalidPercentEncoding,
    OutOfMemory,
}

/// A parsed media-type parameter (`key=value`) from a `data:` URI header.
pub struct MediaParam {
    pub key: []const u8,
    pub value: []const u8,
}

/// Parsed RFC 2397 `data:[<mediatype>][;base64],<data>` URI.
pub struct DataUri {
    pub alloc: std.mem.Allocator,
    pub media_type: []u8,
    pub charset: ([]u8)?,
    pub is_base64: bool,
    pub data: []u8,

    /// Parses an RFC 2397 `data:` URI, decoding base64 (via `cap:base64`) or percent-encoded payload.
    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !DataUri {
        if (input.len < 6 || !std.ascii.eqlIgnoreCase(input[0..5], "data:")) {
            return DataUriError.NotDataScheme;
        }
        const rest = input[5..];
        const comma = std.mem.indexOfScalar(u8, rest, ',') orelse return DataUriError.MissingComma;
        const meta = rest[0..comma];
        const payload_raw = rest[comma + 1 ..];

        let is_b64 = false;
        let media_slice: []const u8 = "text/plain";
        let charset_slice: ([]const u8)? = "US-ASCII";

        if (meta.len > 0) {
            let it = std.mem.splitScalar(u8, meta, ';');
            const first = it.next().?;
            if (first.len > 0) {
                if (std.ascii.eqlIgnoreCase(first, "base64")) {
                    is_b64 = true;
                } else {
                    if (std.mem.indexOfScalar(u8, first, '/') == null) {
                        return DataUriError.InvalidMediaType;
                    }
                    media_slice = first;
                    charset_slice = null;
                }
            }
            while (param := it.next()) {
                const trimmed = std.mem.trim(u8, param, " \t");
                if (trimmed.len == 0) continue;
                if (std.ascii.eqlIgnoreCase(trimmed, "base64")) {
                    is_b64 = true;
                } else if (eq := std.mem.indexOfScalar(u8, trimmed, '=')) {
                    const pk = trimmed[0..eq];
                    const pv = trimmed[eq + 1 ..];
                    if (std.ascii.eqlIgnoreCase(pk, "charset")) {
                        charset_slice = pv;
                    }
                }
            }
        }

        const mt_owned = try alloc.dupe(u8, media_slice);
        errdefer alloc.free(mt_owned);

        let cs_owned: ([]u8)? = null;
        if (cs := charset_slice) {
            cs_owned = try alloc.dupe(u8, cs);
        }
        errdefer if (cs_owned != null) alloc.free(cs_owned.?);

        let decoded: []u8 = undefined;
        if (is_b64) {
            // Strip ASCII whitespace before base64 decoding per RFC 2397 / WHATWG
            let clean: std.ArrayListUnmanaged(u8) = .empty;
            defer clean.deinit(alloc);
            for (i of 0..payload_raw.len) {
                const c = payload_raw[i];
                if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                    try clean.append(alloc, c);
                }
            }
            decoded = decodeAlloc(alloc, clean.items, Base64Variant.Standard) catch return DataUriError.InvalidBase64;
        } else {
            decoded = percentDecode(alloc, payload_raw) catch return DataUriError.InvalidPercentEncoding;
        }

        return DataUri {
            alloc: alloc,
            media_type: mt_owned,
            charset: cs_owned,
            is_base64: is_b64,
            data: decoded,
        };
    }

    pub fn deinit(*_) {
        _.alloc.free(_.media_type);
        if (cs := _.charset) _.alloc.free(cs);
        _.alloc.free(_.data);
    }

    pub fn asBytes(): []const u8 {
        return _.data;
    }

    pub fn mediaType(): []const u8 {
        return _.media_type;
    }

    pub fn charsetStr(): ([]const u8)? {
        return _.charset;
    }

    /// Serializes a `data:` URI using either `;base64` (via `cap:base64`) or percent-encoding.
    pub static fn build(
        alloc: std.mem.Allocator,
        media_type: []const u8,
        charset: ([]const u8)?,
        payload: []const u8,
        use_base64: bool,
    ): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "data:");
        try out.appendSlice(alloc, media_type);
        if (cs := charset) {
            try out.appendSlice(alloc, ";charset=");
            try out.appendSlice(alloc, cs);
        }
        if (use_base64) {
            try out.appendSlice(alloc, ";base64,");
            const enc = encodeAlloc(alloc, payload, Base64Variant.Standard) catch return DataUriError.InvalidBase64;
            defer alloc.free(enc);
            try out.appendSlice(alloc, enc);
        } else {
            try out.append(alloc, ',');
            const enc = try percentEncodeUnreserved(alloc, payload);
            defer alloc.free(enc);
            try out.appendSlice(alloc, enc);
        }
        return try out.toOwnedSlice(alloc);
    }
}
