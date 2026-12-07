// RFC 3986 Section 4.1 URIReference, URIReferenceBuilder, and Section 5.2.2 Reference Resolution.
// Mirrors uriparse/src/uri_reference.rs.
const std = @import("std");
import { Scheme, SchemeError } from "./scheme.cp";
import { Authority, AuthorityError } from "./authority.cp";
import { Path, PathError, mergePaths } from "./path.cp";
import { Query, QueryError } from "./query.cp";
import { Fragment, FragmentError } from "./fragment.cp";

pub error URIReferenceError {
    InvalidScheme,
    InvalidAuthority,
    InvalidPath,
    InvalidQuery,
    InvalidFragment,
    MissingSchemeForAbsolute,
    PathStartsWithDoubleSlash,
    BaseMissingScheme,
    OutOfMemory,
}

/// Checks whether `input` starts with a valid RFC 3986 `<scheme>:` prefix before any `/`, `?`, or `#`.
fn findSchemeColon(input: []const u8): usize? {
    if (input.len == 0) return null;
    const first = input[0];
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'))) {
        return null;
    }
    let i: usize = 1;
    while (i < input.len) {
        const b = input[i];
        if (b == ':') return i;
        if (b == '/' || b == '?' || b == '#') return null;
        if (!((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '+' || b == '-' || b == '.')) {
            return null;
        }
        i += 1;
    }
    return null;
}

/// RFC 3986 Section 4.1 URI-reference (either a full `URI` with a scheme or a `RelativeReference` without one).
pub struct URIReference {
    pub alloc: std.mem.Allocator,
    pub scheme: Scheme?,
    pub authority: Authority?,
    pub path: Path,
    pub query: Query?,
    pub fragment: Fragment?,

    /// Strictly parses an RFC 3986 URI-reference string into owned components.
    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !URIReference {
        let rest = input;

        // 1. Optional scheme:
        let scheme_opt: Scheme? = null;
        errdefer if (scheme_opt != null) scheme_opt.?.deinit();
        if (colon := findSchemeColon(rest)) {
            const parsed_scheme = Scheme.parse(rest[0..colon]) catch return URIReferenceError.InvalidScheme;
            scheme_opt = try parsed_scheme.clone(alloc);
            rest = rest[colon + 1 ..];
        }

        // 2. Optional #fragment (strip from right first)
        let frag_opt: Fragment? = null;
        errdefer if (frag_opt != null) frag_opt.?.deinit();
        if (hash_idx := std.mem.indexOfScalar(u8, rest, '#')) {
            const parsed_frag = Fragment.parse(rest[hash_idx + 1 ..]) catch return URIReferenceError.InvalidFragment;
            frag_opt = try parsed_frag.clone(alloc);
            rest = rest[0..hash_idx];
        }

        // 3. Optional ?query
        let query_opt: Query? = null;
        errdefer if (query_opt != null) query_opt.?.deinit();
        if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
            const parsed_q = Query.parse(rest[q_idx + 1 ..]) catch return URIReferenceError.InvalidQuery;
            query_opt = try parsed_q.clone(alloc);
            rest = rest[0..q_idx];
        }

        // 4. Optional //authority
        let auth_opt: Authority? = null;
        errdefer if (auth_opt != null) auth_opt.?.deinit();
        if (rest.len >= 2 && rest[0] == '/' && rest[1] == '/') {
            const after_slashes = rest[2..];
            const slash_idx = std.mem.indexOfScalar(u8, after_slashes, '/') orelse after_slashes.len;
            const auth_slice = after_slashes[0..slash_idx];
            const parsed_auth = Authority.parse(auth_slice) catch return URIReferenceError.InvalidAuthority;
            auth_opt = try parsed_auth.clone(alloc);
            rest = after_slashes[slash_idx..];
        }

        // 5. Path
        let path = Path.parse(alloc, rest) catch return URIReferenceError.InvalidPath;
        errdefer path.deinit();

        // RFC 3986 Section 3.3: if authority is absent, path cannot begin with "//"
        if (auth_opt == null && path.isAbsolute() && path.segments().len >= 2 && path.segments()[0].isEmpty()) {
            return URIReferenceError.PathStartsWithDoubleSlash;
        }

        return URIReference {
            alloc: alloc,
            scheme: scheme_opt,
            authority: auth_opt,
            path: path,
            query: query_opt,
            fragment: frag_opt,
        };
    }

    pub fn deinit(*_) {
        if (_.scheme != null) _.scheme.?.deinit();
        if (_.authority != null) _.authority.?.deinit();
        _.path.deinit();
        if (_.query != null) _.query.?.deinit();
        if (_.fragment != null) _.fragment.?.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !URIReference {
        let s: Scheme? = null;
        if (sc := _.scheme) s = try sc.clone(alloc);
        errdefer if (s != null) s.?.deinit();

        let a: Authority? = null;
        if (au := _.authority) a = try au.clone(alloc);
        errdefer if (a != null) a.?.deinit();

        let p = try _.path.clone(alloc);
        errdefer p.deinit();

        let q: Query? = null;
        if (qu := _.query) q = try qu.clone(alloc);
        errdefer if (q != null) q.?.deinit();

        let f: Fragment? = null;
        if (fr := _.fragment) f = try fr.clone(alloc);
        errdefer if (f != null) f.?.deinit();

        return URIReference {
            alloc: alloc,
            scheme: s,
            authority: a,
            path: p,
            query: q,
            fragment: f,
        };
    }

    pub fn hasScheme(): bool { return _.scheme != null; }
    pub fn hasAuthority(): bool { return _.authority != null; }
    pub fn hasQuery(): bool { return _.query != null; }
    pub fn hasFragment(): bool { return _.fragment != null; }
    pub fn isUri(): bool { return _.scheme != null; }
    pub fn isRelativeReference(): bool { return _.scheme == null; }
    pub fn isAbsolute(): bool { return _.scheme != null && _.fragment == null; }

    pub fn isNormalized(): bool {
        if (s := _.scheme) {
            if (!s.isNormalized()) return false;
        }
        if (a := _.authority) {
            if (!a.isNormalized()) return false;
        }
        if (!_.path.isNormalized()) return false;
        if (q := _.query) {
            if (!q.isNormalized()) return false;
        }
        if (f := _.fragment) {
            if (!f.isNormalized()) return false;
        }
        return true;
    }

    /// Normalizes scheme, authority, path (including dot-segment removal), query, and fragment in place.
    pub fn normalize(*_): !void {
        if (_.scheme != null) try _.scheme.?.normalize(_.alloc);
        if (_.authority != null) try _.authority.?.normalize(_.alloc);
        try _.path.normalize();
        if (_.query != null) try _.query.?.normalize(_.alloc);
        if (_.fragment != null) try _.fragment.?.normalize(_.alloc);
    }

    /// Removes the port from authority if it equals the scheme's default port (RFC 3986 Section 6.2.3).
    pub fn removeDefaultPort(*_) {
        if (_.scheme != null && _.authority != null) {
            if (def_p := _.scheme.?.defaultPort()) {
                if (cur_p := _.authority.?.port) {
                    if (cur_p == def_p) {
                        _.authority.?.port = null;
                    }
                }
            }
        }
    }

    /// RFC 3986 Section 5.2.2 Transform References: resolves `target_ref` against this base `URIReference`.
    /// Requires `this` to have a `scheme`.
    pub fn resolve(alloc: std.mem.Allocator, target_ref: *const URIReference): !URIReference {
        if (_.scheme == null) return URIReferenceError.BaseMissingScheme;

        let t_scheme: Scheme? = null;
        errdefer if (t_scheme != null) t_scheme.?.deinit();
        let t_auth: Authority? = null;
        errdefer if (t_auth != null) t_auth.?.deinit();
        let t_path = Path.empty(alloc);
        errdefer t_path.deinit();
        let t_query: Query? = null;
        errdefer if (t_query != null) t_query.?.deinit();
        let t_frag: Fragment? = null;
        errdefer if (t_frag != null) t_frag.?.deinit();

        if (r_scheme := target_ref.scheme) {
            t_scheme = try r_scheme.clone(alloc);
            if (r_auth := target_ref.authority) t_auth = try r_auth.clone(alloc);
            t_path.deinit();
            t_path = try target_ref.path.clone(alloc);
            try t_path.removeDotSegments();
            if (r_q := target_ref.query) t_query = try r_q.clone(alloc);
        } else {
            if (r_auth := target_ref.authority) {
                t_auth = try r_auth.clone(alloc);
                t_path.deinit();
                t_path = try target_ref.path.clone(alloc);
                try t_path.removeDotSegments();
                if (r_q := target_ref.query) t_query = try r_q.clone(alloc);
            } else {
                if (target_ref.path.isEmpty()) {
                    t_path.deinit();
                    t_path = try _.path.clone(alloc);
                    if (r_q := target_ref.query) {
                        t_query = try r_q.clone(alloc);
                    } else if (b_q := _.query) {
                        t_query = try b_q.clone(alloc);
                    }
                } else {
                    if (target_ref.path.isAbsolute()) {
                        t_path.deinit();
                        t_path = try target_ref.path.clone(alloc);
                        try t_path.removeDotSegments();
                    } else {
                        t_path.deinit();
                        t_path = try mergePaths(alloc, _.authority != null, &_.path, &target_ref.path);
                        try t_path.removeDotSegments();
                    }
                    if (r_q := target_ref.query) t_query = try r_q.clone(alloc);
                }
                if (b_auth := _.authority) t_auth = try b_auth.clone(alloc);
            }
            t_scheme = try _.scheme.?.clone(alloc);
        }

        if (r_f := target_ref.fragment) t_frag = try r_f.clone(alloc);

        return URIReference {
            alloc: alloc,
            scheme: t_scheme,
            authority: t_auth,
            path: t_path,
            query: t_query,
            fragment: t_frag,
        };
    }

    /// Serializes this URI-reference according to RFC 3986 Section 5.3 Component Recomposition.
    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        if (s := _.scheme) {
            try out.appendSlice(alloc, s.asStr());
            try out.append(alloc, ':');
        }
        if (a := _.authority) {
            try out.appendSlice(alloc, "//");
            try a.writeTo(out, alloc);
        }
        try _.path.writeTo(out, alloc);
        if (q := _.query) {
            try out.append(alloc, '?');
            try out.appendSlice(alloc, q.asStr());
        }
        if (f := _.fragment) {
            try out.append(alloc, '#');
            try out.appendSlice(alloc, f.asStr());
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(&out, alloc);
        return try out.toOwnedSlice(alloc);
    }

    pub fn eql(other: *const URIReference): bool {
        if (_.scheme != null != (other.scheme != null)) return false;
        if (s1 := _.scheme) {
            if (!s1.eql(other.scheme.?)) return false;
        }
        if (_.authority != null != (other.authority != null)) return false;
        if (a1 := _.authority) {
            if (!a1.eql(other.authority.?)) return false;
        }
        if (!_.path.eql(other.path)) return false;
        if (_.query != null != (other.query != null)) return false;
        if (q1 := _.query) {
            if (!q1.eql(other.query.?)) return false;
        }
        if (_.fragment != null != (other.fragment != null)) return false;
        if (f1 := _.fragment) {
            if (!f1.eql(other.fragment.?)) return false;
        }
        return true;
    }
}

/// Fluent builder for constructing a validated `URIReference` from individual components.
pub struct URIReferenceBuilder {
    pub alloc: std.mem.Allocator,
    pub scheme: Scheme?,
    pub authority: Authority?,
    pub path: Path?,
    pub query: Query?,
    pub fragment: Fragment?,

    pub static fn init(alloc: std.mem.Allocator): URIReferenceBuilder {
        return URIReferenceBuilder {
            alloc: alloc,
            scheme: null,
            authority: null,
            path: null,
            query: null,
            fragment: null,
        };
    }

    pub fn deinit(*_) {
        if (_.scheme != null) _.scheme.?.deinit();
        if (_.authority != null) _.authority.?.deinit();
        if (_.path != null) _.path.?.deinit();
        if (_.query != null) _.query.?.deinit();
        if (_.fragment != null) _.fragment.?.deinit();
    }

    pub fn setScheme(*_, s: []const u8): !void {
        const parsed = Scheme.parse(s) catch return URIReferenceError.InvalidScheme;
        const cloned = try parsed.clone(_.alloc);
        if (_.scheme != null) _.scheme.?.deinit();
        _.scheme = cloned;
    }

    pub fn setAuthority(*_, a: []const u8): !void {
        const parsed = Authority.parse(a) catch return URIReferenceError.InvalidAuthority;
        const cloned = try parsed.clone(_.alloc);
        if (_.authority != null) _.authority.?.deinit();
        _.authority = cloned;
    }

    pub fn setPath(*_, p: []const u8): !void {
        const parsed = Path.parse(_.alloc, p) catch return URIReferenceError.InvalidPath;
        if (_.path != null) _.path.?.deinit();
        _.path = parsed;
    }

    pub fn setQuery(*_, q: []const u8): !void {
        const parsed = Query.parse(q) catch return URIReferenceError.InvalidQuery;
        const cloned = try parsed.clone(_.alloc);
        if (_.query != null) _.query.?.deinit();
        _.query = cloned;
    }

    pub fn setFragment(*_, f: []const u8): !void {
        const parsed = Fragment.parse(f) catch return URIReferenceError.InvalidFragment;
        const cloned = try parsed.clone(_.alloc);
        if (_.fragment != null) _.fragment.?.deinit();
        _.fragment = cloned;
    }

    /// Consumes the builder's components and produces a validated `URIReference`.
    pub fn build(*_): !URIReference {
        const p = _.path orelse Path.empty(_.alloc);
        const s = _.scheme;
        const a = _.authority;
        const q = _.query;
        const f = _.fragment;
        _.scheme = null;
        _.authority = null;
        _.path = null;
        _.query = null;
        _.fragment = null;
        return URIReference {
            alloc: _.alloc,
            scheme: s,
            authority: a,
            path: p,
            query: q,
            fragment: f,
        };
    }
}
