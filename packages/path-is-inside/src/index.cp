// Source: npm/path-is-inside@1.0.2 (https://github.com/domenic/path-is-inside, WTFPL OR MIT) | Upstream LOC: 28 -> CP LOC: 29 (103.6%)
const builtin = @import("builtin");
import { eqIgnoreCase, strEq } from "cap:ascii";

/// Tests whether `the_path` is inside (or equal to) `potential_parent` using the host platform separator and case rules.
pub fn pathIsInside(the_path: []const u8, potential_parent: []const u8): bool {
    const is_win = builtin.os.tag == .windows;
    const sep: u8 = if (is_win) '\\' else '/';
    return pathIsInsideWithPlatform(the_path, potential_parent, sep, is_win);
}

/// Tests whether `the_path` is inside (or equal to) `potential_parent` with explicit separator and case sensitivity.
pub fn pathIsInsideWithPlatform(the_path: []const u8, potential_parent: []const u8, sep: u8, case_insensitive: bool): bool {
    const p = stripTrailingSep(the_path, sep);
    const parent = stripTrailingSep(potential_parent, sep);
    if (p.len < parent.len) return false;

    const prefix = p[0..parent.len];
    const matches = if (case_insensitive) eqIgnoreCase(prefix, parent) else strEq(prefix, parent);
    if (!matches) return false;
    return p.len == parent.len || p[parent.len] == sep;
}

fn stripTrailingSep(the_path: []const u8, sep: u8): []const u8 {
    if (the_path.len > 0 && the_path[the_path.len - 1] == sep) {
        return the_path[0 .. the_path.len - 1];
    }
    return the_path;
}
