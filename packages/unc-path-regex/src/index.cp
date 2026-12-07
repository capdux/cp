// Source: npm/unc-path-regex@0.1.2 (https://github.com/regexhq/unc-path-regex, MIT) | Upstream LOC: 5 -> CP LOC: 5 (100.0%)
pub const UNC_PATH_PATTERN: []const u8 = "^[\\\\/]{2,}[^\\\\/]+[\\\\/]+[^\\\\/]+";
pub fn uncPathRegex(): []const u8 { return UNC_PATH_PATTERN; }
pub fn matchUncPath(s: []const u8): ([]const u8)? { let i: usize = 0; while (i < s.len && (s[i] == '\\' || s[i] == '/')) : (i += 1) {} if (i < 2) return null; const h = i; while (i < s.len && s[i] != '\\' && s[i] != '/') : (i += 1) {} if (i == h) return null; const p = i; while (i < s.len && (s[i] == '\\' || s[i] == '/')) : (i += 1) {} if (i == p) return null; const sh = i; while (i < s.len && s[i] != '\\' && s[i] != '/') : (i += 1) {} if (i == sh) return null; return s[0..i]; }
pub fn testUncPath(s: []const u8): bool { return matchUncPath(s) != null; }
