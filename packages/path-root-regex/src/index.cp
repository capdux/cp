// Source: npm/path-root-regex@0.1.2 (https://github.com/regexhq/path-root-regex, MIT) | Upstream LOC: 13 -> CP LOC: 13 (100.0%)
import { isAlpha } from "cap:ascii";
pub const PATH_ROOT_PATTERN: []const u8 = "^([a-zA-Z]:|[\\\\/]{2}[^\\\\/]+[\\\\/]+[^\\\\/]+)?([\\\\/])?";
pub struct PathRootMatch { pub root: []const u8, pub device: []const u8, pub sep: []const u8 }
fn isSlash(c: u8): bool { return c == '/' || c == '\\'; }
pub fn pathRootRegex(): []const u8 { return PATH_ROOT_PATTERN; }
pub fn matchPathRoot(filepath: []const u8): PathRootMatch {
    let devEnd: usize = 0;
    if (filepath.len >= 2 && isAlpha(filepath[0]) && filepath[1] == ':') { devEnd = 2; }
    else if (filepath.len >= 5 && isSlash(filepath[0]) && isSlash(filepath[1]) && !isSlash(filepath[2])) { let i: usize = 2; while (i < filepath.len && !isSlash(filepath[i])) : (i += 1) {} const s = i; while (i < filepath.len && isSlash(filepath[i])) : (i += 1) {} const sh = i; while (i < filepath.len && !isSlash(filepath[i])) : (i += 1) {} if (s > 2 && sh > s && i > sh) devEnd = i; }
    const rootEnd: usize = if (devEnd < filepath.len && isSlash(filepath[devEnd])) devEnd + 1 else devEnd;
    return PathRootMatch{ root: filepath[0..rootEnd], device: filepath[0..devEnd], sep: filepath[devEnd..rootEnd] }; }
pub fn execPathRoot(filepath: []const u8): []const u8 { return matchPathRoot(filepath).root; }
