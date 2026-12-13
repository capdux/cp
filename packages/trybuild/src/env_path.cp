// packages/trybuild/src/env_path.cp — Environment update mode, canonical paths, and directories
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/env.rs, src/path.rs, src/directory.rs)

import { Vec } from "cap:collections";

/// Controls how trybuild handles `.stderr` snapshots (`TRYBUILD=overwrite` vs default `wip`).
pub enum UpdateMode {
    Wip,
    Overwrite,
}

/// Parses the `TRYBUILD` environment variable value into an `UpdateMode`.
/// Returns null if the variable value is unrecognized.
pub fn parseUpdateEnv(val: string): UpdateMode? {
    if (val.len == 0 || val == "wip") {
        return UpdateMode.Wip;
    }
    if (val == "overwrite") {
        return UpdateMode.Overwrite;
    }
    return null;
}

/// Returns the canonical environment string for an `UpdateMode`.
pub fn updateModeName(mode: UpdateMode): string {
    match (mode) {
        UpdateMode.Wip => return "wip",
        UpdateMode.Overwrite => return "overwrite",
    }
}

/// String builder utility for path manipulation without external dependencies.
pub struct StrBuf {
    pub bytes: Vec<u8>;

    pub static fn new(): StrBuf {
        return StrBuf { bytes: Vec<u8>.new() };
    }

    pub fn deinit(*_) {
        _.bytes.deinit();
    }

    pub fn pushByte(*_, b: u8) {
        _.bytes.push(b);
    }

    pub fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len) {
            _.bytes.push(s[i]);
            i += 1;
        }
    }

    pub fn pushLine(*_, s: string) {
        _.pushStr(s);
        _.pushByte(10);
    }

    pub fn pushUsize(*_, n: usize) {
        if (n == 0) {
            _.pushByte(48);
            return;
        }
        let digits = Vec<u8>.new();
        defer digits.deinit();
        let v = n;
        while (v > 0) {
            digits.push((48 + (v % 10)) as u8);
            v = v / 10;
        }
        let i: usize = digits.len;
        while (i > 0) {
            i -= 1;
            _.pushByte(digits.data[i]);
        }
    }

    pub fn asSlice(): string {
        return _.bytes.data[0.._.bytes.len];
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn clear(*_) {
        _.bytes.clear();
    }
}

/// Checks if `haystack` starts with `prefix`.
pub fn strStartsWith(haystack: string, prefix: string): bool {
    if (prefix.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (haystack[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Checks if `haystack` ends with `suffix`.
pub fn strEndsWith(haystack: string, suffix: string): bool {
    if (suffix.len > haystack.len) {
        return false;
    }
    let offset = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (haystack[offset + i] != suffix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Finds the first byte index of `needle` inside `haystack`, or null if absent.
pub fn strFind(haystack: string, needle: string): usize? {
    if (needle.len == 0) {
        return 0;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    let limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) {
            if (haystack[i + j] != needle[j]) {
                matched = false;
                break;
            }
            j += 1;
        }
        if (matched) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Checks if `haystack` contains `needle`.
pub fn strContains(haystack: string, needle: string): bool {
    return strFind(haystack, needle) != null;
}

/// Checks if two byte slices / strings are equal.
pub fn strEquals(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Represents a normalized canonical filesystem path with POSIX-style `/` separators.
pub struct CanonicalPath {
    pub raw: string;

    pub static fn new(path: string): CanonicalPath {
        return CanonicalPath { raw: path };
    }

    pub fn isAbsolute(): bool {
        return _.raw.len > 0 && _.raw[0] == 47;
    }

    pub fn fileName(): string {
        if (_.raw.len == 0) {
            return "";
        }
        let end = _.raw.len;
        while (end > 0 && _.raw[end - 1] == 47) {
            end -= 1;
        }
        if (end == 0) {
            return "/";
        }
        let i = end;
        while (i > 0) {
            i -= 1;
            if (_.raw[i] == 47) {
                return _.raw[i + 1..end];
            }
        }
        return _.raw[0..end];
    }

    pub fn fileStem(): string {
        let fname = _.fileName();
        let i = fname.len;
        while (i > 0) {
            i -= 1;
            if (fname[i] == 46 && i > 0) {
                return fname[0..i];
            }
        }
        return fname;
    }

    pub fn extension(): string {
        let fname = _.fileName();
        let i = fname.len;
        while (i > 0) {
            i -= 1;
            if (fname[i] == 46 && i > 0) {
                return fname[i + 1..fname.len];
            }
        }
        return "";
    }

    pub fn parent(): string {
        if (_.raw.len == 0) {
            return "";
        }
        let end = _.raw.len;
        while (end > 1 && _.raw[end - 1] == 47) {
            end -= 1;
        }
        let i = end;
        while (i > 0) {
            i -= 1;
            if (_.raw[i] == 47) {
                if (i == 0) {
                    return "/";
                }
                return _.raw[0..i];
            }
        }
        return "";
    }
}

/// Directory abstraction matching `trybuild/src/directory.rs`.
pub struct Directory {
    pub path: string;

    pub static fn new(path: string): Directory {
        return Directory { path: path };
    }

    pub fn joinInto(buf: *StrBuf, segment: string) {
        buf.clear();
        if (segment.len > 0 && segment[0] == 47) {
            buf.pushStr(segment);
            return;
        }
        buf.pushStr(_.path);
        if (_.path.len > 0 && _.path[_.path.len - 1] != 47 && segment.len > 0) {
            buf.pushByte(47);
        }
        buf.pushStr(segment);
    }

    pub fn parent(): Directory? {
        let cp = CanonicalPath.new(_.path);
        let p = cp.parent();
        if (p.len == 0) {
            return null;
        }
        return Directory.new(p);
    }

    pub fn stripPrefix(full_path: string): string? {
        if (!strStartsWith(full_path, _.path)) {
            return null;
        }
        let rest = full_path[_.path.len..full_path.len];
        if (rest.len > 0 && rest[0] == 47) {
            return rest[1..rest.len];
        }
        return rest;
    }
}

/// Replaces the extension of `path` with `new_ext` (e.g. `.rs` -> `.stderr`) into `out`.
pub fn withExtensionInto(out: *StrBuf, path: string, new_ext: string) {
    out.clear();
    let i = path.len;
    let dot_pos: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == 47) {
            break;
        }
        if (path[i] == 46) {
            dot_pos = i;
            break;
        }
    }
    out.pushStr(path[0..dot_pos]);
    if (new_ext.len > 0) {
        out.pushByte(46);
        out.pushStr(new_ext);
    }
}
