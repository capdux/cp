// Source: npm/fast-content-type-parse@4.0.1 (https://github.com/fastify/fast-content-type-parse, MIT) | Upstream LOC: 316 -> CP LOC: 336 (106.3%)
const std = @import("std");
import { toLower } from "cap:ascii";

const HTAB: u8 = 0x09; // '\t'
const SP: u8 = 0x20; // ' '
const SEMI: u8 = 0x3b; // ';'
const EQ: u8 = 0x3d; // '='
const SLASH: u8 = 0x2f; // '/'
const DQUOTE: u8 = 0x22; // '"'
const BSLASH: u8 = 0x5c; // '\'

// RFC 9110 Section 5.6.2 & 5.6.4 character classes:
//   tchar       = "!" / "#" / "$" / "%" / "&" / "'" / "*" / "+" / "-" / "." / "^" / "_" / "`" / "|" / "~" / DIGIT / ALPHA
//   qdtext      = HTAB / SP / %x21 / %x23-5B / %x5D-7E / obs-text
//   quoted-pair = "\" ( HTAB / SP / VCHAR / obs-text )
//   obs-text    = %x80-FF
const TCHAR: u8 = 1;
const QDTEXT: u8 = 2;
const QUOTED_PAIR: u8 = 4;
const UPPER: u8 = 8;

fn buildCharClass(): [256]u8 {
    let table: [256]u8 = @splat(0 as u8);
    const tchars: string = "!#$%&'*+-.^_`|~0123456789abcdefghijklmnopqrstuvwxyz";
    for (i of 0..tchars.len) {
        table[tchars[i]] = TCHAR;
    }
    for (ch of 'A'..'Z' + 1) {
        table[ch] = TCHAR | UPPER;
    }
    table[HTAB] |= QDTEXT | QUOTED_PAIR;
    table[SP] |= QDTEXT | QUOTED_PAIR;
    table[0x21] |= QDTEXT | QUOTED_PAIR;
    table[DQUOTE] |= QUOTED_PAIR;
    for (i of 0x23..0x5c) {
        table[i] |= QDTEXT | QUOTED_PAIR;
    }
    table[BSLASH] |= QUOTED_PAIR;
    for (i of 0x5d..0x7f) {
        table[i] |= QDTEXT | QUOTED_PAIR;
    }
    for (i of 0x80..0x100) {
        table[i] |= QDTEXT | QUOTED_PAIR;
    }
    return table;
}

const CHAR_CLASS: [256]u8 = buildCharClass();

pub const ParseError = error{
    InvalidMediaType,
    InvalidParameterFormat,
    OutOfMemory,
};

pub struct ContentType {
    media_type: string = "";
    parameters: std.StringHashMapUnmanaged(string) = .empty;
    owned: std.ArrayListUnmanaged([]u8) = .empty;

    pub fn getParam(name: string): string? {
        return _.parameters.get(name);
    }

    pub fn paramCount(): usize {
        return _.parameters.size;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parameters.deinit(alloc);
        for (i of 0.._.owned.items.len) {
            alloc.free(_.owned.items[i]);
        }
        _.owned.deinit(alloc);
    }
}

/// Returns an empty default ContentType (no allocations).
pub fn defaultContentType(): ContentType {
    return ContentType{};
}

/// Remove the backslashes of the quoted-pairs in header[start..end].
fn unescapeQuotedPairs(alloc: std.mem.Allocator, header: string, start_in: usize, end: usize): ![]u8 {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    try buf.ensureTotalCapacity(alloc, end - start_in);

    let start: usize = start_in;
    let index: usize = start_in;
    while (index < end) {
        if (header[index] == BSLASH) {
            try buf.appendSlice(alloc, header[start..index]);
            index += 1;
            start = index;
        }
        index += 1;
    }
    try buf.appendSlice(alloc, header[start..end]);
    return buf.toOwnedSlice(alloc);
}

fn toLowerAlloc(alloc: std.mem.Allocator, s: string): ![]u8 {
    let out = try alloc.alloc(u8, s.len);
    * = toLower(s, out);
    return out;
}

const HeaderStatus = enum {
    ok,
    invalid_media_type,
    invalid_parameter_format,
};

struct InternalResult {
    status: HeaderStatus;
    value: ContentType = ContentType{};
}

/// Parse media type to object, following RFC 9110 Section 8.3.1:
///   media-type      = type "/" subtype parameters
///   parameters      = *( OWS ";" OWS [ parameter ] )
///   parameter       = parameter-name "=" parameter-value
///   parameter-value = ( token / quoted-string )
///   OWS             = *( SP / HTAB )
fn parseHeader(alloc: std.mem.Allocator, header: string): !InternalResult {
    const len: usize = header.len;
    let index: usize = 0;
    let code: u8 = 0;
    let flags: u8 = 0;

    // leading OWS
    while (index < len) {
        code = header[index];
        if (code != SP && code != HTAB) break;
        index += 1;
    }

    // type "/" subtype
    const type_start: usize = index;
    let upper: u8 = 0;
    while (index < len) {
        code = header[index];
        flags = CHAR_CLASS[code];
        if ((flags & TCHAR) == 0) break;
        upper |= flags;
        index += 1;
    }

    if (index == type_start || index == len || code != SLASH) {
        return InternalResult{ status: .invalid_media_type };
    }

    index += 1; // skip "/"
    const subtype_start: usize = index;
    while (index < len) {
        code = header[index];
        flags = CHAR_CLASS[code];
        if ((flags & TCHAR) == 0) break;
        upper |= flags;
        index += 1;
    }

    if (index == subtype_start) {
        return InternalResult{ status: .invalid_media_type };
    }

    const type_end: usize = index;

    // OWS
    while (index < len) {
        code = header[index];
        if (code != SP && code != HTAB) break;
        index += 1;
    }

    if (index != len && code != SEMI) {
        return InternalResult{ status: .invalid_media_type };
    }

    let result = ContentType{};
    errdefer result.deinit(alloc);

    const raw_type = header[type_start..type_end];
    if ((upper & UPPER) != 0) {
        const lower = try toLowerAlloc(alloc, raw_type);
        try result.owned.append(alloc, lower);
        result.media_type = lower;
    } else {
        result.media_type = raw_type;
    }

    if (index == len) {
        return InternalResult{ status: .ok, value: result };
    }

    // *( OWS ";" OWS [ parameter ] )
    while (index < len) {
        index += 1; // skip ";"

        // OWS
        while (index < len) {
            code = header[index];
            if (code != SP && code != HTAB) break;
            index += 1;
        }

        // empty parameter: trailing ";" or ";;"
        if (index == len) {
            return InternalResult{ status: .ok, value: result };
        }
        if (code == SEMI) {
            continue;
        }

        // parameter-name
        const key_start: usize = index;
        upper = 0;
        while (index < len) {
            code = header[index];
            flags = CHAR_CLASS[code];
            if ((flags & TCHAR) == 0) break;
            upper |= flags;
            index += 1;
        }

        if (index == key_start || index == len || code != EQ) {
            result.deinit(alloc);
            return InternalResult{ status: .invalid_parameter_format };
        }

        const key = header[key_start..index];
        index += 1; // skip "="

        // parameter-value
        let value: string = "";
        if (index < len && header[index] == DQUOTE) {
            // quoted-string = DQUOTE *( qdtext / quoted-pair ) DQUOTE
            index += 1;
            const value_start: usize = index;
            let escaped: bool = false;
            while (index < len) {
                code = header[index];
                if (code == DQUOTE) break;
                if ((CHAR_CLASS[code] & QDTEXT) != 0) {
                    index += 1;
                    continue;
                }
                if (code != BSLASH) {
                    result.deinit(alloc);
                    return InternalResult{ status: .invalid_parameter_format };
                }
                // quoted-pair = "\" ( HTAB / SP / VCHAR / obs-text )
                index += 1;
                if (index == len || (CHAR_CLASS[header[index]] & QUOTED_PAIR) == 0) {
                    result.deinit(alloc);
                    return InternalResult{ status: .invalid_parameter_format };
                }
                escaped = true;
                index += 1;
            }

            if (index == len) {
                result.deinit(alloc);
                return InternalResult{ status: .invalid_parameter_format };
            }

            if (escaped) {
                const unescaped = try unescapeQuotedPairs(alloc, header, value_start, index);
                try result.owned.append(alloc, unescaped);
                value = unescaped;
            } else {
                value = header[value_start..index];
            }
            index += 1; // skip closing DQUOTE
        } else {
            // token
            const value_start: usize = index;
            while (index < len && (CHAR_CLASS[header[index]] & TCHAR) != 0) {
                index += 1;
            }

            if (index == value_start) {
                result.deinit(alloc);
                return InternalResult{ status: .invalid_parameter_format };
            }

            value = header[value_start..index];
        }

        // OWS
        while (index < len) {
            code = header[index];
            if (code != SP && code != HTAB) break;
            index += 1;
        }

        if (index != len && code != SEMI) {
            result.deinit(alloc);
            return InternalResult{ status: .invalid_parameter_format };
        }

        // parameter names are case-insensitive; the first occurrence wins
        let name: string = key;
        if ((upper & UPPER) != 0) {
            const lower_key = try toLowerAlloc(alloc, key);
            try result.owned.append(alloc, lower_key);
            name = lower_key;
        }
        if (!result.parameters.contains(name)) {
            try result.parameters.put(alloc, name, value);
        }
    }

    return InternalResult{ status: .ok, value: result };
}

/// Parse media type header; returns error on invalid media type or parameter format.
pub fn parse(alloc: std.mem.Allocator, header: string): ParseError!ContentType {
    const res = parseHeader(alloc, header) catch return error.OutOfMemory;
    return switch (res.status) {
        .ok => res.value,
        .invalid_media_type => error.InvalidMediaType,
        .invalid_parameter_format => error.InvalidParameterFormat,
    };
}

/// Parse media type header safely; returns empty defaultContentType on invalid input.
pub fn safeParse(alloc: std.mem.Allocator, header: string): std.mem.Allocator.Error!ContentType {
    const res = parseHeader(alloc, header) catch return error.OutOfMemory;
    return switch (res.status) {
        .ok => res.value,
        .invalid_media_type, .invalid_parameter_format => defaultContentType(),
    };
}
