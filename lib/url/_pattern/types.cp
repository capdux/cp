// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// packages/urlpattern/src/types.cp — Core data types and ASCII helpers.

pub const MAX_GROUPS: usize = 32;

/// WHATWG `URLPatternInit` dictionary for initializing or matching a `URLPattern`.
pub struct URLPatternInit {
    pub protocol: string? = null,
    pub username: string? = null,
    pub password: string? = null,
    pub hostname: string? = null,
    pub port: string? = null,
    pub pathname: string? = null,
    pub search: string? = null,
    pub hash: string? = null,
    pub baseURL: string? = null,
}

/// WHATWG `URLPatternOptions` dictionary.
pub struct URLPatternOptions {
    pub ignoreCase: bool = false,
}

/// A single captured group (`name` -> `value`, where `value` is `null` if an optional group did not participate).
pub struct URLPatternGroup {
    pub name: string,
    pub value: string?,
}

/// WHATWG `URLPatternComponentResult` containing the matched component input and its captured groups.
pub struct URLPatternComponentResult {
    pub input: string,
    pub groups: [MAX_GROUPS]URLPatternGroup,
    pub group_count: usize,

    pub static fn empty(inp: string): URLPatternComponentResult {
        return URLPatternComponentResult{
            input: inp,
            groups: [URLPatternGroup{ name: "", value: null }; MAX_GROUPS],
            group_count: 0,
        };
    }

    /// Look up a captured group value by name (e.g. `"id"`, `"0"`).
    /// Returns `null` if the group does not exist or did not match (optional).
    pub fn get(name: string): string? {
        let i: usize = 0;
        while (i < _.group_count) : (i += 1) {
            if (upEq(_.groups[i].name, name)) {
                return _.groups[i].value;
            }
        }
        return null;
    }

    /// Returns true if a group with `name` exists in this component result (even if its value is `null`).
    pub fn has(name: string): bool {
        let i: usize = 0;
        while (i < _.group_count) : (i += 1) {
            if (upEq(_.groups[i].name, name)) {
                return true;
            }
        }
        return false;
    }

    /// Returns the number of captured groups in this component.
    pub fn count(): usize {
        return _.group_count;
    }
}

/// WHATWG `URLPatternResult` containing per-component match results for all 8 URL components.
pub struct URLPatternResult {
    pub protocol: URLPatternComponentResult,
    pub username: URLPatternComponentResult,
    pub password: URLPatternComponentResult,
    pub hostname: URLPatternComponentResult,
    pub port: URLPatternComponentResult,
    pub pathname: URLPatternComponentResult,
    pub search: URLPatternComponentResult,
    pub hash: URLPatternComponentResult,
}

/// Parsed URL components normalized for WHATWG URLPattern matching.
pub struct ParsedUrlComponents {
    pub protocol: string,
    pub username: string,
    pub password: string,
    pub hostname: string,
    pub port: string,
    pub pathname: string,
    pub search: string,
    pub hash: string,
    pub ok: bool,
    pub has_opaque_path: bool = false,
}

pub fn upToLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

pub fn upEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn upEqCI(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (upToLower(a[i]) != upToLower(b[i])) return false;
    }
    return true;
}

pub fn upStartsWith(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return upEq(s[0..prefix.len], prefix);
}

pub fn upStartsWithCI(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return upEqCI(s[0..prefix.len], prefix);
}

pub fn upIsAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

pub fn upIsDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn upIsWord(c: u8): bool {
    return upIsAlpha(c) || upIsDigit(c) || c == '_';
}

pub fn upIsSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

pub fn upIsIdentStart(c: u8): bool {
    return upIsAlpha(c) || c == '_' || c == '$';
}

pub fn upIsIdentPart(c: u8): bool {
    return upIsIdentStart(c) || upIsDigit(c);
}

pub struct Utf8Decoded {
    pub cp: u32,
    pub len: usize,
}

/// Decode one UTF-8 code point starting at `s[pos]`.
pub fn decodeUtf8(s: string, pos: usize): Utf8Decoded {
    if (pos >= s.len) return Utf8Decoded{ cp: 0, len: 0 };
    const b0 = s[pos];
    if (b0 < 0x80) {
        return Utf8Decoded{ cp: @as(u32, b0), len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.len) {
        const b1 = s[pos + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp = ((@as(u32, b0 & 0x1F)) << 6) | @as(u32, b1 & 0x3F);
            if (cp >= 0x80) return Utf8Decoded{ cp: cp, len: 2 };
        }
    } else if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = ((@as(u32, b0 & 0x0F)) << 12) | ((@as(u32, b1 & 0x3F)) << 6) | @as(u32, b2 & 0x3F);
            if (cp >= 0xD800 && cp <= 0xDFFF) {
                return Utf8Decoded{ cp: 0xFFFD, len: 3 };
            }
            if (cp >= 0x800) {
                return Utf8Decoded{ cp: cp, len: 3 };
            }
        }
    } else if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        const b3 = s[pos + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = ((@as(u32, b0 & 0x07)) << 18) | ((@as(u32, b1 & 0x3F)) << 12) | ((@as(u32, b2 & 0x3F)) << 6) | @as(u32, b3 & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                return Utf8Decoded{ cp: cp, len: 4 };
            }
        }
    }
    return Utf8Decoded{ cp: 0xFFFD, len: 1 };
}

/// ECMAScript `IdentifierStart` (`$`, `_`, or Unicode `ID_Start`).
pub fn isUnicodeIdStart(cp: u32): bool {
    if (cp < 0x80) {
        return upIsIdentStart(@as(u8, @truncate(cp)));
    }
    if (cp == 0xFFFD) return false;
    // Latin-1 Supplement
    if (cp == 0x00AA || cp == 0x00B5 || cp == 0x00BA) return true;
    if (cp >= 0x00C0 && cp <= 0x00D6) return true;
    if (cp >= 0x00D8 && cp <= 0x00F6) return true;
    if (cp >= 0x00F8 && cp <= 0x02C1) return true;
    if (cp >= 0x02C6 && cp <= 0x02D1) return true;
    if (cp >= 0x02E0 && cp <= 0x02E4) return true;
    if (cp == 0x02EC || cp == 0x02EE) return true;
    // Greek, Cyrillic, Armenian, Hebrew, Arabic, Indic, etc.
    if (cp >= 0x0370 && cp <= 0x0374) return true;
    if (cp == 0x0376 || cp == 0x0377 || (cp >= 0x037A && cp <= 0x037D) || cp == 0x037F) return true;
    if (cp == 0x0386 || (cp >= 0x0388 && cp <= 0x038A) || cp == 0x038C) return true;
    if ((cp >= 0x038E && cp <= 0x03A1) || (cp >= 0x03A3 && cp <= 0x03F5)) return true;
    if ((cp >= 0x03F7 && cp <= 0x0481) || (cp >= 0x048A && cp <= 0x052F)) return true;
    if ((cp >= 0x0531 && cp <= 0x0556) || cp == 0x0559 || (cp >= 0x0560 && cp <= 0x0588)) return true;
    if ((cp >= 0x05D0 && cp <= 0x05EA) || (cp >= 0x05EF && cp <= 0x05F2)) return true;
    if ((cp >= 0x0620 && cp <= 0x064A) || (cp >= 0x066E && cp <= 0x066F) || (cp >= 0x0671 && cp <= 0x06D3)) return true;
    if (cp == 0x06D5 || cp == 0x06E5 || cp == 0x06E6 || cp == 0x06EE || cp == 0x06EF) return true;
    if ((cp >= 0x06FA && cp <= 0x06FC) || cp == 0x06FF) return true;
    if ((cp >= 0x0904 && cp <= 0x0939) || cp == 0x093D || cp == 0x0950 || (cp >= 0x0958 && cp <= 0x0961)) return true;
    // Phonetic / Latin Extended Additional / Greek Extended
    if ((cp >= 0x1D00 && cp <= 0x1DBF) || (cp >= 0x1E00 && cp <= 0x1FBC)) return true;
    if (cp == 0x1885 || cp == 0x1886) return true;
    // Other_ID_Start & Letterlike Symbols (including U+2118 ℘, U+212E ℮)
    if (cp == 0x2102 || cp == 0x2107 || (cp >= 0x210A && cp <= 0x2113) || cp == 0x2115) return true;
    if ((cp >= 0x2118 && cp <= 0x211D) || cp == 0x2124 || cp == 0x2126 || cp == 0x2128) return true;
    if ((cp >= 0x212A && cp <= 0x2139) || (cp >= 0x213C && cp <= 0x213F)) return true;
    if ((cp >= 0x2145 && cp <= 0x2149) || cp == 0x214E || (cp >= 0x2160 && cp <= 0x2188)) return true;
    if (cp >= 0x2C00 && cp <= 0x2CE4) return true;
    // CJK, Kana, Hangul, Fullwidth Latin
    if ((cp >= 0x3005 && cp <= 0x3007) || (cp >= 0x3021 && cp <= 0x3029)) return true;
    if ((cp >= 0x3031 && cp <= 0x3035) || (cp >= 0x3038 && cp <= 0x303C)) return true;
    if ((cp >= 0x3041 && cp <= 0x3096) || (cp >= 0x309B && cp <= 0x309F)) return true;
    if ((cp >= 0x30A1 && cp <= 0x30FA) || (cp >= 0x30FC && cp <= 0x30FF)) return true;
    if ((cp >= 0x3105 && cp <= 0x312F) || (cp >= 0x3131 && cp <= 0x318E)) return true;
    if ((cp >= 0x31A0 && cp <= 0x31BF) || (cp >= 0x31F0 && cp <= 0x31FF)) return true;
    if ((cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0x4E00 && cp <= 0xA48C)) return true;
    if ((cp >= 0xA4D0 && cp <= 0xA4FD) || (cp >= 0xAC00 && cp <= 0xD7A3)) return true;
    if ((cp >= 0xF900 && cp <= 0xFA6D) || (cp >= 0xFA70 && cp <= 0xFAD9)) return true;
    if ((cp >= 0xFF21 && cp <= 0xFF3A) || (cp >= 0xFF41 && cp <= 0xFF5A)) return true;
    if ((cp >= 0xFF66 && cp <= 0xFFBE) || (cp >= 0xFFC2 && cp <= 0xFFC7)) return true;
    if ((cp >= 0xFFCA && cp <= 0xFFCF) || (cp >= 0xFFD2 && cp <= 0xFFD7) || (cp >= 0xFFDA && cp <= 0xFFDC)) return true;
    // Supplementary Multilingual Plane scripts (e.g. Deseret U+10400..U+1044F, Shavian U+10450..U+1047F)
    if ((cp >= 0x10000 && cp <= 0x1049D) || (cp >= 0x104B0 && cp <= 0x104D3) || (cp >= 0x104D8 && cp <= 0x104FB)) return true;
    // Supplementary Ideographic Plane (CJK Ext B..G, e.g. U+20000 𠀀)
    if ((cp >= 0x20000 && cp <= 0x2A6DF) || (cp >= 0x2A700 && cp <= 0x2B739)) return true;
    if ((cp >= 0x2B740 && cp <= 0x2B81D) || (cp >= 0x2B820 && cp <= 0x2CEA1)) return true;
    if ((cp >= 0x2CEB0 && cp <= 0x2EBE0) || (cp >= 0x2F800 && cp <= 0x2FA1D)) return true;
    if (cp >= 0x30000 && cp <= 0x3134A) return true;
    return false;
}

/// ECMAScript `IdentifierPart` (`$`, `_`, ZWNJ, ZWJ, or Unicode `ID_Continue`).
pub fn isUnicodeIdContinue(cp: u32): bool {
    if (cp < 0x80) {
        return upIsIdentPart(@as(u8, @truncate(cp)));
    }
    if (isUnicodeIdStart(cp)) return true;
    if (cp == 0x200C || cp == 0x200D || cp == 0x00B7 || cp == 0x0387 || cp == 0x19DA) return true;
    if (cp >= 0x0300 && cp <= 0x036F) return true;
    if (cp >= 0x0483 && cp <= 0x0487) return true;
    if (cp >= 0x0591 && cp <= 0x05BD) return true;
    if (cp >= 0x064B && cp <= 0x065F) return true;
    if (cp >= 0x1369 && cp <= 0x1371) return true;
    if (cp == 0x203F || cp == 0x2040) return true;
    // Variation Selectors (FE00..FE0F) & Variation Selectors Supplement (E0100..E01EF)
    if (cp >= 0xFE00 && cp <= 0xFE0F) return true;
    if (cp >= 0xE0100 && cp <= 0xE01EF) return true;
    return false;
}
