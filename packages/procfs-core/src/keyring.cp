// /proc/keys and /proc/key-users parsers.
// Mirrors crates.io/procfs-core/src/keyring.rs.

const std = @import("std");
import {
    LineIter,
    SplitWhitespace,
    trimAscii,
    splitOnce,
    parseU64,
    parseI64,
    parseU32,
    parseI32,
    parseHexU32,
} from "./error.cp";

/// Bitflags for a single principal's permissions on a kernel key.
pub struct Permission {
    bits: u8,

    pub const VIEW: u8 = 0x01;
    pub const READ: u8 = 0x02;
    pub const WRITE: u8 = 0x04;
    pub const SEARCH: u8 = 0x08;
    pub const LINK: u8 = 0x10;
    pub const SETATTR: u8 = 0x20;
    pub const ALL: u8 = 0x3f;

    pub static fn fromBits(b: u8): Permission {
        return Permission { bits: b & 0x3f };
    }

    pub fn contains(flag: u8): bool {
        return (_.bits & flag) == flag;
    }
}

/// 32-bit key permissions split into possessor, user, group, and other octets.
pub struct KeyPermissions {
    possessor: Permission,
    user: Permission,
    group: Permission,
    other: Permission,

    pub static fn fromU32(raw: u32): KeyPermissions {
        return KeyPermissions {
            possessor: Permission.fromBits(@intCast((raw >> 24) & 0xff)),
            user: Permission.fromBits(@intCast((raw >> 16) & 0xff)),
            group: Permission.fromBits(@intCast((raw >> 8) & 0xff)),
            other: Permission.fromBits(@intCast(raw & 0xff)),
        };
    }

    pub fn toU32(): u32 {
        return (@as(u32, _.possessor.bits) << 24) |
            (@as(u32, _.user.bits) << 16) |
            (@as(u32, _.group.bits) << 8) |
            @as(u32, _.other.bits);
    }
}

/// Expiration status of a kernel key.
pub enum KeyTimeoutKind: u8 {
    permanent,
    expired,
    seconds,
}

pub struct KeyTimeout {
    kind: KeyTimeoutKind,
    secs: u64,

    pub static fn parse(s: []const u8): !KeyTimeout {
        if (std.mem.eql(u8, s, "perm")) {
            return KeyTimeout { kind: KeyTimeoutKind.permanent, secs: 0 };
        }
        if (std.mem.eql(u8, s, "expd")) {
            return KeyTimeout { kind: KeyTimeoutKind.expired, secs: 0 };
        }
        if (s.len < 2) {
            return error.InvalidTimeout;
        }
        const unit = s[s.len - 1];
        const num = try parseU64(s[0..s.len - 1]);
        const mult: u64 = switch (unit) {
            's' => 1,
            'm' => 60,
            'h' => 3600,
            'd' => 86400,
            'w' => 604800,
            else => return error.InvalidTimeout,
        };
        return KeyTimeout { kind: KeyTimeoutKind.seconds, secs: num * mult };
    }
}

/// Key type classification from `/proc/keys`.
pub enum KeyType: u8 {
    keyring,
    user,
    logon,
    big_key,
    asymmetric,
    encrypted,
    trusted,
    dns_resolver,
    other,

    pub static fn parse(s: []const u8): KeyType {
        if (std.mem.eql(u8, s, "keyring")) { return KeyType.keyring; }
        if (std.mem.eql(u8, s, "user")) { return KeyType.user; }
        if (std.mem.eql(u8, s, "logon")) { return KeyType.logon; }
        if (std.mem.eql(u8, s, "big_key")) { return KeyType.big_key; }
        if (std.mem.eql(u8, s, "asymmetric")) { return KeyType.asymmetric; }
        if (std.mem.eql(u8, s, "encrypted")) { return KeyType.encrypted; }
        if (std.mem.eql(u8, s, "trusted")) { return KeyType.trusted; }
        if (std.mem.eql(u8, s, "dns_resolver")) { return KeyType.dns_resolver; }
        return KeyType.other;
    }
}

/// Key flags decoded from the 9-char flags column of `/proc/keys`.
pub struct KeyFlags {
    instantiated: bool,
    revoked: bool,
    dead: bool,
    quota: bool,
    under_construction: bool,
    negative: bool,
    invalidated: bool,

    pub static fn parse(s: []const u8): KeyFlags {
        let kf = KeyFlags {
            instantiated: false,
            revoked: false,
            dead: false,
            quota: false,
            under_construction: false,
            negative: false,
            invalidated: false,
        };
        for (c of s) {
            switch (c) {
                'I' => kf.instantiated = true,
                'R' => kf.revoked = true,
                'D' => kf.dead = true,
                'Q' => kf.quota = true,
                'U' => kf.under_construction = true,
                'N' => kf.negative = true,
                'i' => kf.invalidated = true,
                else => {},
            }
        }
        return kf;
    }
}

/// A single key entry from `/proc/keys`.
pub struct Key {
    serial: u32,
    flags: KeyFlags,
    usage: u32,
    timeout: KeyTimeout,
    permissions: KeyPermissions,
    uid: i32,
    gid: i32,
    key_type: KeyType,
    description: []u8,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !Key {
        let sp = SplitWhitespace.init(line);
        const serial_s = sp.next() orelse return error.Incomplete;
        const flags_s = sp.next() orelse return error.Incomplete;
        const usage_s = sp.next() orelse return error.Incomplete;
        const timeout_s = sp.next() orelse return error.Incomplete;
        const perms_s = sp.next() orelse return error.Incomplete;
        const uid_s = sp.next() orelse return error.Incomplete;
        const gid_s = sp.next() orelse return error.Incomplete;
        const type_s = sp.next() orelse return error.Incomplete;
        const desc = sp.restTrimmed();

        return Key {
            serial: try parseHexU32(serial_s),
            flags: KeyFlags.parse(flags_s),
            usage: try parseU32(usage_s),
            timeout: try KeyTimeout.parse(timeout_s),
            permissions: KeyPermissions.fromU32(try parseHexU32(perms_s)),
            uid: try parseI32(uid_s),
            gid: try parseI32(gid_s),
            key_type: KeyType.parse(type_s),
            description: try unsafe { alloc.dupe(u8, desc) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.description.len > 0) {
            unsafe { alloc.free(_.description); }
            _.description = &.{};
        }
    }
}

/// Collection of kernel keys from `/proc/keys`.
pub struct Keys {
    entries: std.ArrayListUnmanaged(Key),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Keys {
        let out = Keys { entries: std.ArrayListUnmanaged(Key).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try Key.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*k of _.entries.items) { k.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

/// Keyring quota statistics for a UID from `/proc/key-users`.
pub struct KeyUser {
    uid: u32,
    usage: u32,
    nkeys: u32,
    nikeys: u32,
    qnkeys: u32,
    maxkeys: u32,
    qnbytes: u64,
    maxbytes: u64,

    pub static fn parseLine(line: []const u8): !KeyUser {
        let sp = SplitWhitespace.init(line);
        let uid_tok = sp.next() orelse return error.Incomplete;
        if (uid_tok.len > 0 and uid_tok[uid_tok.len - 1] == ':') {
            uid_tok = uid_tok[0..uid_tok.len - 1];
        }
        const usage_s = sp.next() orelse return error.Incomplete;
        const keys_pair = splitOnce(sp.next() orelse return error.Incomplete, '/') orelse return error.Incomplete;
        const qkeys_pair = splitOnce(sp.next() orelse return error.Incomplete, '/') orelse return error.Incomplete;
        const qbytes_pair = splitOnce(sp.next() orelse return error.Incomplete, '/') orelse return error.Incomplete;

        return KeyUser {
            uid: try parseU32(uid_tok),
            usage: try parseU32(usage_s),
            nkeys: try parseU32(keys_pair.left),
            nikeys: try parseU32(keys_pair.right),
            qnkeys: try parseU32(qkeys_pair.left),
            maxkeys: try parseU32(qkeys_pair.right),
            qnbytes: try parseU64(qbytes_pair.left),
            maxbytes: try parseU64(qbytes_pair.right),
        };
    }
}

/// Collection of `/proc/key-users` records.
pub struct KeyUsers {
    entries: std.ArrayListUnmanaged(KeyUser),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !KeyUsers {
        let out = KeyUsers { entries: std.ArrayListUnmanaged(KeyUser).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try KeyUser.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn len(): usize { return _.entries.items.len; }

    pub fn findByUid(uid: u32): KeyUser? {
        for (u of _.entries.items) {
            if (u.uid == uid) { return u; }
        }
        return null;
    }
}
