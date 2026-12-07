// Source: npm/remove-trailing-separator@1.1.0 (https://github.com/darsain/remove-trailing-separator, ISC) | Upstream LOC: 17 -> CP LOC: 20 (117.6%)
const builtin = @import("builtin");

const IS_WIN: bool = builtin.os.tag == .windows;

fn isSeparator(str: []const u8, i: usize, is_win: bool): bool {
    const ch = str[i];
    return i > 0 && (ch == '/' || (is_win && ch == '\\'));
}

pub fn removeTrailingSeparatorWith(str: []const u8, is_win: bool): []const u8 {
    if (str.len < 3) return str;
    let i: usize = str.len - 1;
    while (isSeparator(str, i, is_win)) i -= 1;
    return str[0..(i + 1)];
}

pub fn removeTrailingSeparator(str: []const u8): []const u8 {
    return removeTrailingSeparatorWith(str, IS_WIN);
}
