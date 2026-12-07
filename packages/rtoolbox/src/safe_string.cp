// packages/rtoolbox/src/safe_string.cp — UTF-8 string zeroed on deinit
const std = @import("std");

/// String buffer whose backing memory is securely zeroed on `deinit`.
pub struct SafeString {
    allocator: std.mem.Allocator,
    inner: std.ArrayListUnmanaged(u8),

    /// Creates an empty `SafeString`.
    pub static fn init(allocator: std.mem.Allocator): SafeString {
        return SafeString {
            allocator: allocator,
            inner: .empty,
        };
    }

    /// Creates a `SafeString` by cloning the given UTF-8 byte slice.
    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): !SafeString {
        let out = SafeString.init(allocator);
        errdefer out.deinit();
        try out.inner.appendSlice(allocator, s);
        return out;
    }

    /// Creates a `SafeString` taking ownership of an `ArrayListUnmanaged(u8)`.
    pub static fn fromOwned(allocator: std.mem.Allocator, owned: std.ArrayListUnmanaged(u8)): SafeString {
        return SafeString {
            allocator: allocator,
            inner: owned,
        };
    }

    /// Moves the inner buffer out, leaving this `SafeString` empty.
    pub fn intoInner(*_): std.ArrayListUnmanaged(u8) {
        const taken = _.inner;
        _.inner = .empty;
        return taken;
    }

    /// Returns a read-only slice view of the string bytes.
    pub fn asSlice(): []const u8 {
        return _.inner.items;
    }

    /// Returns a mutable slice view of the string bytes.
    pub fn asMutSlice(*_): []u8 {
        return _.inner.items;
    }

    /// Returns the byte length of the string.
    pub fn len(): usize {
        return _.inner.items.len;
    }

    /// Returns true if the string is empty.
    pub fn isEmpty(): bool {
        return _.inner.items.len == 0;
    }

    /// Appends bytes to the string.
    pub fn pushSlice(*_, s: []const u8): !void {
        try _.inner.appendSlice(_.allocator, s);
    }

    /// Returns true if the contents equal `other`.
    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.inner.items, other);
    }

    /// Clones this `SafeString` using the same allocator.
    pub fn clone(): !SafeString {
        return SafeString.fromSlice(_.allocator, _.inner.items);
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
