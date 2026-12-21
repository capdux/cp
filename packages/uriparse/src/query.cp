// RFC 3986 Section 3.4 Query component + key/value query parameter parser & builder.
// Mirrors uriparse/src/query.rs.
const std = @import("std");
import {
    percentEncodedEquality,
    percentEncodedHash,
    normalizePercentEncoded,
    percentEncodeUnreserved,
    percentDecode,
    validatePercentEncodedSlice,
} from "./utility.cp";

pub error QueryError {
    InvalidCharacter,
    InvalidPercentEncoding,
    OutOfMemory,
}

/// RFC 3986 Section 3.4 Query component (`*( pchar / "/" / "?" )`).
pub struct Query {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub normalized: bool,

    pub static fn parse(value: []const u8): QueryError!Query {
        let norm = true;
        if (!validatePercentEncodedSlice(value, true, true, true, true, true, &norm)) {
            return QueryError.InvalidCharacter;
        }
        return Query {
            raw: value,
            owned: null,
            alloc: null,
            normalized: norm,
        };
    }

    pub static fn empty(): Query {
        return Query { raw: "", owned: null, alloc: null, normalized: true };
    }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Query {
        const dup = try unsafe { alloc.dupe(u8, _.raw) };
        return Query { raw: dup, owned: dup, alloc: alloc, normalized: _.normalized };
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn len(): usize { return _.raw.len; }
    pub fn isEmpty(): bool { return _.raw.len == 0; }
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

    pub fn eql(other: Query): bool {
        return percentEncodedEquality(_.raw, other.raw, true);
    }

    pub fn eqlStr(s: []const u8): bool {
        return percentEncodedEquality(_.raw, s, true);
    }

    pub fn hashVal(): u64 {
        return percentEncodedHash(_.raw, true);
    }

    /// Returns an iterator over raw `&`-delimited `key=value` pairs in this query.
    pub fn pairs(): QueryPairIter {
        return QueryPairIter.init(_.raw);
    }

    /// Looks up the first raw value for `key` in `&`-delimited `k=v` pairs.
    pub fn getParam(key: []const u8): ([]const u8)? {
        let it = _.pairs();
        while (p := it.next()) {
            if (std.mem.eql(u8, p.key, key)) {
                return p.value;
            }
        }
        return null;
    }
}

/// A borrowed `(key, value)` pair from a query string.
pub struct QueryPair {
    pub key: []const u8,
    pub value: []const u8,
    pub has_value: bool,
}

/// Zero-allocation iterator over `&`-delimited query parameters.
pub struct QueryPairIter {
    pub raw: []const u8,
    pub pos: usize,

    pub static fn init(raw: []const u8): QueryPairIter {
        return QueryPairIter { raw: raw, pos: 0 };
    }

    pub fn next(*_): QueryPair? {
        if (_.pos >= _.raw.len) return null;
        let end = _.pos;
        while (end < _.raw.len && _.raw[end] != '&') {
            end += 1;
        }
        const chunk = _.raw[_.pos..end];
        _.pos = if (end < _.raw.len) end + 1 else _.raw.len;
        if (eq := std.mem.indexOfScalar(u8, chunk, '=')) {
            return QueryPair {
                key: chunk[0..eq],
                value: chunk[eq + 1 ..],
                has_value: true,
            };
        }
        return QueryPair {
            key: chunk,
            value: "",
            has_value: false,
        };
    }
}

/// Owned query-string builder that percent-encodes keys and values.
pub struct QueryBuilder {
    pub alloc: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8),
    pub count: usize,

    pub static fn init(alloc: std.mem.Allocator): QueryBuilder {
        return QueryBuilder { alloc: alloc, buf: .empty, count: 0 };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn appendPair(*_, key: []const u8, value: []const u8): !void {
        if (_.count > 0) try _.buf.append(_.alloc, '&');
        const ek = try percentEncodeUnreserved(_.alloc, key);
        defer { unsafe { _.alloc.free(ek); } }
        const ev = try percentEncodeUnreserved(_.alloc, value);
        defer { unsafe { _.alloc.free(ev); } }
        try _.buf.appendSlice(_.alloc, ek);
        try _.buf.append(_.alloc, '=');
        try _.buf.appendSlice(_.alloc, ev);
        _.count += 1;
    }

    pub fn build(*_): !Query {
        const owned = try _.buf.toOwnedSlice(_.alloc);
        return Query {
            raw: owned,
            owned: owned,
            alloc: _.alloc,
            normalized: true,
        };
    }
}
