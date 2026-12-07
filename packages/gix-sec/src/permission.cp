// gix-sec/src/permission.cp — Permission enum, PermissionError, ReadWrite flags, Access & ReadOnly helpers.

const std = @import("std");

/// Allow, deny or forbid using a resource or performing an action.
pub enum Permission: u8 {
    /// Fail outright when trying to load a resource or performing an action.
    Forbid = 0,
    /// Ignore resources or try to avoid performing an operation.
    Deny = 1,
    /// Allow loading a resource or performing an action.
    Allow = 2,

    /// Return `true` if this instance is `Permission.Allow`.
    pub fn isAllowed(): bool {
        return _ == Permission.Allow;
    }

    /// Return `true` if this instance is `Permission.Deny`.
    pub fn isDenied(): bool {
        return _ == Permission.Deny;
    }

    /// Return `true` if this instance is `Permission.Forbid`.
    pub fn isForbidden(): bool {
        return _ == Permission.Forbid;
    }

    /// Compare two permissions (`Forbid < Deny < Allow`).
    pub fn cmp(other: Permission): i8 {
        const a = @intFromEnum(_);
        const b = @intFromEnum(other);
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Return the more restrictive of two permissions.
    pub fn restrict(other: Permission): Permission {
        return if (@intFromEnum(_) <= @intFromEnum(other)) _ else other;
    }

    /// Check this permission against a string resource, distinguishing `Allow` / `Deny` / `Forbid`.
    pub fn checkStr(resource: []const u8): PermissionCheckStr {
        return switch (_) {
            .Allow => PermissionCheckStr { allowed: true, forbidden: false, resource: resource },
            .Deny => PermissionCheckStr { allowed: false, forbidden: false, resource: null },
            .Forbid => PermissionCheckStr { allowed: false, forbidden: true, resource: resource },
        };
    }

    /// Degenerate check returning `resource` only when `Allow`, otherwise `null`.
    pub fn checkOptStr(resource: []const u8): ([]const u8)? {
        return switch (_) {
            .Allow => resource,
            .Deny, .Forbid => null,
        };
    }

    /// Format this permission as a static string.
    pub fn toStr(): []const u8 {
        return switch (_) {
            .Forbid => "Forbid",
            .Deny => "Deny",
            .Allow => "Allow",
        };
    }
}

/// An error produced when an operation cannot proceed due to `Permission.Forbid`.
pub struct PermissionError<R> {
    /// The resource which cannot be used.
    resource: R,

    pub static fn init(resource: R): PermissionError<R> {
        return PermissionError<R> { resource: resource };
    }

    pub fn formatMessage(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "Not allowed to handle resource: permission denied", .{}) catch buf[0..0];
    }
}

/// Result of `Permission.checkStr`.
pub struct PermissionCheckStr {
    allowed: bool,
    forbidden: bool,
    resource: ([]const u8)?,

    pub fn isOk(): bool {
        return !_.forbidden;
    }

    pub fn value(): ([]const u8)? {
        return if (_.allowed) _.resource else null;
    }
}

/// Generic permission check helper mirroring Rust `Permission::check<R>`.
pub struct PermissionCheck<R> {
    allowed: bool,
    forbidden: bool,
    resource: R?,

    pub static fn evaluate(perm: Permission, res: R): PermissionCheck<R> {
        return switch (perm) {
            .Allow => PermissionCheck<R> { allowed: true, forbidden: false, resource: res },
            .Deny => PermissionCheck<R> { allowed: false, forbidden: false, resource: null },
            .Forbid => PermissionCheck<R> { allowed: false, forbidden: true, resource: res },
        };
    }

    pub fn isOk(): bool { return !_.forbidden; }
    pub fn isForbidden(): bool { return _.forbidden; }
    pub fn value(): R? { return if (_.allowed) _.resource else null; }
}

/// Bitflags indicating whether something can be read or written (`gix_sec::ReadWrite`).
pub struct ReadWrite {
    bits: u8 = 0,

    pub const NONE: ReadWrite = ReadWrite { bits: 0 };
    pub const READ: ReadWrite = ReadWrite { bits: 1 << 0 };
    pub const WRITE: ReadWrite = ReadWrite { bits: 1 << 1 };
    pub const ALL: ReadWrite = ReadWrite { bits: (1 << 0) | (1 << 1) };

    pub static fn fromBits(raw: u8): ReadWrite {
        return ReadWrite { bits: raw & 0b11 };
    }

    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn isAll(): bool { return _.bits == 0b11; }
    pub fn canRead(): bool { return (_.bits & 0b01) != 0; }
    pub fn canWrite(): bool { return (_.bits & 0b10) != 0; }
    pub fn contains(other: ReadWrite): bool { return (_.bits & other.bits) == other.bits; }
    pub fn intersects(other: ReadWrite): bool { return (_.bits & other.bits) != 0; }
    pub fn unionWith(other: ReadWrite): ReadWrite { return ReadWrite { bits: _.bits | other.bits }; }
    pub fn intersect(other: ReadWrite): ReadWrite { return ReadWrite { bits: _.bits & other.bits }; }
    pub fn insert(*_, other: ReadWrite) { _.bits |= other.bits; }
    pub fn remove(*_, other: ReadWrite) { _.bits &= ~other.bits; }
    pub fn eql(other: ReadWrite): bool { return _.bits == other.bits; }

    pub fn toStr(): []const u8 {
        return switch (_.bits) {
            0 => "ReadWrite(empty)",
            1 => "ReadWrite(READ)",
            2 => "ReadWrite(WRITE)",
            3 => "ReadWrite(READ | WRITE)",
            else => "ReadWrite(empty)",
        };
    }
}

/// Read-only access wrapper enforcing immutable visibility over a resource.
pub struct ReadOnly<T> {
    inner: T,

    pub static fn init(val: T): ReadOnly<T> {
        return ReadOnly<T> { inner: val };
    }

    pub fn get(): T {
        return _.inner;
    }
}

/// Access policy pairing a `Permission` with `ReadWrite` capabilities.
pub struct Access {
    permission: Permission = Permission.Deny,
    mode: ReadWrite = ReadWrite.NONE,

    pub static fn readOnly(): Access {
        return Access { permission: Permission.Allow, mode: ReadWrite.READ };
    }

    pub static fn readWrite(): Access {
        return Access { permission: Permission.Allow, mode: ReadWrite.ALL };
    }

    pub static fn denied(): Access {
        return Access { permission: Permission.Deny, mode: ReadWrite.NONE };
    }

    pub static fn forbidden(): Access {
        return Access { permission: Permission.Forbid, mode: ReadWrite.NONE };
    }

    pub fn allowsRead(): bool {
        return _.permission.isAllowed() && _.mode.canRead();
    }

    pub fn allowsWrite(): bool {
        return _.permission.isAllowed() && _.mode.canWrite();
    }
}
