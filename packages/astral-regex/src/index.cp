// Source: npm/astral-regex@2.0.0 (https://github.com/kevva/astral-regex, MIT) | Upstream LOC: 6 -> CP LOC: 7 (116.7%)
pub const ASTRAL_PATTERN: []const u8 = "[\\uD800-\\uDBFF][\\uDC00-\\uDFFF]";
pub const ASTRAL_EXACT_PATTERN: []const u8 = "^[\\uD800-\\uDBFF][\\uDC00-\\uDFFF]$";
pub fn isSurrogatePair(hi: u16, lo: u16) -> bool { return hi >= 0xD800 && hi <= 0xDBFF && lo >= 0xDC00 && lo <= 0xDFFF; }
pub fn isAstralUtf8At(s: []const u8, i: usize) -> bool { return i + 4 <= s.len && s[i] >= 0xF0 && s[i] <= 0xF4 && (s[i + 1] & 0xC0) == 0x80 && (s[i + 2] & 0xC0) == 0x80 && (s[i + 3] & 0xC0) == 0x80 && !(s[i] == 0xF0 && s[i + 1] < 0x90) && !(s[i] == 0xF4 && s[i + 1] > 0x8F); }
pub fn isExactAstral(s: []const u8) -> bool { return s.len == 4 && isAstralUtf8At(s, 0); }
pub fn hasAstral(s: []const u8) -> bool { let i: usize = 0; while (i < s.len) : (i += 1) { if (isAstralUtf8At(s, i)) return true; } return false; }
