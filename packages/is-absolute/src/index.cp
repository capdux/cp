// Source: npm/is-absolute@1.0.0 (https://github.com/jonschlinkert/is-absolute, MIT) | Upstream LOC: 47 -> CP LOC: 46 (97.9%)
const builtin = @import("builtin");
import {
    isAbsolutePosix,
    isAbsoluteWindows,
    isDriveLetter,
    isSeparatorWindows,
} from "cap:path";

pub fn posix(fp: []const u8): bool {
    return isAbsolutePosix(fp);
}

pub fn isUnc(fp: []const u8): bool {
    return fp.len >= 2 && fp[0] == '\\' && fp[1] == '\\';
}

pub fn isRelative(fp: []const u8): bool {
    if (fp.len == 0) return true;
    if (isSeparatorWindows(fp[0])) return false;
    if (fp.len >= 2 && isDriveLetter(fp[0]) && fp[1] == ':') {
        return fp.len < 3 || !isSeparatorWindows(fp[2]);
    }
    return true;
}

pub fn isRelativePosix(fp: []const u8): bool {
    return !posix(fp);
}

pub fn win32(fp: []const u8): bool {
    if (isAbsoluteWindows(fp)) {
        return true;
    }
    if (isUnc(fp)) {
        return true;
    }
    return !isRelative(fp);
}

pub fn isAbsolute(fp: []const u8): bool {
    if (builtin.os.tag == .windows) {
        return win32(fp);
    }
    return posix(fp);
}
