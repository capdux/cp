// packages/rtoolbox/src/safe_vec.cp — Byte vector zeroed on deinit
const std = @import("std");

/// Byte vector whose backing memory is securely zeroed on `deinit`.
pub struct SafeVec {
    allocator: std.mem.Allocator,
    pub inner: std.ArrayListUnmanaged(u8),

    /// Creates an empty `SafeVec`.
    pub static fn init(allocator: std.mem.Allocator): SafeVec {
        return SafeVec {
            allocator: allocator,
            inner: .empty,
        };
    }

    /// Creates a `SafeVec` by cloning `bytes`.
    pub static fn fromSlice(allocator: std.mem.Allocator, bytes: []const u8): !SafeVec {
        let out = SafeVec.init(allocator);
        errdefer out.deinit();
        try out.inner.appendSlice(allocator, bytes);
        return out;
    }

    /// Creates a `SafeVec` taking ownership of an `ArrayListUnmanaged(u8)`.
    pub static fn fromOwned(allocator: std.mem.Allocator, owned: std.ArrayListUnmanaged(u8)): SafeVec {
        return SafeVec {
            allocator: allocator,
            inner: owned,
        };
    }

    /// Returns a mutable pointer to the inner byte list.
    pub fn innerMut(*_): *std.ArrayListUnmanaged(u8) {
        return &_.inner;
    }

    /// Returns a read-only slice view of the bytes.
    pub fn asSlice(): []const u8 {
        return _.inner.items;
    }

    /// Returns a mutable slice view of the bytes.
    pub fn asMutSlice(*_): []u8 {
        return _.inner.items;
    }

    /// Returns the number of bytes stored.
    pub fn len(): usize {
        return _.inner.items.len;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.inner.items.len == 0;
    }

    /// Appends a single byte.
    pub fn append(*_, b: u8): !void {
        try _.inner.append(_.allocator, b);
    }

    /// Appends a slice of bytes.
    pub fn appendSlice(*_, bytes: []const u8): !void {
        try _.inner.appendSlice(_.allocator, bytes);
    }

    /// Returns true if contents equal `other`.
    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.inner.items, other);
    }

    /// Clones this `SafeVec`.
    pub fn clone(): !SafeVec {
        return SafeVec.fromSlice(_.allocator, _.inner.items);
    }

    /// Securely overwrites all backing bytes with zeros using volatile writes.
    pub fn zeroize(*_) {
        if (_.inner.items.len > 0) {
            std.crypto.secureZero(u8, _.inner.items);
        }
    }

    /// Securely zeros all backing memory and frees the buffer.
    pub fn deinit(*_) {
        _.zeroize();
        _.inner.deinit(_.allocator);
    }
}
