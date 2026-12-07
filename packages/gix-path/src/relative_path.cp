// packages/gix-path/src/relative_path.cp — Validated Git-style relative path wrapper (mirrors gix_path::RelativePath)

const std = @import("std");
import { PathErrorKind } from "./convert.cp";
import { isAbsolute, windowsDrivePrefix } from "./util.cp";

/// A validated relative Git path:
/// - Always uses `/` separators
/// - Only normal components (no `.`, `..`, NUL, or platform drive prefixes)
/// - Never absolute
pub struct RelativePath {
    pub bytes: []const u8 = "";

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.bytes, other);
    }
}

/// Result of parsing/validating a `RelativePath`.
pub struct RelativePathResult {
    pub path: RelativePath = RelativePath {},
    pub err: PathErrorKind = PathErrorKind.None;
    pub invalid_component: []const u8 = "";

    pub fn isOk(): bool {
        return _.err == PathErrorKind.None;
    }
}

/// Validate a single path component according to Git path rules.
pub fn validateRelativeComponent(comp: []const u8): bool {
    if (comp.len == 0) return false;
    if (std.mem.eql(u8, comp, ".") or std.mem.eql(u8, comp, "..")) return false;
    for (i of 0..comp.len) {
        if (comp[i] == 0 or comp[i] == '/' or comp[i] == '\\') return false;
    }
    if (windowsDrivePrefix(comp) != null) return false;
    return true;
}

/// Validate `value` as a `RelativePath` (`TryFrom<&[u8]> for &RelativePath`).
pub fn relativePathFromBytes(value: []const u8): RelativePathResult {
    if (isAbsolute(value)) {
        return RelativePathResult {
            err: PathErrorKind.Validation,
            invalid_component: value,
        };
    }
    if (windowsDrivePrefix(value) != null) {
        return RelativePathResult {
            err: PathErrorKind.Validation,
            invalid_component: value,
        };
    }
    if (value.len == 0) {
        return RelativePathResult { path: RelativePath { bytes: value } };
    }

    let start: usize = 0;
    for (i of 0..value.len + 1) {
        if (i == value.len or value[i] == '/') {
            const comp = value[start..i];
            start = i + 1;
            if (comp.len == 0) {
                return RelativePathResult {
                    err: PathErrorKind.Validation,
                    invalid_component: value,
                };
            }
            if (!validateRelativeComponent(comp)) {
                return RelativePathResult {
                    err: PathErrorKind.Validation,
                    invalid_component: comp,
                };
            }
        }
    }

    return RelativePathResult {
        path: RelativePath { bytes: value },
        err: PathErrorKind.None,
    };
}

/// Validate `value` string as a `RelativePath`.
pub fn relativePathFromStr(value: string): RelativePathResult {
    return relativePathFromBytes(value);
}
