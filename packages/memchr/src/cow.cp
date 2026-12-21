// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Specialized copy-on-write byte string (`CowBytes`), mirrored from `src/cow.rs`.

const FEATURE_ALLOC: bool = true;

/// Internal representation of `CowBytes` when the `alloc` feature is enabled.
///
/// Stores either a borrowed byte slice or a heap-owned byte buffer allocated
/// via a `std.mem.Allocator`.
@cfg(FEATURE_ALLOC)
@[Clone, Debug]
pub struct CowBytesImp {
    /// Borrowed byte slice (valid when `owned` is `null`).
    borrowed: []const u8,
    /// Optional heap-owned mutable byte buffer.
    owned: ([]u8)?,
}

/// Internal representation of `CowBytes` when the `alloc` feature is disabled.
///
/// Devolves into a zero-overhead borrowed byte slice.
@cfg(not(FEATURE_ALLOC))
@[Copy, Clone, Debug]
pub struct CowBytesImp {
    /// Borrowed byte slice.
    borrowed: []const u8,
}

/// A specialized copy-on-write byte string.
///
/// The purpose of this type is to permit usage of a "borrowed or owned byte
/// string" in a way that keeps `std`/`no_std` and `alloc`/`no_alloc`
/// compatibility. When `FEATURE_ALLOC` is disabled, this type devolves into
/// a simple `[]const u8` with no owned variant available.
///
/// Mirrors Rust `memchr::cow::CowBytes`.
@[Clone, Debug]
pub struct CowBytes {
    /// Internal storage representation.
    imp: CowBytesImp,

    /// Creates a new borrowed `CowBytes` referencing `bytes` with zero allocation.
    @cfg(FEATURE_ALLOC)
    pub static fn new(bytes: []const u8): CowBytes {
        return CowBytes {
            imp: CowBytesImp {
                borrowed: bytes,
                owned: null,
            },
        };
    }

    /// Creates a new borrowed `CowBytes` referencing `bytes` (no-alloc mode).
    @cfg(not(FEATURE_ALLOC))
    pub static fn new(bytes: []const u8): CowBytes {
        return CowBytes {
            imp: CowBytesImp {
                borrowed: bytes,
            },
        };
    }

    /// Creates a new owned `CowBytes` taking ownership of an already-allocated byte slice.
    @cfg(FEATURE_ALLOC)
    pub static fn new_owned(bytes: []u8): CowBytes {
        return CowBytes {
            imp: CowBytesImp {
                borrowed: bytes,
                owned: bytes,
            },
        };
    }

    /// Creates a new owned `CowBytes` by cloning `bytes` into `alloc`.
    @cfg(FEATURE_ALLOC)
    pub static fn from_slice_owned(alloc: std.mem.Allocator, bytes: []const u8): CowBytes! {
        const dup = unsafe { alloc.dupe(u8, bytes) }?;
        return CowBytes.new_owned(dup);
    }

    /// Returns a borrowed byte slice, regardless of whether this `CowBytes` is
    /// internally borrowed or owned.
    @cfg(FEATURE_ALLOC)
    pub fn as_slice(): []const u8 {
        if (buf := _.imp.owned) {
            return buf;
        }
        return _.imp.borrowed;
    }

    /// Returns the borrowed byte slice (no-alloc mode).
    @cfg(not(FEATURE_ALLOC))
    pub fn as_slice(): []const u8 {
        return _.imp.borrowed;
    }

    /// Dereferences this `CowBytes` to its underlying byte slice (mirrors `ops::Deref`).
    pub fn deref(): []const u8 {
        return _.as_slice();
    }

    /// Returns the length in bytes of the underlying byte string.
    pub fn len(): usize {
        return _.as_slice().len;
    }

    /// Returns `true` if the underlying byte string is empty.
    pub fn is_empty(): bool {
        return _.as_slice().len == 0;
    }

    /// Returns `true` if this `CowBytes` currently owns a heap allocation.
    @cfg(FEATURE_ALLOC)
    pub fn is_owned(): bool {
        if (_ := _.imp.owned) {
            return true;
        }
        return false;
    }

    /// Always returns `false` when `FEATURE_ALLOC` is disabled.
    @cfg(not(FEATURE_ALLOC))
    pub fn is_owned(): bool {
        return false;
    }

    /// Returns `true` if this `CowBytes` currently borrows an external slice.
    pub fn is_borrowed(): bool {
        return !_.is_owned();
    }

    /// Returns an owned version of this copy-on-write byte string using `alloc`.
    ///
    /// If this is already an owned byte string internally, this returns it
    /// without re-allocating. Otherwise, the internal byte slice is copied into
    /// a newly allocated buffer.
    @cfg(FEATURE_ALLOC)
    pub fn into_owned(alloc: std.mem.Allocator): CowBytes! {
        if (buf := _.imp.owned) {
            return CowBytes.new_owned(buf);
        }
        const src = _.imp.borrowed;
        const dup = unsafe { alloc.dupe(u8, src) }?;
        return CowBytes.new_owned(dup);
    }

    /// Releases any heap-owned buffer using the same `alloc` that allocated it.
    ///
    /// Safe no-op if this `CowBytes` is borrowed.
    @cfg(FEATURE_ALLOC)
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.imp.owned) {
            if (buf.len > 0) {
                unsafe { alloc.free(buf); }
            }
            _.imp.owned = null;
            _.imp.borrowed = "";
        }
    }

    /// Returns a borrowed view of this `CowBytes` without allocating.
    pub fn as_borrowed(): CowBytes {
        return CowBytes.new(_.as_slice());
    }

    /// Returns the byte at `index`, or `null` if out of bounds.
    pub fn get(index: usize): u8? {
        const s = _.as_slice();
        if (index >= s.len) {
            return null;
        }
        return s[index];
    }

    /// Returns the first byte, or `null` if empty.
    pub fn first(): u8? {
        const s = _.as_slice();
        if (s.len == 0) {
            return null;
        }
        return s[0];
    }

    /// Returns the last byte, or `null` if empty.
    pub fn last(): u8? {
        const s = _.as_slice();
        if (s.len == 0) {
            return null;
        }
        return s[s.len - 1];
    }

    /// Compares the contents of this `CowBytes` against `other` byte-for-byte.
    pub fn eq_bytes(other: []const u8): bool {
        const s = _.as_slice();
        if (s.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] != other[i]) {
                return false;
            }
        }
        return true;
    }

    /// Compares two `CowBytes` instances for byte-for-byte equality.
    pub fn eq(other: CowBytes): bool {
        return _.eq_bytes(other.as_slice());
    }
}
