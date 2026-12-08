// packages/gix-glob/src/parse.cp
pub const GLOB_CHARACTERS: []const u8 = "*?[\\";

pub struct PatternMode {
    pub bits: u32,
    pub const NO_SUB_DIR: u32 = 1 << 0;
    pub const ENDS_WITH: u32 = 1 << 1;
    pub const MUST_BE_DIR: u32 = 1 << 2;
    pub const NEGATIVE: u32 = 1 << 3;
    pub const ABSOLUTE: u32 = 1 << 4;

    pub static fn empty(): PatternMode { return PatternMode { bits: 0 }; }
    pub static fn fromBits(bits: u32): PatternMode { return PatternMode { bits: bits & 0x1F }; }
    pub static fn fromBitsRetain(bits: u32): PatternMode { return PatternMode { bits: bits }; }
    pub static fn all(): PatternMode { return PatternMode { bits: NO_SUB_DIR | ENDS_WITH | MUST_BE_DIR | NEGATIVE | ABSOLUTE }; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(flag: u32): bool { return (_.bits & flag) == flag; }
    pub fn containsMode(other: PatternMode): bool { return (_.bits & other.bits) == other.bits; }
    pub fn intersects(other: PatternMode): bool { return (_.bits & other.bits) != 0; }
    pub fn insert(*_, flag: u32) { _.bits |= flag; }
    pub fn remove(*_, flag: u32) { _.bits &= ~flag; }
    pub fn bitOr(other: PatternMode): PatternMode { return PatternMode { bits: _.bits | other.bits }; }
    pub fn bitAnd(other: PatternMode): PatternMode { return PatternMode { bits: _.bits & other.bits }; }
    pub fn eq(other: PatternMode): bool { return _.bits == other.bits; }
}

pub struct ParsedPattern {
    pub text: []const u8,
    pub mode: PatternMode,
    pub first_wildcard_pos: usize?,
}

pub fn isAsciiWhitespace(b: u8): bool { return b == ' ' || b == '\t' || b == '\n' || b == 0x0c || b == '\r'; }
pub fn isGlobChar(b: u8): bool { return b == '*' || b == '?' || b == '[' || b == '\\'; }

pub fn containsByte(haystack: []const u8, needle: u8): bool {
    for (b of haystack) if (b == needle) return true;
    return false;
}

pub fn firstWildcardPos(pat: []const u8): usize? {
    for (i of 0..pat.len) if (isGlobChar(pat[i])) return @as(usize, @intCast(i));
    return null;
}

fn allAsciiWhitespace(slice: []const u8): bool {
    for (b of slice) if (!isAsciiWhitespace(b)) return false;
    return true;
}

pub fn parsePattern(raw_pat: []const u8, may_alter: bool): ParsedPattern? {
    let mode = PatternMode.empty();
    let pat = raw_pat;
    if (pat.len == 0) return null;
    if (may_alter) {
        if (pat[0] == '!') {
            mode.insert(PatternMode.NEGATIVE);
            pat = pat[1..];
        } else if (pat[0] == '\\' && pat.len >= 2 && (pat[1] == '!' || pat[1] == '#')) {
            pat = pat[1..];
        }
    }
    if (allAsciiWhitespace(pat)) return null;
    if (pat.len > 0 && pat[0] == '/') {
        mode.insert(PatternMode.ABSOLUTE);
        pat = pat[1..];
    }
    if (pat.len > 0 && pat[pat.len - 1] == '/') {
        mode.insert(PatternMode.MUST_BE_DIR);
        pat = pat[0..pat.len - 1];
    }
    if (!containsByte(pat, '/')) mode.insert(PatternMode.NO_SUB_DIR);
    if (pat.len > 0 && pat[0] == '*' && firstWildcardPos(pat[1..]) == null) mode.insert(PatternMode.ENDS_WITH);
    return ParsedPattern { text: pat, mode: mode, first_wildcard_pos: firstWildcardPos(pat) };
}
