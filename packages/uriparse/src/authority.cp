// RFC 3986 Section 3.2 Authority component: Username, Password, RegisteredName, Host, Port, Authority.
// Mirrors uriparse/src/authority.rs.
const std = @import("std");
import {
    isUnreserved,
    isSubDelim,
    getPercentEncodedValue,
    percentEncodedEquality,
    percentEncodedHash,
    normalizePercentEncoded,
    validatePercentEncodedSlice,
} from "./utility.cp";
import { Ipv4Addr, Ipv6Addr, IpAddrError, validateIpFuture } from "./ip_addr.cp";

pub error AuthorityError {
    Empty,
    InvalidUsername,
    InvalidPassword,
    InvalidHost,
    InvalidIpv6,
    InvalidPort,
    MissingHost,
    UnclosedBracket,
    OutOfMemory,
}

/// RFC 3986 Username component (case-sensitive percent-encoded userinfo before `:`).
pub struct Username {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub normalized: bool,

    pub static fn parse(value: []const u8): AuthorityError!Username {
        let norm = true;
        if (!validatePercentEncodedSlice(value, true, false, false, false, false, &norm)) {
            return AuthorityError.InvalidUsername;
        }
        return Username {
            raw: value,
            owned: null,
            alloc: null,
            normalized: norm,
        };
    }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Username {
        const dup = try unsafe { alloc.dupe(u8, _.raw) };
        return Username { raw: dup, owned: dup, alloc: alloc, normalized: _.normalized };
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn isNormalized(): bool { return _.normalized; }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.normalized) return;
        const norm_s = try normalizePercentEncoded(alloc, _.raw, true);
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
        }
        _.raw = norm_s;
        _.owned = norm_s;
        _.alloc = alloc;
        _.normalized = true;
    }

    pub fn eql(other: Username): bool {
        return percentEncodedEquality(_.raw, other.raw, true);
    }

    pub fn hashVal(): u64 {
        return percentEncodedHash(_.raw, true);
    }
}

/// RFC 3986 Password component (case-sensitive percent-encoded userinfo after `:`).
pub struct Password {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub normalized: bool,

    pub static fn parse(value: []const u8): AuthorityError!Password {
        let norm = true;
        if (!validatePercentEncodedSlice(value, true, true, false, false, false, &norm)) {
            return AuthorityError.InvalidPassword;
        }
        return Password {
            raw: value,
            owned: null,
            alloc: null,
            normalized: norm,
        };
    }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Password {
        const dup = try unsafe { alloc.dupe(u8, _.raw) };
        return Password { raw: dup, owned: dup, alloc: alloc, normalized: _.normalized };
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn isNormalized(): bool { return _.normalized; }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.normalized) return;
        const norm_s = try normalizePercentEncoded(alloc, _.raw, true);
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
        }
        _.raw = norm_s;
        _.owned = norm_s;
        _.alloc = alloc;
        _.normalized = true;
    }

    pub fn eql(other: Password): bool {
        return percentEncodedEquality(_.raw, other.raw, true);
    }

    pub fn hashVal(): u64 {
        return percentEncodedHash(_.raw, true);
    }
}

/// RFC 3986 RegisteredName (DNS hostname / reg-name; case-insensitive per Section 3.2.2).
pub struct RegisteredName {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub normalized: bool,

    pub static fn parse(value: []const u8): AuthorityError!RegisteredName {
        let norm = true;
        if (!validatePercentEncodedSlice(value, false, false, false, false, false, &norm)) {
            return AuthorityError.InvalidHost;
        }
        return RegisteredName {
            raw: value,
            owned: null,
            alloc: null,
            normalized: norm,
        };
    }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !RegisteredName {
        const dup = try unsafe { alloc.dupe(u8, _.raw) };
        return RegisteredName { raw: dup, owned: dup, alloc: alloc, normalized: _.normalized };
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn isEmpty(): bool { return _.raw.len == 0; }
    pub fn isNormalized(): bool { return _.normalized; }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.normalized) return;
        const norm_s = try normalizePercentEncoded(alloc, _.raw, false);
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
        }
        _.raw = norm_s;
        _.owned = norm_s;
        _.alloc = alloc;
        _.normalized = true;
    }

    pub fn eql(other: RegisteredName): bool {
        return percentEncodedEquality(_.raw, other.raw, false);
    }

    pub fn hashVal(): u64 {
        return percentEncodedHash(_.raw, false);
    }
}

/// Discriminator for RFC 3986 Host variants.
pub enum HostKind {
    IPv4,
    IPv6,
    RegisteredName,
}

/// RFC 3986 Section 3.2.2 Host (`IPv4Address`, `IPv6Address`, or `RegisteredName`).
pub struct Host {
    pub kind: HostKind,
    pub ipv4: Ipv4Addr,
    pub ipv6: Ipv6Addr,
    pub reg_name: RegisteredName,

    pub static fn fromIpv4(addr: Ipv4Addr): Host {
        return Host {
            kind: .IPv4,
            ipv4: addr,
            ipv6: Ipv6Addr.unspecified(),
            reg_name: RegisteredName { raw: "", owned: null, alloc: null, normalized: true },
        };
    }

    pub static fn fromIpv6(addr: Ipv6Addr): Host {
        return Host {
            kind: .IPv6,
            ipv4: Ipv4Addr.new(0, 0, 0, 0),
            ipv6: addr,
            reg_name: RegisteredName { raw: "", owned: null, alloc: null, normalized: true },
        };
    }

    pub static fn fromRegName(rn: RegisteredName): Host {
        return Host {
            kind: .RegisteredName,
            ipv4: Ipv4Addr.new(0, 0, 0, 0),
            ipv6: Ipv6Addr.unspecified(),
            reg_name: rn,
        };
    }

    /// Parses an RFC 3986 host (IPv6 bracketed `[...]`, strict IPv4, or reg-name).
    pub static fn parse(value: []const u8): AuthorityError!Host {
        if (value.len > 0 && value[0] == '[') {
            if (value.len < 3 || value[value.len - 1] != ']') {
                return AuthorityError.UnclosedBracket;
            }
            const inner = value[1 .. value.len - 1];
            const v6 = Ipv6Addr.parse(inner) catch return AuthorityError.InvalidIpv6;
            return Host.fromIpv6(v6);
        }
        // RFC 3986 first-match-wins: try strict IPv4 before falling back to reg-name
        const v4_opt: Ipv4Addr? = Ipv4Addr.parse(value) catch null;
        if (v4 := v4_opt) {
            return Host.fromIpv4(v4);
        }
        const rn = try RegisteredName.parse(value);
        return Host.fromRegName(rn);
    }

    pub fn deinit(*_) {
        if (_.kind == .RegisteredName) {
            _.reg_name.deinit();
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Host {
        return switch (_.kind) {
            .IPv4 => Host.fromIpv4(_.ipv4),
            .IPv6 => Host.fromIpv6(_.ipv6),
            .RegisteredName => Host.fromRegName(try _.reg_name.clone(alloc)),
        };
    }

    pub fn isIpv4(): bool { return _.kind == .IPv4; }
    pub fn isIpv6(): bool { return _.kind == .IPv6; }
    pub fn isRegisteredName(): bool { return _.kind == .RegisteredName; }

    pub fn isNormalized(): bool {
        return switch (_.kind) {
            .IPv4, .IPv6 => true,
            .RegisteredName => _.reg_name.isNormalized(),
        };
    }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.kind == .RegisteredName) {
            try _.reg_name.normalize(alloc);
        }
    }

    pub fn eql(other: Host): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .IPv4 => _.ipv4.eql(other.ipv4),
            .IPv6 => _.ipv6.eql(other.ipv6),
            .RegisteredName => _.reg_name.eql(other.reg_name),
        };
    }

    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        switch (_.kind) {
            .IPv4 => try _.ipv4.writeTo(out, alloc),
            .IPv6 => {
                try out.append(alloc, '[');
                try _.ipv6.writeTo(out, alloc);
                try out.append(alloc, ']');
            },
            .RegisteredName => try out.appendSlice(alloc, _.reg_name.asStr()),
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(&out, alloc);
        return try out.toOwnedSlice(alloc);
    }
}

/// Strictly parses an RFC 3986 port (`*DIGIT`). Empty slice returns `null`; overflow > 65535 fails.
pub fn parsePort(value: []const u8): AuthorityError!u16? {
    if (value.len == 0) return null;
    let port: u32 = 0;
    for (i of 0..value.len) {
        const b = value[i];
        if (b < '0' || b > '9') return AuthorityError.InvalidPort;
        port = port * 10 + @as(u32, b - '0');
        if (port > 65535) return AuthorityError.InvalidPort;
    }
    return @intCast(port);
}

/// RFC 3986 Section 3.2 Authority (`[ userinfo "@" ] host [ ":" port ]`).
pub struct Authority {
    pub username: Username?,
    pub password: Password?,
    pub host: Host,
    pub port: u16?,

    pub static fn fromParts(
        username: Username?,
        password: Password?,
        host: Host,
        port: u16?,
    ): Authority {
        return Authority {
            username: username,
            password: password,
            host: host,
            port: port,
        };
    }

    /// Parses an RFC 3986 authority string (without leading `//`).
    pub static fn parse(value: []const u8): AuthorityError!Authority {
        let rest = value;
        let user_opt: Username? = null;
        let pass_opt: Password? = null;

        // Split optional userinfo@
        if (at_idx := std.mem.indexOfScalar(u8, rest, '@')) {
            const userinfo = rest[0..at_idx];
            if (colon_idx := std.mem.indexOfScalar(u8, userinfo, ':')) {
                user_opt = try Username.parse(userinfo[0..colon_idx]);
                pass_opt = try Password.parse(userinfo[colon_idx + 1 ..]);
            } else {
                user_opt = try Username.parse(userinfo);
            }
            rest = rest[at_idx + 1 ..];
        }

        // Split host and optional :port (handling bracketed IPv6 literals)
        let host_slice = rest;
        let port_opt: u16? = null;
        if (rest.len > 0 && rest[0] == '[') {
            const close_idx = std.mem.indexOfScalar(u8, rest, ']') orelse return AuthorityError.UnclosedBracket;
            host_slice = rest[0 .. close_idx + 1];
            const after = rest[close_idx + 1 ..];
            if (after.len > 0) {
                if (after[0] != ':') return AuthorityError.InvalidHost;
                port_opt = try parsePort(after[1..]);
            }
        } else {
            if (colon_idx := std.mem.indexOfScalar(u8, rest, ':')) {
                host_slice = rest[0..colon_idx];
                port_opt = try parsePort(rest[colon_idx + 1 ..]);
            }
        }

        const h = try Host.parse(host_slice);
        return Authority {
            username: user_opt,
            password: pass_opt,
            host: h,
            port: port_opt,
        };
    }

    pub fn deinit(*_) {
        if (_.username != null) _.username.?.deinit();
        if (_.password != null) _.password.?.deinit();
        _.host.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !Authority {
        let u: Username? = null;
        if (un := _.username) u = try un.clone(alloc);
        errdefer if (u != null) u.?.deinit();

        let p: Password? = null;
        if (pw := _.password) p = try pw.clone(alloc);
        errdefer if (p != null) p.?.deinit();

        const h = try _.host.clone(alloc);
        return Authority {
            username: u,
            password: p,
            host: h,
            port: _.port,
        };
    }

    pub fn hasUsername(): bool { return _.username != null; }
    pub fn hasPassword(): bool { return _.password != null; }
    pub fn hasPort(): bool { return _.port != null; }

    pub fn isNormalized(): bool {
        if (u := _.username) {
            if (!u.isNormalized()) return false;
        }
        if (p := _.password) {
            if (!p.isNormalized()) return false;
        }
        return _.host.isNormalized();
    }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.username != null) try _.username.?.normalize(alloc);
        if (_.password != null) try _.password.?.normalize(alloc);
        try _.host.normalize(alloc);
    }

    pub fn eql(other: Authority): bool {
        if (_.username != null != (other.username != null)) return false;
        if (user1 := _.username) {
            if (!user1.eql(other.username.?)) return false;
        }
        if (_.password != null != (other.password != null)) return false;
        if (p1 := _.password) {
            if (!p1.eql(other.password.?)) return false;
        }
        if (!_.host.eql(other.host)) return false;
        if (_.port != null != (other.port != null)) return false;
        if (po1 := _.port) {
            if (po1 != other.port.?) return false;
        }
        return true;
    }

    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        if (_.username != null || _.password != null) {
            if (u := _.username) try out.appendSlice(alloc, u.asStr());
            if (p := _.password) {
                try out.append(alloc, ':');
                try out.appendSlice(alloc, p.asStr());
            }
            try out.append(alloc, '@');
        }
        try _.host.writeTo(out, alloc);
        if (port_val := _.port) {
            let pbuf: [8]u8 = undefined;
            const ps = std.fmt.bufPrint(&pbuf, ":{d}", .{port_val}) catch unreachable;
            try out.appendSlice(alloc, ps);
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(&out, alloc);
        return try out.toOwnedSlice(alloc);
    }
}
