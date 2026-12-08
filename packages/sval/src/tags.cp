// Tag type and built-in fundamental tags for sval.
// Ported 1:1 from crates.io/sval@2.22.0 src/data.rs (Tag) and src/data/tags.rs.

const std = @import("std");

/// A type for extending `sval`'s data-model with new kinds of values.
///
/// Tags are compared by their identity token / data name (with an optional numeric id).
/// Built-in tags represent Rust's `()`, `Option<T>`, arbitrary-precision `NUMBER`,
/// `CONSTANT_SIZE`, `VALUE_IDENT`, and `VALUE_OFFSET`.
pub struct Tag {
    pub id: u64,
    pub data: []const u8,

    /// Create a new tag with a unique static identifier string.
    /// Computes an FNV-1a 64-bit hash of `data` as its fast identity key.
    pub static fn init(data: []const u8): Tag {
        return Tag {
            id: hashTagData(data),
            data: data,
        };
    }

    /// Create a new tag with an explicit numeric id and data string.
    pub static fn withId(id: u64, data: []const u8): Tag {
        return Tag {
            id: id,
            data: data,
        };
    }

    /// Return the string data associated with this tag.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Return the 64-bit identity hash of this tag.
    pub fn tagId(): u64 {
        return _.id;
    }

    /// Test exact tag equality.
    pub fn eql(other: Tag): bool {
        if (_.id != other.id) {
            return false;
        }
        return std.mem.eql(u8, _.data, other.data);
    }

    /// Compare two tags lexicographically by data.
    pub fn cmp(other: Tag): i8 {
        const min_len = if (_.data.len < other.data.len) _.data.len else other.data.len;
        let i: usize = 0;
        while (i < min_len) {
            if (_.data[i] < other.data[i]) return -1;
            if (_.data[i] > other.data[i]) return 1;
            i += 1;
        }
        if (_.data.len < other.data.len) return -1;
        if (_.data.len > other.data.len) return 1;
        return 0;
    }
}

/// FNV-1a 64-bit hash used for Tag identity.
pub fn hashTagData(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h = h *% 1099511628211;
        i += 1;
    }
    return h;
}

/// Compare two optional tags for equality.
pub fn optTagEql(a: Tag?, b: Tag?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return a.?.eql(b.?);
}

/// Check if an optional tag matches a specific tag.
pub fn isTag(opt: Tag?, expected: Tag): bool {
    if (opt == null) return false;
    return opt.?.eql(expected);
}

// ============================================================================
// Built-in Tags (src/data/tags.rs)
// ============================================================================

/// A tag for a value that represents the `Some` variant of an `Option`.
/// Valid datatypes: `tagged`.
pub const RUST_OPTION_SOME: Tag = Tag {
    id: 0x5255_5354_4F50_5401,
    data: "RUST_OPTION_SOME",
};

/// A tag for a value that represents the `None` variant of an `Option`.
/// Valid datatypes: `tag`.
pub const RUST_OPTION_NONE: Tag = Tag {
    id: 0x5255_5354_4F50_5402,
    data: "RUST_OPTION_NONE",
};

/// A tag for Rust's `()` unit type.
/// Valid datatypes: `tag`.
pub const RUST_UNIT: Tag = Tag {
    id: 0x5255_5354_554E_4954,
    data: "RUST_UNIT",
};

/// A tag for arbitrary-precision decimal numbers.
/// Valid datatypes: `text`.
/// Grammar: `^[+-]?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?$`
pub const NUMBER: Tag = Tag {
    id: 0x4E55_4D42_4552_0001,
    data: "NUMBER",
};

/// A tag for values that have a constant size (size hint is exact).
/// Valid datatypes: `text`, `binary`, `map`, `seq`, `record`, `tuple`.
pub const CONSTANT_SIZE: Tag = Tag {
    id: 0x434F_4E53_5453_5A01,
    data: "CONSTANT_SIZE",
};

/// A tag for labels that are valid identifiers.
/// `sval` uses this tag by default for labels on record values and enum variants.
pub const VALUE_IDENT: Tag = Tag {
    id: 0x5641_4C55_4549_4401,
    data: "VALUE_IDENT",
};

/// A tag for indexes that are zero-based non-negative offsets into a larger structure.
/// `sval` uses this tag by default for indexes on tuple values and enum variants.
pub const VALUE_OFFSET: Tag = Tag {
    id: 0x5641_4C55_454F_4601,
    data: "VALUE_OFFSET",
};
