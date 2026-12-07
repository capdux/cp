// CFB path normalization, validation, component iteration, UTF-16LE codecs,
// and MS-CFB case-insensitive shortlex directory entry name comparison.

const std = @import("std");
import { isAscii, toUpperByte, strEq } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { MAX_NAME_LEN, CfbError, Ordering } from "./consts.cp";

// ========================================================================= //
// MS-CFB Simple Uppercase Mapping (from upstream uppercase.txt + Unicode BMP)
// ========================================================================= //

/// Pair mapping an exceptional Unicode scalar to its MS-CFB simple uppercase form.
struct CaseException {
    src: u32,
    dst: u32,
}

/// Exceptional uppercase mappings extracted from upstream `cfb-0.17.0/src/internal/uppercase.txt`
/// (characters whose simple uppercase differs from multi-character Unicode full uppercase,
/// such as `'ß' -> 'ß'`, Greek iota-subscript forms, ligatures, etc.).
const CFB_CASE_EXCEPTIONS: [108]CaseException = [
    CaseException{ src: 0x00df, dst: 0x00df }, // ß
    CaseException{ src: 0x0149, dst: 0x0149 }, // ŉ
    CaseException{ src: 0x019b, dst: 0x019b }, // ƛ
    CaseException{ src: 0x01f0, dst: 0x01f0 }, // ǰ
    CaseException{ src: 0x0264, dst: 0x0264 }, // ɤ
    CaseException{ src: 0x0390, dst: 0x0390 }, // ΐ
    CaseException{ src: 0x03b0, dst: 0x03b0 }, // ΰ
    CaseException{ src: 0x0587, dst: 0x0587 }, // և
    CaseException{ src: 0x1c8a, dst: 0x1c8a }, // ᲊ
    CaseException{ src: 0x1e96, dst: 0x1e96 }, // ẖ
    CaseException{ src: 0x1e97, dst: 0x1e97 }, // ẗ
    CaseException{ src: 0x1e98, dst: 0x1e98 }, // ẘ
    CaseException{ src: 0x1e99, dst: 0x1e99 }, // ẙ
    CaseException{ src: 0x1e9a, dst: 0x1e9a }, // ẚ
    CaseException{ src: 0x1f50, dst: 0x1f50 }, // ὐ
    CaseException{ src: 0x1f52, dst: 0x1f52 }, // ὒ
    CaseException{ src: 0x1f54, dst: 0x1f54 }, // ὔ
    CaseException{ src: 0x1f56, dst: 0x1f56 }, // ὖ
    CaseException{ src: 0x1f80, dst: 0x1f88 }, // ᾀ -> ᾈ
    CaseException{ src: 0x1f81, dst: 0x1f89 }, // ᾁ -> ᾉ
    CaseException{ src: 0x1f82, dst: 0x1f8a }, // ᾂ -> ᾊ
    CaseException{ src: 0x1f83, dst: 0x1f8b }, // ᾃ -> ᾋ
    CaseException{ src: 0x1f84, dst: 0x1f8c }, // ᾄ -> ᾌ
    CaseException{ src: 0x1f85, dst: 0x1f8d }, // ᾅ -> ᾍ
    CaseException{ src: 0x1f86, dst: 0x1f8e }, // ᾆ -> ᾎ
    CaseException{ src: 0x1f87, dst: 0x1f8f }, // ᾇ -> ᾏ
    CaseException{ src: 0x1f88, dst: 0x1f88 },
    CaseException{ src: 0x1f89, dst: 0x1f89 },
    CaseException{ src: 0x1f8a, dst: 0x1f8a },
    CaseException{ src: 0x1f8b, dst: 0x1f8b },
    CaseException{ src: 0x1f8c, dst: 0x1f8c },
    CaseException{ src: 0x1f8d, dst: 0x1f8d },
    CaseException{ src: 0x1f8e, dst: 0x1f8e },
    CaseException{ src: 0x1f8f, dst: 0x1f8f },
    CaseException{ src: 0x1f90, dst: 0x1f98 }, // ᾐ -> ᾘ
    CaseException{ src: 0x1f91, dst: 0x1f99 },
    CaseException{ src: 0x1f92, dst: 0x1f9a },
    CaseException{ src: 0x1f93, dst: 0x1f9b },
    CaseException{ src: 0x1f94, dst: 0x1f9c },
    CaseException{ src: 0x1f95, dst: 0x1f9d },
    CaseException{ src: 0x1f96, dst: 0x1f9e },
    CaseException{ src: 0x1f97, dst: 0x1f9f },
    CaseException{ src: 0x1f98, dst: 0x1f98 },
    CaseException{ src: 0x1f99, dst: 0x1f99 },
    CaseException{ src: 0x1f9a, dst: 0x1f9a },
    CaseException{ src: 0x1f9b, dst: 0x1f9b },
    CaseException{ src: 0x1f9c, dst: 0x1f9c },
    CaseException{ src: 0x1f9d, dst: 0x1f9d },
    CaseException{ src: 0x1f9e, dst: 0x1f9e },
    CaseException{ src: 0x1f9f, dst: 0x1f9f },
    CaseException{ src: 0x1fa0, dst: 0x1fa8 }, // ᾠ -> ᾨ
    CaseException{ src: 0x1fa1, dst: 0x1fa9 },
    CaseException{ src: 0x1fa2, dst: 0x1faa },
    CaseException{ src: 0x1fa3, dst: 0x1fab },
    CaseException{ src: 0x1fa4, dst: 0x1fac },
    CaseException{ src: 0x1fa5, dst: 0x1fad },
    CaseException{ src: 0x1fa6, dst: 0x1fae },
    CaseException{ src: 0x1fa7, dst: 0x1faf },
    CaseException{ src: 0x1fa8, dst: 0x1fa8 },
    CaseException{ src: 0x1fa9, dst: 0x1fa9 },
    CaseException{ src: 0x1faa, dst: 0x1faa },
    CaseException{ src: 0x1fab, dst: 0x1fab },
    CaseException{ src: 0x1fac, dst: 0x1fac },
    CaseException{ src: 0x1fad, dst: 0x1fad },
    CaseException{ src: 0x1fae, dst: 0x1fae },
    CaseException{ src: 0x1faf, dst: 0x1faf },
    CaseException{ src: 0x1fb2, dst: 0x1fb2 },
    CaseException{ src: 0x1fb3, dst: 0x1fbc }, // ᾳ -> ᾼ
    CaseException{ src: 0x1fb4, dst: 0x1fb4 },
    CaseException{ src: 0x1fb6, dst: 0x1fb6 },
    CaseException{ src: 0x1fb7, dst: 0x1fb7 },
    CaseException{ src: 0x1fbc, dst: 0x1fbc },
    CaseException{ src: 0x1fc2, dst: 0x1fc2 },
    CaseException{ src: 0x1fc3, dst: 0x1fcc }, // ῃ -> ῌ
    CaseException{ src: 0x1fc4, dst: 0x1fc4 },
    CaseException{ src: 0x1fc6, dst: 0x1fc6 },
    CaseException{ src: 0x1fc7, dst: 0x1fc7 },
    CaseException{ src: 0x1fcc, dst: 0x1fcc },
    CaseException{ src: 0x1fd2, dst: 0x1fd2 },
    CaseException{ src: 0x1fd3, dst: 0x1fd3 },
    CaseException{ src: 0x1fd6, dst: 0x1fd6 },
    CaseException{ src: 0x1fd7, dst: 0x1fd7 },
    CaseException{ src: 0x1fe2, dst: 0x1fe2 },
    CaseException{ src: 0x1fe3, dst: 0x1fe3 },
    CaseException{ src: 0x1fe4, dst: 0x1fe4 },
    CaseException{ src: 0x1fe6, dst: 0x1fe6 },
    CaseException{ src: 0x1fe7, dst: 0x1fe7 },
    CaseException{ src: 0x1ff2, dst: 0x1ff2 },
    CaseException{ src: 0x1ff3, dst: 0x1ffc }, // ῳ -> ῼ
    CaseException{ src: 0x1ff4, dst: 0x1ff4 },
    CaseException{ src: 0x1ff6, dst: 0x1ff6 },
    CaseException{ src: 0x1ff7, dst: 0x1ff7 },
    CaseException{ src: 0x1ffc, dst: 0x1ffc },
    CaseException{ src: 0xa7cd, dst: 0xa7cd },
    CaseException{ src: 0xa7db, dst: 0xa7db },
    CaseException{ src: 0xfb00, dst: 0xfb00 }, // ﬀ
    CaseException{ src: 0xfb01, dst: 0xfb01 }, // ﬁ
    CaseException{ src: 0xfb02, dst: 0xfb02 }, // ﬂ
    CaseException{ src: 0xfb03, dst: 0xfb03 }, // ﬃ
    CaseException{ src: 0xfb04, dst: 0xfb04 }, // ﬄ
    CaseException{ src: 0xfb05, dst: 0xfb05 }, // ﬅ
    CaseException{ src: 0xfb06, dst: 0xfb06 }, // ﬆ
    CaseException{ src: 0xfb13, dst: 0xfb13 }, // ﬓ
    CaseException{ src: 0xfb14, dst: 0xfb14 }, // ﬔ
    CaseException{ src: 0xfb15, dst: 0xfb15 }, // ﬕ
    CaseException{ src: 0xfb16, dst: 0xfb16 }, // ﬖ
    CaseException{ src: 0xfb17, dst: 0xfb17 }, // ﬗ
    CaseException{ src: 0x10d70, dst: 0x10d70 },
];

/// Binary-searches `CFB_CASE_EXCEPTIONS` for `cp`.
fn lookupCaseException(cp: u32): u32? {
    let lo: usize = 0;
    let hi: usize = CFB_CASE_EXCEPTIONS.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = CFB_CASE_EXCEPTIONS[mid];
        if (entry.src == cp) return entry.dst;
        if (entry.src < cp) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

/// Converts a Unicode scalar value to its MS-CFB simple uppercase equivalent.
pub fn cfbUppercaseChar(cp: u32): u32 {
    // Fast path: ASCII
    if (cp < 0x80) {
        if (cp >= 'a' && cp <= 'z') return cp - 32;
        return cp;
    }
    // Check exception table first (e.g. 'ß' stays 'ß', Greek iota subscript, ligatures)
    if (ex := lookupCaseException(cp)) {
        return ex;
    }
    // Latin-1 Supplement: à..ö (0xE0..0xF6) and ø..þ (0xF8..0xFE) -> -0x20
    if ((cp >= 0x00e0 && cp <= 0x00f6) || (cp >= 0x00f8 && cp <= 0x00fe)) {
        return cp - 0x20;
    }
    if (cp == 0x00ff) return 0x0178; // ÿ -> Ÿ
    if (cp == 0x00b5) return 0x039c; // µ -> Μ

    // Latin Extended-A (0x0100..0x017F)
    if (cp >= 0x0101 && cp <= 0x012f && (cp & 1) == 1) return cp - 1;
    if (cp == 0x0131) return 0x0049; // ı -> I
    if (cp >= 0x0133 && cp <= 0x0137 && (cp & 1) == 1) return cp - 1;
    if (cp >= 0x013a && cp <= 0x0148 && (cp & 1) == 0) return cp - 1;
    if (cp >= 0x014b && cp <= 0x0177 && (cp & 1) == 1) return cp - 1;
    if (cp >= 0x017a && cp <= 0x017e && (cp & 1) == 0) return cp - 1;
    if (cp == 0x017f) return 0x0053; // ſ -> S

    // Greek and Coptic
    if (cp >= 0x03b1 && cp <= 0x03cb && cp != 0x03c2) return cp - 0x20;
    if (cp == 0x03c2) return 0x03a3; // ς -> Σ
    if (cp == 0x03ac) return 0x0386;
    if (cp >= 0x03ad && cp <= 0x03af) return cp - 0x25;
    if (cp == 0x03cc) return 0x038c;
    if (cp == 0x03cd) return 0x038e;
    if (cp == 0x03ce) return 0x038f;

    // Cyrillic (0x0430..0x044F -> 0x0410..0x042F, 0x0450..0x045F -> 0x0400..0x040F)
    if (cp >= 0x0430 && cp <= 0x044f) return cp - 0x20;
    if (cp >= 0x0450 && cp <= 0x045f) return cp - 0x50;
    if (cp >= 0x0461 && cp <= 0x0481 && (cp & 1) == 1) return cp - 1;
    if (cp >= 0x048b && cp <= 0x04bf && (cp & 1) == 1) return cp - 1;
    if (cp >= 0x04c2 && cp <= 0x04ce && (cp & 1) == 0) return cp - 1;
    if (cp >= 0x04d1 && cp <= 0x04ff && (cp & 1) == 1) return cp - 1;

    // Armenian (0x0561..0x0586 -> 0x0531..0x0556)
    if (cp >= 0x0561 && cp <= 0x0586) return cp - 0x30;

    // Fullwidth Latin (0xFF41..0xFF5A -> 0xFF21..0xFF3A)
    if (cp >= 0xff41 && cp <= 0xff5a) return cp - 0x20;

    return cp;
}

// ========================================================================= //
// UTF-8 <-> UTF-16 Helpers
// ========================================================================= //

/// Counts the number of UTF-16 code units needed to represent UTF-8 string `s`.
pub fn utf16Len(s: string): usize {
    if (isAscii(s)) return s.len;
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const d = decodeCodepoint(s, i);
        if (!d.valid || d.len == 0) {
            count += 1;
            i += 1;
        } else {
            count += if (d.codepoint > 0xffff) @as(usize, 2) else @as(usize, 1);
            i += d.len;
        }
    }
    return count;
}

/// Encodes a UTF-8 string into `out` as UTF-16 code units, returning the number
/// of code units written. Returns `CfbError.NameTooLong` if `out` is too small.
pub fn encodeUtf16Into(s: string, out: []u16): !usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const d = decodeCodepoint(s, i);
        if (!d.valid || d.len == 0) {
            return CfbError.InvalidUtf16;
        }
        const cp = d.codepoint;
        if (cp <= 0xffff) {
            if (pos >= out.len) return CfbError.NameTooLong;
            out[pos] = cp as u16;
            pos += 1;
        } else {
            if (pos + 2 > out.len) return CfbError.NameTooLong;
            const adjusted = cp - 0x10000;
            out[pos] = (0xd800 + (adjusted >> 10)) as u16;
            out[pos + 1] = (0xdc00 + (adjusted & 0x3ff)) as u16;
            pos += 2;
        }
        i += d.len;
    }
    return pos;
}

/// Encodes a UTF-8 string into a newly allocated `[]u16` slice.
pub fn encodeUtf16(alloc: std.mem.Allocator, s: string): ![]u16 {
    const n = utf16Len(s);
    const buf = try alloc.alloc(u16, n);
    errdefer alloc.free(buf);
    const written = try encodeUtf16Into(s, buf);
    if (written != n) {
        return CfbError.InvalidUtf16;
    }
    return buf;
}

/// Decodes a UTF-16 code unit slice into a newly allocated UTF-8 byte slice.
/// Rejects unpaired surrogates with `CfbError.InvalidUtf16`.
pub fn decodeUtf16(alloc: std.mem.Allocator, units: []const u16): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        let cp: u32 = 0;
        if (u >= 0xd800 && u <= 0xdbff) {
            // High surrogate: must be followed by low surrogate.
            if (i + 1 >= units.len) return CfbError.InvalidUtf16;
            const lo = units[i + 1];
            if (lo < 0xdc00 || lo > 0xdfff) return CfbError.InvalidUtf16;
            cp = 0x10000 + (((u - 0xd800) as u32) << 10) + ((lo - 0xdc00) as u32);
            i += 2;
        } else if (u >= 0xdc00 && u <= 0xdfff) {
            // Lone low surrogate.
            return CfbError.InvalidUtf16;
        } else {
            cp = u as u32;
            i += 1;
        }
        let enc: [4]u8 = [0; 4];
        const enc_len = encodeCodepoint(cp, &enc);
        if (enc_len == 0) return CfbError.InvalidUtf16;
        try out.appendSlice(alloc, enc[0..enc_len]);
    }
    return out.toOwnedSlice(alloc);
}

// ========================================================================= //
// Directory Entry Name Comparison & Validation
// ========================================================================= //

/// Compares two directory entry names according to MS-CFB shortlex ordering:
/// 1. Shorter UTF-16 length always comes before longer UTF-16 length.
/// 2. Equal UTF-16 lengths are compared codepoint-by-codepoint after MS-CFB
///    simple uppercasing.
pub fn compareNames(name1: string, name2: string): Ordering {
    // Fast path for pure ASCII names.
    if (isAscii(name1) && isAscii(name2)) {
        if (name1.len < name2.len) return .Less;
        if (name1.len > name2.len) return .Greater;
        let i: usize = 0;
        while (i < name1.len) : (i += 1) {
            const l = toUpperByte(name1[i]);
            const r = toUpperByte(name2[i]);
            if (l < r) return .Less;
            if (l > r) return .Greater;
        }
        return .Equal;
    }

    const len1 = utf16Len(name1);
    const len2 = utf16Len(name2);
    if (len1 < len2) return .Less;
    if (len1 > len2) return .Greater;

    let pos1: usize = 0;
    let pos2: usize = 0;
    while (pos1 < name1.len && pos2 < name2.len) {
        const d1 = decodeCodepoint(name1, pos1);
        const d2 = decodeCodepoint(name2, pos2);
        const c1 = cfbUppercaseChar(d1.codepoint);
        const c2 = cfbUppercaseChar(d2.codepoint);
        if (c1 < c2) return .Less;
        if (c1 > c2) return .Greater;
        pos1 += if (d1.len > 0) d1.len else 1;
        pos2 += if (d2.len > 0) d2.len else 1;
    }
    if (pos1 < name1.len) return .Greater;
    if (pos2 < name2.len) return .Less;
    return .Equal;
}

/// Builds a canonical owned lookup key for `(parent_id, name)` that uniquely
/// identifies a directory entry within its parent storage regardless of case.
/// Layout: 4-byte LE `parent_id` + 2-byte LE `utf16_len` + MS-CFB uppercased UTF-8.
pub fn makeNameIndexKey(alloc: std.mem.Allocator, parent_id: u32, name: string): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, 6 + name.len);
    const u16_len: u16 = utf16Len(name) as u16;
    const hdr: [6]u8 = [
        (parent_id & 0xff) as u8,
        ((parent_id >> 8) & 0xff) as u8,
        ((parent_id >> 16) & 0xff) as u8,
        ((parent_id >> 24) & 0xff) as u8,
        (u16_len & 0xff) as u8,
        ((u16_len >> 8) & 0xff) as u8,
    ];
    try out.appendSlice(alloc, &hdr);
    if (isAscii(name)) {
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            try out.append(alloc, toUpperByte(name[i]));
        }
    } else {
        let i: usize = 0;
        while (i < name.len) {
            const d = decodeCodepoint(name, i);
            const up = cfbUppercaseChar(d.codepoint);
            let enc: [4]u8 = [0; 4];
            const enc_len = encodeCodepoint(up, &enc);
            if (enc_len > 0) {
                try out.appendSlice(alloc, enc[0..enc_len]);
            }
            i += if (d.len > 0) d.len else 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Validates a CFB storage or stream name and returns its UTF-16 code units.
/// Enforces:
/// - At most 31 UTF-16 code units (`MAX_NAME_LEN`).
/// - Must not contain `/`, `\`, `:`, or `!`.
pub fn validateName(alloc: std.mem.Allocator, name: string): ![]u16 {
    try validateNameSlice(name);
    return encodeUtf16(alloc, name);
}

/// Validates a CFB storage or stream name without allocating.
pub fn validateNameSlice(name: string): !void {
    const u16_len = utf16Len(name);
    if (u16_len > MAX_NAME_LEN) {
        return CfbError.NameTooLong;
    }
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const b = name[i];
        if (b == '/' || b == '\\' || b == ':' || b == '!') {
            return CfbError.InvalidName;
        }
    }
}

// ========================================================================= //
// Path Normalization, Parsing & Manipulation
// ========================================================================= //

/// Splits a CFB path into a list of child component names descending from root.
/// Handles `/`, `\`, `.`, and `..`. Returns `CfbError.InvalidPath` if `..`
/// attempts to escape above root.
pub fn nameChainFromPath(alloc: std.mem.Allocator, path: string): !std.ArrayList(string) {
    let names: std.ArrayList(string) = .empty;
    errdefer names.deinit(alloc);

    let i: usize = 0;
    while (i < path.len) {
        // Skip repeated slashes / backslashes.
        while (i < path.len && (path[i] == '/' || path[i] == '\\')) {
            i += 1;
        }
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != '/' && path[i] != '\\') {
            i += 1;
        }
        const comp = path[start..i];
        if (strEq(comp, ".")) {
            continue;
        }
        if (strEq(comp, "..")) {
            if (names.items.len == 0) {
                return CfbError.InvalidPath;
            }
            * = names.pop();
            continue;
        }
        try names.append(alloc, comp);
    }
    return names;
}

/// Builds a canonical absolute CFB path (e.g. `"/foo/bar"` or `"/"`) from a
/// slice of component names.
pub fn pathFromNameChain(alloc: std.mem.Allocator, names: []const string): ![]u8 {
    if (names.len == 0) {
        let root = try alloc.alloc(u8, 1);
        root[0] = '/';
        return root;
    }
    let total_len: usize = 0;
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        total_len += 1 + names[i].len;
    }
    let out = try alloc.alloc(u8, total_len);
    let pos: usize = 0;
    i = 0;
    while (i < names.len) : (i += 1) {
        out[pos] = '/';
        pos += 1;
        const seg = names[i];
        let j: usize = 0;
        while (j < seg.len) : (j += 1) {
            out[pos + j] = seg[j];
        }
        pos += seg.len;
    }
    return out;
}

/// Normalizes any CFB path into its canonical absolute form (`"/a/b"` or `"/"`).
pub fn canonicalizePath(alloc: std.mem.Allocator, path: string): ![]u8 {
    let names = try nameChainFromPath(alloc, path);
    defer names.deinit(alloc);
    return pathFromNameChain(alloc, names.items);
}

/// Joins a canonical base path (`"/"` or `"/a/b"`) with a single child name.
pub fn joinPath(alloc: std.mem.Allocator, base: string, name: string): ![]u8 {
    if (name.len == 0) {
        return alloc.dupe(u8, if (base.len == 0) "/" else base);
    }
    const base_is_root = base.len == 0 || (base.len == 1 && base[0] == '/');
    if (base_is_root) {
        let out = try alloc.alloc(u8, 1 + name.len);
        out[0] = '/';
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            out[1 + i] = name[i];
        }
        return out;
    }
    const has_trailing = base[base.len - 1] == '/';
    const base_trim = if (has_trailing) base[0 .. base.len - 1] else base;
    let out = try alloc.alloc(u8, base_trim.len + 1 + name.len);
    let i: usize = 0;
    while (i < base_trim.len) : (i += 1) {
        out[i] = base_trim[i];
    }
    out[base_trim.len] = '/';
    i = 0;
    while (i < name.len) : (i += 1) {
        out[base_trim.len + 1 + i] = name[i];
    }
    return out;
}

/// Extracts the final component name from a CFB path, or `null` for root.
pub fn nameFromPath(path: string): string? {
    let end = path.len;
    while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) {
        end -= 1;
    }
    if (end == 0) return null;
    let start = end;
    while (start > 0 && path[start - 1] != '/' && path[start - 1] != '\\') {
        start -= 1;
    }
    return path[start..end];
}

/// Returns the parent path slice of a canonical CFB path, or `null` for root.
pub fn parentPath(path: string): string? {
    let end = path.len;
    while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) {
        end -= 1;
    }
    if (end == 0) return null;
    while (end > 0 && path[end - 1] != '/' && path[end - 1] != '\\') {
        end -= 1;
    }
    if (end <= 1) return "/";
    return path[0 .. end - 1];
}
