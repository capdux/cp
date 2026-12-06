// packages/actix-router/src/pattern.cp — Single and multi-pattern collections & string helpers
// Ported 1:1 from actix-router 0.5.6 `src/pattern.rs`

/// Maximum number of patterns stored inline in a multi-pattern `Patterns` list.
pub const MAX_PATTERNS: usize = 32;

/// Compare two byte slices for exact equality.
pub fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Returns `true` if `s` begins with `prefix`.
pub fn startsWith(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) return false;
    let i: usize = 0;
    while (i < prefix.len) {
        if (s[i] != prefix[i]) return false;
        i += 1;
    }
    return true;
}

/// Returns `true` if `s` ends with `suffix`.
pub fn endsWith(s: []const u8, suffix: []const u8): bool {
    if (suffix.len > s.len) return false;
    const off = s.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (s[off + i] != suffix[i]) return false;
        i += 1;
    }
    return true;
}

/// Find the first index of byte `needle` in `haystack`, or `null` if absent.
pub fn findByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Compute a 64-bit FNV-1a hash of a byte slice.
pub fn fnv1aHash(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) {
        h = (h ^ u64(data[i])) *% 0x100000001b3;
        i += 1;
    }
    return h;
}

/// Ensure a non-empty path begins with `'/'`, writing into `dst` if modification is needed.
///
/// Returns the resulting slice (either `path` directly or `dst[0..path.len+1]`).
pub fn insertSlash(path: []const u8, dst: []u8): []const u8 {
    if (path.len > 0 && path[0] != '/') {
        if (path.len + 1 <= dst.len) {
            dst[0] = '/';
            let i: usize = 0;
            while (i < path.len) {
                dst[i + 1] = path[i];
                i += 1;
            }
            return dst[0..path.len + 1];
        }
    }
    return path;
}

/// Discriminant for `Patterns`.
pub enum PatternsKind {
    /// A single pattern string.
    Single,
    /// A list of zero or more pattern strings.
    List,
}

/// One or many route patterns (matches upstream `actix_router::Patterns`).
pub struct Patterns {
    /// Variant kind (`Single` or `List`).
    pub kind: PatternsKind,
    /// Inline storage of pattern slices.
    pub items: [32][]const u8,
    /// Active number of patterns (`1` for `Single`, `0..=32` for `List`).
    pub count: usize,

    /// Construct a `Patterns::Single(pat)`.
    pub static fn single(pat: []const u8): Patterns {
        let p = Patterns {
            kind: PatternsKind.Single,
            items: [""; 32],
            count: 1,
        };
        p.items[0] = pat;
        return p;
    }

    /// Construct an empty `Patterns::List([])`.
    pub static fn emptyList(): Patterns {
        return Patterns {
            kind: PatternsKind.List,
            items: [""; 32],
            count: 0,
        };
    }

    /// Construct a `Patterns::List` from a slice of pattern strings.
    ///
    /// Matches upstream `IntoPatterns for Vec<T>`: a 1-element slice collapses to `Single`.
    pub static fn fromSlice(pats: []const []const u8): Patterns {
        if (pats.len == 1) {
            return Patterns.single(pats[0]);
        }
        let p = Patterns.emptyList();
        let i: usize = 0;
        while (i < pats.len && i < MAX_PATTERNS) {
            p.items[i] = pats[i];
            i += 1;
        }
        p.count = i;
        return p;
    }

    /// Returns `true` if this pattern collection is empty (`List` with 0 elements).
    pub fn isEmpty(): bool {
        if (_.kind == PatternsKind.Single) return false;
        return _.count == 0;
    }

    /// Returns the number of patterns.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns the first pattern, or `null` if empty.
    pub fn first(): ([]const u8)? {
        if (_.count == 0) return null;
        return _.items[0];
    }

    /// Returns the pattern at `idx`, or `null` if out of bounds.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.count) return null;
        return _.items[idx];
    }

    /// Create an iterator over the patterns.
    pub fn iter(): PatternIter {
        return PatternIter {
            patterns: _.*,
            idx: 0,
        };
    }

    /// Structural equality check.
    pub fn eq(other: Patterns): bool {
        if (_.kind != other.kind) return false;
        if (_.count != other.count) return false;
        let i: usize = 0;
        while (i < _.count) {
            if (!sliceEq(_.items[i], other.items[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Compute a hash over all patterns.
    pub fn hash(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        let i: usize = 0;
        while (i < _.count) {
            h = (h ^ fnv1aHash(_.items[i])) *% 0x100000001b3;
            i += 1;
        }
        return h;
    }
}

/// Iterator over pattern strings inside a `Patterns` collection.
pub struct PatternIter {
    patterns: Patterns,
    idx: usize,

    /// Return the next pattern string, or `null` when exhausted.
    pub fn next(*_): ([]const u8)? {
        if (_.idx >= _.patterns.count) return null;
        const val = _.patterns.items[_.idx];
        _.idx += 1;
        return val;
    }

    /// Remaining number of patterns.
    pub fn remaining(): usize {
        if (_.idx >= _.patterns.count) return 0;
        return _.patterns.count - _.idx;
    }
}
