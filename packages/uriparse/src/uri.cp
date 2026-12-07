// RFC 3986 Section 3 URI (scheme required) & URIBuilder.
// Mirrors uriparse/src/uri.rs.
const std = @import("std");
import { Scheme } from "./scheme.cp";
import { Authority } from "./authority.cp";
import { Path } from "./path.cp";
import { Query } from "./query.cp";
import { Fragment } from "./fragment.cp";
import { URIReference, URIReferenceBuilder, URIReferenceError } from "./uri_reference.cp";

pub error URIError {
    MissingScheme,
    InvalidScheme,
    InvalidAuthority,
    InvalidPath,
    InvalidQuery,
    InvalidFragment,
    OutOfMemory,
}

/// RFC 3986 Section 3 URI: a `URIReference` guaranteed to have a `Scheme`.
pub struct URI {
    pub inner: URIReference,

    /// Strictly parses an RFC 3986 URI (fails with `MissingScheme` if no scheme is present).
    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !URI {
        let target_ref = try URIReference.parse(alloc, input);
        errdefer target_ref.deinit();
        if (!target_ref.hasScheme()) {
            return URIError.MissingScheme;
        }
        return URI { inner: target_ref };
    }

    /// Converts a `URIReference` into a `URI` if it has a scheme (transfers ownership on success).
    pub static fn fromReference(target_ref: URIReference): URIError!URI {
        if (!target_ref.hasScheme()) return URIError.MissingScheme;
        return URI { inner: target_ref };
    }

    pub fn intoReference(): URIReference {
        return _.inner;
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !URI {
        return URI { inner: try _.inner.clone(alloc) };
    }

    pub fn scheme(): Scheme {
        return _.inner.scheme.?;
    }

    pub fn authority(): Authority? {
        return _.inner.authority;
    }

    pub fn path(): Path {
        return _.inner.path;
    }

    pub fn query(): Query? {
        return _.inner.query;
    }

    pub fn fragment(): Fragment? {
        return _.inner.fragment;
    }

    pub fn hasAuthority(): bool { return _.inner.hasAuthority(); }
    pub fn hasQuery(): bool { return _.inner.hasQuery(); }
    pub fn hasFragment(): bool { return _.inner.hasFragment(); }
    pub fn isNormalized(): bool { return _.inner.isNormalized(); }

    pub fn hasPort(): bool {
        if (a := _.inner.authority) return a.hasPort();
        return false;
    }

    pub fn hasUsername(): bool {
        if (a := _.inner.authority) return a.hasUsername();
        return false;
    }

    pub fn hasPassword(): bool {
        if (a := _.inner.authority) return a.hasPassword();
        return false;
    }

    pub fn schemeStr(): []const u8 {
        return _.scheme().asStr();
    }

    pub fn queryStr(): ([]const u8)? {
        if (q := _.inner.query) return q.asStr();
        return null;
    }

    pub fn fragmentStr(): ([]const u8)? {
        if (f := _.inner.fragment) return f.asStr();
        return null;
    }

    pub fn normalize(*_): !void {
        try _.inner.normalize();
    }

    pub fn removeDefaultPort(*_) {
        _.inner.removeDefaultPort();
    }

    /// Resolves a `URIReference` (absolute or relative) against this base `URI` per RFC 3986 Section 5.2.
    pub fn resolve(alloc: std.mem.Allocator, target_ref: *const URIReference): !URI {
        const resolved = try _.inner.resolve(alloc, target_ref);
        return URI { inner: resolved };
    }

    /// Parses `ref_str` and resolves it against this base `URI`.
    pub fn resolveStr(alloc: std.mem.Allocator, ref_str: []const u8): !URI {
        let target_ref = try URIReference.parse(alloc, ref_str);
        defer target_ref.deinit();
        return _.resolve(alloc, &target_ref);
    }

    /// Returns a cloned copy of this URI with its fragment stripped (RFC 3986 Section 4.3 absolute-URI).
    pub fn withoutFragment(alloc: std.mem.Allocator): !URI {
        let copy = try _.clone(alloc);
        if (copy.inner.fragment != null) {
            copy.inner.fragment.?.deinit();
            copy.inner.fragment = null;
        }
        return copy;
    }

    /// Computes the Web Origin string `<scheme>://<host>[:<port>]` (RFC 6454), or `null` if no authority.
    pub fn originString(alloc: std.mem.Allocator): !([]u8)? {
        const auth = _.inner.authority orelse return null;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.scheme().canonicalStr());
        try out.appendSlice(alloc, "://");
        try auth.host.writeTo(&out, alloc);
        if (p := auth.port) {
            const def_p = _.scheme().defaultPort();
            if (def_p == null || def_p.? != p) {
                let pbuf: [8]u8 = undefined;
                const ps = std.fmt.bufPrint(&pbuf, ":{d}", .{p}) catch unreachable;
                try out.appendSlice(alloc, ps);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Returns true if `this` and `other` share the same scheme, host, and effective port (RFC 6454).
    pub fn sameOrigin(other: *const URI): bool {
        if (!_.scheme().eql(other.scheme())) return false;
        const a1 = _.inner.authority orelse return false;
        const a2 = other.inner.authority orelse return false;
        if (!a1.host.eql(a2.host)) return false;
        const p1 = a1.port orelse _.scheme().defaultPort();
        const p2 = a2.port orelse other.scheme().defaultPort();
        if (p1 == null && p2 == null) return true;
        if (p1 == null || p2 == null) return false;
        return p1.? == p2.?;
    }

    /// Returns true if the scheme is `http`.
    pub fn isHttp(): bool {
        return _.scheme().eqlStr("http");
    }

    /// Returns true if the scheme is `https`.
    pub fn isHttps(): bool {
        return _.scheme().eqlStr("https");
    }

    /// Returns true if the scheme is `ws` or `wss`.
    pub fn isWebSocket(): bool {
        return _.scheme().eqlStr("ws") || _.scheme().eqlStr("wss");
    }

    /// Returns the explicit port in authority, or falls back to the scheme's default port.
    pub fn effectivePort(): u16? {
        if (a := _.inner.authority) {
            if (p := a.port) return p;
        }
        return _.scheme().defaultPort();
    }

    /// Returns an owned string of the host component, or `null` if no authority is present.
    pub fn hostString(alloc: std.mem.Allocator): !([]u8)? {
        const a = _.inner.authority orelse return null;
        return try a.host.toString(alloc);
    }

    /// Returns a cloned copy of this URI with its query stripped.
    pub fn withoutQuery(alloc: std.mem.Allocator): !URI {
        let copy = try _.clone(alloc);
        if (copy.inner.query != null) {
            copy.inner.query.?.deinit();
            copy.inner.query = null;
        }
        return copy;
    }

    /// Returns a cloned copy of this URI with its scheme replaced by `new_scheme`.
    pub fn withScheme(alloc: std.mem.Allocator, new_scheme: []const u8): !URI {
        const parsed = Scheme.parse(new_scheme) catch return URIError.InvalidScheme;
        const cloned_s = try parsed.clone(alloc);
        errdefer {
            let tmp = cloned_s;
            tmp.deinit();
        }
        let copy = try _.clone(alloc);
        if (copy.inner.scheme != null) copy.inner.scheme.?.deinit();
        copy.inner.scheme = cloned_s;
        return copy;
    }

    /// Returns a cloned copy of this URI with its path replaced by `new_path`.
    pub fn withPath(alloc: std.mem.Allocator, new_path: []const u8): !URI {
        let parsed = Path.parse(alloc, new_path) catch return URIError.InvalidPath;
        errdefer parsed.deinit();
        let copy = try _.clone(alloc);
        copy.inner.path.deinit();
        copy.inner.path = parsed;
        return copy;
    }

    /// Returns a cloned copy of this URI with its fragment replaced by `new_frag`.
    pub fn withFragment(alloc: std.mem.Allocator, new_frag: []const u8): !URI {
        const parsed = Fragment.parse(new_frag) catch return URIError.InvalidFragment;
        const cloned_f = try parsed.clone(alloc);
        let copy = try _.clone(alloc);
        if (copy.inner.fragment != null) copy.inner.fragment.?.deinit();
        copy.inner.fragment = cloned_f;
        return copy;
    }

    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        try _.inner.writeTo(out, alloc);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return _.inner.toString(alloc);
    }

    pub fn eql(other: *const URI): bool {
        return _.inner.eql(&other.inner);
    }
}

/// Fluent builder for constructing a validated `URI` (scheme required).
pub struct URIBuilder {
    pub inner: URIReferenceBuilder,

    pub static fn init(alloc: std.mem.Allocator): URIBuilder {
        return URIBuilder { inner: URIReferenceBuilder.init(alloc) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn setScheme(*_, s: []const u8): !void { try _.inner.setScheme(s); }
    pub fn setAuthority(*_, a: []const u8): !void { try _.inner.setAuthority(a); }
    pub fn setPath(*_, p: []const u8): !void { try _.inner.setPath(p); }
    pub fn setQuery(*_, q: []const u8): !void { try _.inner.setQuery(q); }
    pub fn setFragment(*_, f: []const u8): !void { try _.inner.setFragment(f); }

    pub fn build(*_): !URI {
        if (_.inner.scheme == null) return URIError.MissingScheme;
        const target_ref = try _.inner.build();
        return URI { inner: target_ref };
    }
}
