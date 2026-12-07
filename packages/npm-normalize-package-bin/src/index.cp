// Source: npm/npm-normalize-package-bin@6.0.0 (https://github.com/npm/npm-normalize-package-bin, ISC) | Upstream LOC: 64 -> CP LOC: 355 (554.7%)
//
// Turn any flavor of allowable package.json `bin` field (string, array, or object)
// into a properly sanitized, normalized bin map object.
// Ported 1:1 from `npm-normalize-package-bin@6.0.0`.

const std = @import("std");

/// Input representation of a `bin` entry in a package manifest.
/// A `null` target represents a non-string value in a raw JS object.
pub struct BinEntry {
    pub key: []const u8,
    pub target: ([]const u8)?,
}

/// Discriminator for the raw `pkg.bin` field type in `package.json`.
pub enum BinFieldKind {
    None,
    String,
    Array,
    Object,
    Invalid,
}

/// Input package manifest passed to `normalize(...)`.
pub struct PackageManifest {
    pub name: ([]const u8)? = null,
    pub bin_kind: BinFieldKind = BinFieldKind.None,
    pub bin_str: ([]const u8)? = null,
    pub bin_arr: []const []const u8 = &.{},
    pub bin_obj: []const BinEntry = &.{},

    /// Create a manifest with no `bin` field.
    pub static fn empty(pkg_name: ([]const u8)?): PackageManifest {
        return PackageManifest{
            .name = pkg_name,
            .bin_kind = BinFieldKind.None,
        };
    }

    /// Create a manifest with a string `bin` field.
    pub static fn withString(pkg_name: ([]const u8)?, bin_path: []const u8): PackageManifest {
        return PackageManifest{
            .name = pkg_name,
            .bin_kind = BinFieldKind.String,
            .bin_str = bin_path,
        };
    }

    /// Create a manifest with an array `bin` field.
    pub static fn withArray(pkg_name: ([]const u8)?, bin_paths: []const []const u8): PackageManifest {
        return PackageManifest{
            .name = pkg_name,
            .bin_kind = BinFieldKind.Array,
            .bin_arr = bin_paths,
        };
    }

    /// Create a manifest with an object `bin` field.
    pub static fn withObject(pkg_name: ([]const u8)?, entries: []const BinEntry): PackageManifest {
        return PackageManifest{
            .name = pkg_name,
            .bin_kind = BinFieldKind.Object,
            .bin_obj = entries,
        };
    }

    /// Create a manifest with an invalid (non-string, non-array, non-object) `bin` field.
    pub static fn withInvalid(pkg_name: ([]const u8)?): PackageManifest {
        return PackageManifest{
            .name = pkg_name,
            .bin_kind = BinFieldKind.Invalid,
        };
    }
}

/// Sanitized `(command -> relative_path)` pair inside a normalized `bin` map.
pub struct CleanBinEntry {
    pub key: []const u8,
    pub value: []const u8,
}

/// Normalized package manifest returned by `normalize(...)`.
/// When `bin` is `null`, the `bin` property was deleted (`removeBin`).
pub struct NormalizedPackage {
    pub name: ([]const u8)?,
    pub bin: ([]CleanBinEntry)?,
    allocator: std.mem.Allocator,

    /// Look up a normalized bin target by command name.
    pub fn get(key: []const u8): ([]const u8)? {
        if (entries := _.bin) {
            for (entry of entries) {
                if (std.mem.eql(u8, entry.key, key)) {
                    return entry.value;
                }
            }
        }
        return null;
    }

    /// Return the number of sanitized bin entries (0 when `bin` was removed).
    pub fn count(): usize {
        if (entries := _.bin) {
            return entries.len;
        }
        return 0;
    }

    /// Return whether a normalized `bin` map is present.
    pub fn hasBin(): bool {
        return _.bin != null;
    }

    /// Release all heap-allocated strings and slice memory.
    pub fn deinit(*_) {
        if (entries := _.bin) {
            for (entry of entries) {
                _.allocator.free(entry.key);
                _.allocator.free(entry.value);
            }
            _.allocator.free(entries);
            _.bin = null;
        }
    }
}

/// POSIX `path.basename` implementation matching Node's behavior for slash-separated paths.
pub fn posixBasename(input: []const u8): []const u8 {
    if (input.len == 0) {
        return "";
    }
    let end: usize = input.len;
    while (end > 0 and input[end - 1] == '/') {
        end -= 1;
    }
    if (end == 0) {
        return "";
    }
    let start: usize = end;
    while (start > 0 and input[start - 1] != '/') {
        start -= 1;
    }
    return input[start..end];
}

/// Equivalent of `path.posix.join('/', input).slice(1)`:
/// resolves `.` and `..` segments clamped at root `/`, collapses redundant slashes,
/// and strips the leading slash.
pub fn posixJoinRootSlice(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let segs: std.ArrayList([]const u8) = .empty;
    defer segs.deinit(allocator);

    let it = std.mem.splitScalar(u8, input, '/');
    while (seg := it.next()) {
        if (seg.len == 0 or std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (segs.items.len > 0) {
                * = segs.pop();
            }
            continue;
        }
        try segs.append(allocator, seg);
    }

    if (segs.items.len == 0) {
        return allocator.dupe(u8, "");
    }

    let total_len: usize = 0;
    let idx: usize = 0;
    while (idx < segs.items.len) {
        if (idx > 0) {
            total_len += 1;
        }
        total_len += segs.items[idx].len;
        idx += 1;
    }

    let out = try allocator.alloc(u8, total_len);
    let pos: usize = 0;
    idx = 0;
    while (idx < segs.items.len) {
        if (idx > 0) {
            out[pos] = '/';
            pos += 1;
        }
        const seg = segs.items[idx];
        @memcpy(out[pos .. pos + seg.len], seg);
        pos += seg.len;
        idx += 1;
    }
    return out;
}

/// Sanitize a bin command key:
/// `join('/', basename(binKey.replace(/\\|:/g, '/'))).slice(1)`
pub fn sanitizeBinKey(allocator: std.mem.Allocator, bin_key: []const u8): ![]u8 {
    let replaced = try allocator.alloc(u8, bin_key.len);
    defer allocator.free(replaced);
    let i: usize = 0;
    while (i < bin_key.len) {
        const ch = bin_key[i];
        if (ch == '\\' or ch == ':') {
            replaced[i] = '/';
        } else {
            replaced[i] = ch;
        }
        i += 1;
    }
    const base = posixBasename(replaced);
    return posixJoinRootSlice(allocator, base);
}

/// Sanitize a bin target path:
/// `join('/', target.replace(/\\/g, '/')).replace(/\\/g, '/').slice(1)`
pub fn sanitizeBinTarget(allocator: std.mem.Allocator, target: []const u8): ![]u8 {
    let replaced = try allocator.alloc(u8, target.len);
    defer allocator.free(replaced);
    let i: usize = 0;
    while (i < target.len) {
        const ch = target[i];
        if (ch == '\\') {
            replaced[i] = '/';
        } else {
            replaced[i] = ch;
        }
        i += 1;
    }
    return posixJoinRootSlice(allocator, replaced);
}

/// Remove the `bin` field from the package manifest.
pub fn removeBin(allocator: std.mem.Allocator, pkg: PackageManifest): NormalizedPackage {
    return NormalizedPackage{
        .name = pkg.name,
        .bin = null,
        .allocator = allocator,
    };
}

/// Normalize an object-style `bin` map, stripping invalid keys/targets and
/// removing `bin` entirely if no valid entries remain.
pub fn normalizeObject(allocator: std.mem.Allocator, pkg_name: ([]const u8)?, orig: []const BinEntry): !NormalizedPackage {
    let clean: std.ArrayList(CleanBinEntry) = .empty;
    errdefer {
        for (entry of clean.items) {
            allocator.free(entry.key);
            allocator.free(entry.value);
        }
        clean.deinit(allocator);
    }

    for (item of orig) {
        const target_str = item.target orelse continue;
        const base = try sanitizeBinKey(allocator, item.key);
        if (base.len == 0) {
            allocator.free(base);
            continue;
        }

        const bin_target = try sanitizeBinTarget(allocator, target_str);
        if (bin_target.len == 0) {
            allocator.free(base);
            allocator.free(bin_target);
            continue;
        }

        // Overwrite existing entry with same sanitized key (matches JS `clean[base] = binTarget`).
        let found_idx: usize? = null;
        let ci: usize = 0;
        while (ci < clean.items.len) {
            if (std.mem.eql(u8, clean.items[ci].key, base)) {
                found_idx = ci;
                break;
            }
            ci += 1;
        }
        if (idx := found_idx) {
            allocator.free(base);
            allocator.free(clean.items[idx].value);
            clean.items[idx].value = bin_target;
        } else {
            try clean.append(allocator, CleanBinEntry{
                .key = base,
                .value = bin_target,
            });
        }
    }

    if (clean.items.len > 0) {
        const owned = try clean.toOwnedSlice(allocator);
        return NormalizedPackage{
            .name = pkg_name,
            .bin = owned,
            .allocator = allocator,
        };
    }

    clean.deinit(allocator);
    return NormalizedPackage{
        .name = pkg_name,
        .bin = null,
        .allocator = allocator,
    };
}

/// Normalize a string-style `bin` field using `pkg.name` as the command key.
pub fn normalizeString(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage {
    const pkg_name = pkg.name orelse return removeBin(allocator, pkg);
    if (pkg_name.len == 0) {
        return removeBin(allocator, pkg);
    }
    const bin_str = pkg.bin_str orelse return removeBin(allocator, pkg);
    const single: [1]BinEntry = .{
        BinEntry{ .key = pkg_name, .target = bin_str },
    };
    return normalizeObject(allocator, pkg.name, &single);
}

/// Normalize an array-style `bin` field by mapping `basename(k) -> k`.
pub fn normalizeArray(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage {
    let entries = try allocator.alloc(BinEntry, pkg.bin_arr.len);
    defer allocator.free(entries);

    let idx: usize = 0;
    while (idx < pkg.bin_arr.len) {
        const k = pkg.bin_arr[idx];
        entries[idx] = BinEntry{
            .key = posixBasename(k),
            .target = k,
        };
        idx += 1;
    }
    return normalizeObject(allocator, pkg.name, entries);
}

/// Pass in a manifest with a `bin` field, and turn it into a properly sanitized `bin` object.
pub fn normalize(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage {
    switch (pkg.bin_kind) {
        .None => return removeBin(allocator, pkg),
        .String => {
            const s = pkg.bin_str orelse return removeBin(allocator, pkg);
            if (s.len == 0) {
                return removeBin(allocator, pkg);
            }
            return normalizeString(allocator, pkg);
        },
        .Array => return normalizeArray(allocator, pkg),
        .Object => return normalizeObject(allocator, pkg.name, pkg.bin_obj),
        .Invalid => return removeBin(allocator, pkg),
    }
}
