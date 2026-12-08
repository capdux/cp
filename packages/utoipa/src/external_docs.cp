// Implements OpenAPI External Docs Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/external_docs.rs`.

const std = @import("std");
import { Extensions, JsonWriter, optStrEql, optExtensionsEql } from "./extensions.cp";

/// Reference of an external resource allowing extended documentation.
pub struct ExternalDocs {
    /// Target URL for external documentation location.
    pub url: []const u8 = "",
    /// Additional description supporting markdown syntax of the external documentation.
    pub description: ([]const u8)? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `ExternalDocs` with the given target URL.
    pub static fn new(url: []const u8): ExternalDocs {
        return ExternalDocs {
            url: url,
            description: null,
            extensions: null,
        };
    }

    /// Construct an empty default `ExternalDocs`.
    pub static fn defaultValue(): ExternalDocs {
        return ExternalDocs {};
    }

    /// Release any owned extension memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.extensions = null;
    }

    /// Create a builder initialized from this `ExternalDocs`.
    pub fn toBuilder(): ExternalDocsBuilder {
        return ExternalDocsBuilder { inner: _ };
    }

    /// Equality comparison against another `ExternalDocs`.
    pub fn eql(other: ExternalDocs): bool {
        return std.mem.eql(u8, _.url, other.url) and
            optStrEql(_.description, other.description) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `ExternalDocs` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "url");
        try w.writeString(_.url);
        try w.writeOptStringField(&first, "description", _.description);
        if (ext := _.extensions) {
            try ext.writeFlattenedJson(w, &first);
        }
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing `ExternalDocs`.
pub struct ExternalDocsBuilder {
    pub inner: ExternalDocs = .{},

    /// Construct a new empty `ExternalDocsBuilder`.
    pub static fn new(): ExternalDocsBuilder {
        return ExternalDocsBuilder {};
    }

    /// Set target URL for external documentation location.
    pub fn url(url_val: []const u8): ExternalDocsBuilder {
        let next = ExternalDocsBuilder { inner: _.inner };
        next.inner.url = url_val;
        return next;
    }

    /// Set additional description of external documentation.
    pub fn description(desc: ([]const u8)?): ExternalDocsBuilder {
        let next = ExternalDocsBuilder { inner: _.inner };
        next.inner.description = desc;
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): ExternalDocsBuilder {
        let next = ExternalDocsBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `ExternalDocs` object.
    pub fn build(): ExternalDocs {
        return _.inner;
    }
}
