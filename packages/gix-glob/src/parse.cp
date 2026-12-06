// packages/gix-glob/src/parse.cp
// 1:1 port of gix-glob 0.30.0 `src/parse.rs`

/// Characters that act as glob wildcards or escape introductions (`*`, `?`, `[`, `\`).
pub const GLOB_CHARACTERS: []const u8 = "*?[\\";

/// Information about a `Pattern`.
///
/// Its main purpose is to accelerate pattern matching, or to negate the match result or to
/// keep special rules only applicable when matching paths.
///
/// The mode is typically created when parsing the pattern by inspecting it and isn't typically handled by the user.
pub struct PatternMode {
    pub bits: u32,

    /// The pattern does not contain a sub-directory and doesn't contain slashes after removing the trailing one.
    pub const NO_SUB_DIR: u32 = 1 << 0;
    /// A pattern that is '*literal', meaning that it ends with what's given here.
    pub const ENDS_WITH: u32 = 1 << 1;
    /// The pattern must match a directory, and not a file.
    pub const MUST_BE_DIR: u32 = 1 << 2;
    /// The pattern matches, but should be negated. Note that this mode has to be checked and applied by the caller.
    pub const NEGATIVE: u32 = 1 << 3;
    /// The pattern starts with a slash and thus matches only from the beginning.
    pub const ABSOLUTE: u32 = 1 << 4;

    pub static fn empty(): PatternMode {
        return PatternMode { bits: 0 };
    }

    pub static fn fromBits(bits: u32): PatternMode {
        return PatternMode { bits: bits & 0x1F };
    }

    pub static fn fromBitsRetain(bits: u32): PatternMode {
        return PatternMode { bits: bits };
    }

    pub static fn all(): PatternMode {
        return PatternMode { bits: NO_SUB_DIR | ENDS_WITH | MUST_BE_DIR | NEGATIVE | ABSOLUTE };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(flag: u32): bool {
        return (_.bits & flag) == flag;
    }

    pub fn containsMode(other: PatternMode): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: PatternMode): bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn insert(*_, flag: u32) {
        _.bits |= flag;
    }

    pub fn remove(*_, flag: u32) {
        _.bits &= ~flag;
    }

    pub fn bitOr(other: PatternMode): PatternMode {
        return PatternMode { bits: _.bits | other.bits };
    }

    pub fn bitAnd(other: PatternMode): PatternMode {
        return PatternMode { bits: _.bits & other.bits };
    }

    pub fn eq(other: PatternMode): bool {
        return _.bits == other.bits;
    }
}

/// Result of parsing a raw byte slice into a pattern slice, mode flags, and first wildcard offset.
pub struct ParsedPattern {
    pub text: []const u8,
    pub mode: PatternMode,
    pub first_wildcard_pos: usize?,
}

/// Returns true if byte `b` is an ASCII whitespace character (`' '`, `\t`, `\n`, `\x0c`, `\r`).
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == 0x0c || b == '\r';
}

/// Returns true if byte `b` is in `GLOB_CHARACTERS` (`*`, `?`, `[`, `\`).
pub fn isGlobChar(b: u8): bool {
    return b == '*' || b == '?' || b == '[' || b == '\\';
}

/// Returns true if `haystack` contains byte `needle`.
pub fn containsByte(haystack: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) return true;
        i += 1;
    }
    return false;
}

/// Returns the byte position in `pat` of the first `*`, `?`, `[`, or `\`, or `null`.
pub fn firstWildcardPos(pat: []const u8): usize? {
    let i: usize = 0;
    while (i < pat.len) {
        if (isGlobChar(pat[i])) return i;
        i += 1;
    }
    return null;
}

/// Returns true if every byte in `slice` is ASCII whitespace.
fn allAsciiWhitespace(slice: []const u8): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!isAsciiWhitespace(slice[i])) return false;
        i += 1;
    }
    return true;
}

/// A sloppy parser that performs only the most basic checks, providing additional information
/// using `PatternMode` flags.
///
/// If `may_alter` is `false`, we won't parse leading `!` or its escaped form.
///
/// Returns `ParsedPattern` containing `(text, mode, first_wildcard_pos)` or `null` if empty/whitespace-only.
pub fn parsePattern(raw_pat: []const u8, may_alter: bool): ParsedPattern? {
    let mode = PatternMode.empty();
    let pat = raw_pat;
    if (pat.len == 0) {
        return null;
    }
    if (may_alter) {
        if (pat[0] == '!') {
            mode.insert(PatternMode.NEGATIVE);
            pat = pat[1..];
        } else if (pat[0] == '\\') {
            if (pat.len >= 2 && (pat[1] == '!' || pat[1] == '#')) {
                pat = pat[1..];
            }
        }
    }
    if (allAsciiWhitespace(pat)) {
        return null;
    }
    if (pat.len > 0 && pat[0] == '/') {
        mode.insert(PatternMode.ABSOLUTE);
        pat = pat[1..];
    }
    if (pat.len > 0 && pat[pat.len - 1] == '/') {
        mode.insert(PatternMode.MUST_BE_DIR);
        pat = pat[0..pat.len - 1];
    }

    if (!containsByte(pat, '/')) {
        mode.insert(PatternMode.NO_SUB_DIR);
    }
    if (pat.len > 0 && pat[0] == '*') {
        if (firstWildcardPos(pat[1..]) == null) {
            mode.insert(PatternMode.ENDS_WITH);
        }
    }

    let pos_of_first_wildcard = firstWildcardPos(pat);
    return ParsedPattern {
        text: pat,
        mode: mode,
        first_wildcard_pos: pos_of_first_wildcard,
    };
}
