// Capability-scoped extended attributes (xattr) namespace policy and in-memory store.
const std = @import("std");
import { CapIoError } from "./errors.cp";

pub fn xattrNamespaceFromName(name: []const u8): XattrNamespace {
    if (std.mem.startsWith(u8, name, "user.")) return .user;
    if (std.mem.startsWith(u8, name, "trusted.")) return .trusted;
    if (std.mem.startsWith(u8, name, "security.")) return .security;
    if (std.mem.startsWith(u8, name, "system.")) return .system;
    return .unknown;
}

/// POSIX extended attribute namespace prefix.
pub const XattrNamespace = enum(u8) {
    user,
    trusted,
    security,
    system,
    unknown,

    pub static fn fromName(name: []const u8): XattrNamespace {
        if (std.mem.startsWith(u8, name, "user.")) return .user;
        if (std.mem.startsWith(u8, name, "trusted.")) return .trusted;
        if (std.mem.startsWith(u8, name, "security.")) return .security;
        if (std.mem.startsWith(u8, name, "system.")) return .system;
        return .unknown;
    }

    pub fn prefix(): []const u8 {
        return switch (_) {
            .user => "user.",
            .trusted => "trusted.",
            .security => "security.",
            .system => "system.",
            .unknown => "",
        };
    }

    pub fn isUnprivilegedAllowed(): bool {
        return _ == .user;
    }
};

/// Flags controlling `setXattr` creation/replacement semantics (`XATTR_CREATE` / `XATTR_REPLACE`).
pub const XattrSetFlags = enum(u8) {
    create_or_replace,
    create_only,
    replace_only,
};

/// Policy governing which xattr namespaces and sizes a sandboxed capability may access.
pub struct XattrPolicy {
    allow_user: bool = true;
    allow_trusted: bool = false;
    allow_security: bool = false;
    allow_system: bool = false;
    max_name_len: usize = 255;
    max_value_len: usize = 65536;
    max_attrs_per_inode: usize = 64;

    pub static fn unprivilegedDefault(): XattrPolicy {
        return .{};
    }

    pub static fn privileged(): XattrPolicy {
        return .{
            .allow_user = true,
            .allow_trusted = true,
            .allow_security = true,
            .allow_system = true,
        };
    }

    pub fn allowsNamespace(ns: XattrNamespace): bool {
        return switch (ns) {
            .user => _.allow_user,
            .trusted => _.allow_trusted,
            .security => _.allow_security,
            .system => _.allow_system,
            .unknown => false,
        };
    }

    pub fn validateName(name: []const u8): void! {
        if (name.len == 0 || name.len > _.max_name_len) {
            return CapIoError.InvalidInput;
        }
        if (std.mem.indexOfScalar(u8, name, 0) != null) {
            return CapIoError.NullByteInPath;
        }
        const ns = xattrNamespaceFromName(name);
        if (!_.allowsNamespace(ns)) {
            return CapIoError.PermissionDenied;
        }
        if (name.len <= ns.prefix().len) {
            return CapIoError.InvalidInput;
        }
    }
}

/// Single key-value extended attribute record.
pub struct XattrEntry {
    inode: u64;
    name: []u8;
    value: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.value); }
    }
}

/// Capability-confined extended attribute store keyed by `(inode, name)`.
pub struct XattrStore {
    allocator: std.mem.Allocator;
    policy: XattrPolicy;
    entries: std.ArrayListUnmanaged(XattrEntry);

    pub static fn init(allocator: std.mem.Allocator, policy: XattrPolicy): XattrStore {
        return .{
            .allocator = allocator,
            .policy = policy,
            .entries = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    fn findIndex(inode: u64, name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].inode == inode && std.mem.eql(u8, _.entries.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn countForInode(inode: u64): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].inode == inode) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    pub fn set(*_, inode: u64, name: []const u8, value: []const u8, flags: XattrSetFlags): void! {
        try _.policy.validateName(name);
        if (value.len > _.policy.max_value_len) {
            return CapIoError.InvalidInput;
        }

        if (idx := _.findIndex(inode, name)) {
            if (flags == .create_only) {
                return CapIoError.AlreadyExists;
            }
            const new_val = try unsafe { _.allocator.dupe(u8, value) };
            unsafe { _.allocator.free(_.entries.items[idx].value); }
            _.entries.items[idx].value = new_val;
            return;
        }

        if (flags == .replace_only) {
            return CapIoError.NotFound;
        }
        if (_.countForInode(inode) >= _.policy.max_attrs_per_inode) {
            return CapIoError.PermissionDenied;
        }

        const n_dup = try unsafe { _.allocator.dupe(u8, name) };
        errdefer { unsafe { _.allocator.free(n_dup); } }
        const v_dup = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v_dup); } }

        try _.entries.append(_.allocator, .{
            .inode = inode,
            .name = n_dup,
            .value = v_dup,
        });
    }

    pub fn get(inode: u64, name: []const u8): ([]const u8)! {
        try _.policy.validateName(name);
        const idx = _.findIndex(inode, name) orelse return CapIoError.NotFound;
        return _.entries.items[idx].value;
    }

    pub fn remove(*_, inode: u64, name: []const u8): void! {
        try _.policy.validateName(name);
        const idx = _.findIndex(inode, name) orelse return CapIoError.NotFound;
        let ent = _.entries.swapRemove(idx);
        ent.deinit(_.allocator);
    }

    pub fn listNamesAlloc(allocator: std.mem.Allocator, inode: u64): std.ArrayListUnmanaged([]u8)! {
        let names: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < names.items.len) {
                unsafe { allocator.free(names.items[i]); }
                i += 1;
            }
            names.deinit(allocator);
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].inode == inode) {
                try names.append(allocator, try unsafe { allocator.dupe(u8, _.entries.items[i].name) });
            }
            i += 1;
        }
        return names;
    }

    pub fn purgeInode(*_, inode: u64): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].inode == inode) {
                let ent = _.entries.swapRemove(i);
                ent.deinit(_.allocator);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }
}
