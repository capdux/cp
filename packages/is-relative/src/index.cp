// Source: npm/is-relative@1.0.0 (https://github.com/jonschlinkert/is-relative, MIT) | Upstream LOC: 12 -> CP LOC: 12 (100.0%)
import { isUnc, isRelative as isWinRelative } from "is-absolute";
import { isAbsolutePosix } from "cap:path";

pub fn isRelative(filepath: []const u8): bool {
    // Windows UNC paths and rooted/drive-rooted paths are always absolute.
    return !isUnc(filepath) && isWinRelative(filepath);
}

pub fn isRelativePosix(filepath: []const u8): bool {
    return !isAbsolutePosix(filepath);
}
