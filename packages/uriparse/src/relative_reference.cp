// RFC 3986 Section 4.2 RelativeReference & RelativeReferenceBuilder.
// Mirrors uriparse/src/relative_reference.rs.
const std = @import("std");
import { Authority } from "./authority.cp";
import { Path } from "./path.cp";
import { Query } from "./query.cp";
import { Fragment } from "./fragment.cp";
import { URIReference, URIReferenceBuilder } from "./uri_reference.cp";
import { URI } from "./uri.cp";

pub error RelativeReferenceError {
    HasScheme,
    InvalidAuthority,
    InvalidPath,
    InvalidQuery,
    InvalidFragment,
    OutOfMemory,
}

/// RFC 3986 Section 4.2 RelativeReference: a `URIReference` guaranteed to have NO `Scheme`.
pub struct RelativeReference {
    pub inner: URIReference,

    /// Strictly parses an RFC 3986 relative-reference (fails with `HasScheme` if a scheme is present).
    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !RelativeReference {
        let target_ref = try URIReference.parse(alloc, input);
        errdefer target_ref.deinit();
        if (target_ref.hasScheme()) {
            return RelativeReferenceError.HasScheme;
        }
        return RelativeReference { inner: target_ref };
    }

    pub static fn fromReference(target_ref: URIReference): RelativeReferenceError!RelativeReference {
        if (target_ref.hasScheme()) return RelativeReferenceError.HasScheme;
        return RelativeReference { inner: target_ref };
    }

    pub fn intoReference(): URIReference {
        return _.inner;
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !RelativeReference {
        return RelativeReference { inner: try _.inner.clone(alloc) };
    }

    pub fn authority(): Authority? { return _.inner.authority; }
    pub fn path(): Path { return _.inner.path; }
    pub fn query(): Query? { return _.inner.query; }
    pub fn fragment(): Fragment? { return _.inner.fragment; }

    pub fn hasAuthority(): bool { return _.inner.hasAuthority(); }
    pub fn hasQuery(): bool { return _.inner.hasQuery(); }
    pub fn hasFragment(): bool { return _.inner.hasFragment(); }
    pub fn isNormalized(): bool { return _.inner.isNormalized(); }

    pub fn normalize(*_): !void {
        try _.inner.normalize();
    }

    /// Resolves this relative reference against `base` per RFC 3986 Section 5.2.
    pub fn resolveAgainst(alloc: std.mem.Allocator, base: *const URI): !URI {
        const inner_val = _.inner;
        return base.resolve(alloc, &inner_val);
    }

    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        try _.inner.writeTo(out, alloc);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return _.inner.toString(alloc);
    }

    pub fn eql(other: *const RelativeReference): bool {
        return _.inner.eql(&other.inner);
    }
}

/// Fluent builder for constructing a validated `RelativeReference` (no scheme).
pub struct RelativeReferenceBuilder {
    pub inner: URIReferenceBuilder,

    pub static fn init(alloc: std.mem.Allocator): RelativeReferenceBuilder {
        return RelativeReferenceBuilder { inner: URIReferenceBuilder.init(alloc) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn setAuthority(*_, a: []const u8): !void { try _.inner.setAuthority(a); }
    pub fn setPath(*_, p: []const u8): !void { try _.inner.setPath(p); }
    pub fn setQuery(*_, q: []const u8): !void { try _.inner.setQuery(q); }
    pub fn setFragment(*_, f: []const u8): !void { try _.inner.setFragment(f); }

    pub fn build(*_): !RelativeReference {
        const target_ref = try _.inner.build();
        return RelativeReference { inner: target_ref };
    }
}
