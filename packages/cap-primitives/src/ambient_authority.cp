// Ambient authority tokens, capability scopes, and sandbox policy definitions.
const std = @import("std");

/// Zero-sized witness type representing ambient authority, matching `ambient_authority::AmbientAuthority`.
/// Functions that bypass capability confinement require an explicit `AmbientAuthority` value so
/// callers must audit every ambient-authority entry point.
pub struct AmbientAuthority {
    _private: u8 = 0;

    pub static fn acquire(): AmbientAuthority {
        return .{ ._private = 0 };
    }

    pub fn isKnownAtCompileTime(): bool {
        return true;
    }

    pub fn eql(other: AmbientAuthority): bool {
        return _._private == other._private;
    }
}

/// Acquire an `AmbientAuthority` token (mirrors `cap_primitives::ambient_authority()`).
pub fn ambientAuthority(): AmbientAuthority {
    return AmbientAuthority.acquire();
}

/// Compile-time helper indicating ambient authority is statically audited.
pub fn ambientAuthorityKnownAtCompileTime(): bool {
    return true;
}

/// Bitmask of capability rights granted to a directory or file handle.
pub struct CapabilityRights {
    bits: u32 = 0;

    pub const NONE: u32 = 0;
    pub const READ: u32 = 1 << 0;
    pub const WRITE: u32 = 1 << 1;
    pub const CREATE: u32 = 1 << 2;
    pub const REMOVE: u32 = 1 << 3;
    pub const RENAME: u32 = 1 << 4;
    pub const STAT: u32 = 1 << 5;
    pub const READ_DIR: u32 = 1 << 6;
    pub const SYMLINK: u32 = 1 << 7;
    pub const HARD_LINK: u32 = 1 << 8;
    pub const SET_PERMISSIONS: u32 = 1 << 9;
    pub const SET_TIMES: u32 = 1 << 10;
    pub const FOLLOW_SYMLINKS: u32 = 1 << 11;
    pub const ALL_READ_ONLY: u32 = READ | STAT | READ_DIR | FOLLOW_SYMLINKS;
    pub const ALL: u32 = 0x0FFF;

    pub static fn empty(): CapabilityRights {
        return .{ .bits = NONE };
    }

    pub static fn readOnly(): CapabilityRights {
        return .{ .bits = ALL_READ_ONLY };
    }

    pub static fn full(): CapabilityRights {
        return .{ .bits = ALL };
    }

    pub static fn fromBits(bits: u32): CapabilityRights {
        return .{ .bits = bits & ALL };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn hasRead(): bool {
        return _.contains(READ);
    }

    pub fn hasWrite(): bool {
        return _.contains(WRITE);
    }

    pub fn hasCreate(): bool {
        return _.contains(CREATE);
    }

    pub fn hasRemove(): bool {
        return _.contains(REMOVE);
    }

    pub fn hasRename(): bool {
        return _.contains(RENAME);
    }

    pub fn hasStat(): bool {
        return _.contains(STAT);
    }

    pub fn hasReadDir(): bool {
        return _.contains(READ_DIR);
    }

    pub fn hasSymlink(): bool {
        return _.contains(SYMLINK);
    }

    pub fn hasHardLink(): bool {
        return _.contains(HARD_LINK);
    }

    pub fn hasSetPermissions(): bool {
        return _.contains(SET_PERMISSIONS);
    }

    pub fn hasSetTimes(): bool {
        return _.contains(SET_TIMES);
    }

    pub fn with(mask: u32): CapabilityRights {
        return .{ .bits = (_.bits | mask) & ALL };
    }

    pub fn without(mask: u32): CapabilityRights {
        return .{ .bits = _.bits & (~mask) };
    }

    /// Attenuate rights by intersecting with `allowed`, guaranteeing rights never escalate.
    pub fn attenuate(allowed: CapabilityRights): CapabilityRights {
        return .{ .bits = _.bits & allowed.bits };
    }

    pub fn isSubsetOf(other: CapabilityRights): bool {
        return (_.bits & (~other.bits)) == 0;
    }

    pub fn eql(other: CapabilityRights): bool {
        return _.bits == other.bits;
    }
}

/// Policy governing how capability-based operations resolve paths and handle edge cases.
pub struct SandboxPolicy {
    max_symlink_depth: u32 = 40;
    allow_symlinks: bool = true;
    allow_absolute_paths: bool = false;
    allow_windows_reserved_names: bool = false;
    strict_beneath_enforcement: bool = true;
    audit_violations: bool = false;

    pub static fn defaultPolicy(): SandboxPolicy {
        return .{};
    }

    pub static fn strict(): SandboxPolicy {
        return .{
            .max_symlink_depth = 16,
            .allow_symlinks = false,
            .allow_absolute_paths = false,
            .allow_windows_reserved_names = false,
            .strict_beneath_enforcement = true,
            .audit_violations = true,
        };
    }

    pub static fn permissive(): SandboxPolicy {
        return .{
            .max_symlink_depth = 40,
            .allow_symlinks = true,
            .allow_absolute_paths = false,
            .allow_windows_reserved_names = true,
            .strict_beneath_enforcement = true,
            .audit_violations = false,
        };
    }

    pub fn withMaxSymlinkDepth(depth: u32): SandboxPolicy {
        let copy: SandboxPolicy = _.*;
        copy.max_symlink_depth = depth;
        return copy;
    }

    pub fn withAllowSymlinks(allow: bool): SandboxPolicy {
        let copy: SandboxPolicy = _.*;
        copy.allow_symlinks = allow;
        return copy;
    }

    pub fn withAuditViolations(audit: bool): SandboxPolicy {
        let copy: SandboxPolicy = _.*;
        copy.audit_violations = audit;
        return copy;
    }
}

/// Reason a sandbox policy check rejected an operation.
pub const ViolationKind = enum(u8) {
    path_escape,
    absolute_path_rejected,
    symlink_loop,
    symlink_disallowed,
    reserved_device_name,
    null_byte_in_path,
    insufficient_rights,
    network_addr_denied,
    port_denied,

    pub fn label(): []const u8 {
        return switch (_) {
            .path_escape => "path escape outside capability root",
            .absolute_path_rejected => "absolute path rejected in capability-relative context",
            .symlink_loop => "too many levels of symbolic links",
            .symlink_disallowed => "symbolic link traversal disallowed by policy",
            .reserved_device_name => "reserved Windows device name rejected",
            .null_byte_in_path => "embedded NUL byte in path",
            .insufficient_rights => "insufficient capability rights",
            .network_addr_denied => "network address not in capability pool",
            .port_denied => "network port not in capability pool",
        };
    }
};

/// Recorded security audit event for sandboxed capability checks.
pub struct AuditEvent {
    kind: ViolationKind;
    detail: []u8;
    timestamp_ns: i64;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.detail); }
    }
}

/// Optional in-memory audit log recording capability rejections.
pub struct SandboxAuditLog {
    allocator: std.mem.Allocator;
    events: std.ArrayListUnmanaged(AuditEvent);
    max_entries: usize;

    pub static fn init(allocator: std.mem.Allocator, max_entries: usize): SandboxAuditLog {
        return .{
            .allocator = allocator,
            .events = .empty,
            .max_entries = max_entries,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(_.allocator);
            i += 1;
        }
        _.events.deinit(_.allocator);
    }

    pub fn record(*_, kind: ViolationKind, detail: []const u8, timestamp_ns: i64): void! {
        if (_.max_entries > 0 && _.events.items.len >= _.max_entries) {
            return;
        }
        const copy = try unsafe { _.allocator.dupe(u8, detail) };
        try _.events.append(_.allocator, .{
            .kind = kind,
            .detail = copy,
            .timestamp_ns = timestamp_ns,
        });
    }

    pub fn len(): usize {
        return _.events.items.len;
    }

    pub fn isEmpty(): bool {
        return _.events.items.len == 0;
    }

    pub fn get(index: usize): AuditEvent? {
        if (index >= _.events.items.len) {
            return null;
        }
        return _.events.items[index];
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(_.allocator);
            i += 1;
        }
        _.events.clearRetainingCapacity();
    }
}
