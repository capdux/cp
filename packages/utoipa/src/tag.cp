// Implements OpenAPI Tag Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/tag.rs`.

const std = @import("std");
import { Extensions, JsonWriter, optStrEql, optExtensionsEql } from "./extensions.cp";
import { ExternalDocs } from "./external_docs.cp";

/// OpenAPI Tag Object providing additional metadata for tags used by path operations.
pub struct Tag {
    /// Name of the tag. Should match to tag of operation.
    pub name: []const u8 = "",
    /// Short summary for the tag (OpenAPI 3.2).
    pub summary: ([]const u8)? = null,
    /// Additional description for the tag shown in the document.
    pub description: ([]const u8)? = null,
    /// Name of this tag's parent tag (OpenAPI 3.2).
    pub parent: ([]const u8)? = null,
    /// Kind of tag, allowing tooling to distinguish grouping tags from other tag purposes.
    pub kind: ([]const u8)? = null,
    /// Additional external documentation for the tag.
    pub external_docs: ExternalDocs? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `Tag` with the given name.
    pub static fn new(name: []const u8): Tag {
        return Tag {
            name: name,
        };
    }

    /// Construct an empty default `Tag`.
    pub static fn defaultValue(): Tag {
        return Tag {};
    }

    /// Release any owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.external_docs != null) {
            _.external_docs.?.deinit(alloc);
        }
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.external_docs = null;
        _.extensions = null;
    }

    /// Equality comparison against another `Tag`.
    pub fn eql(other: Tag): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (!optStrEql(_.summary, other.summary)) return false;
        if (!optStrEql(_.description, other.description)) return false;
        if (!optStrEql(_.parent, other.parent)) return false;
        if (!optStrEql(_.kind, other.kind)) return false;
        if (_.external_docs == null and other.external_docs != null) return false;
        if (_.external_docs != null and other.external_docs == null) return false;
        if (_.external_docs != null and !_.external_docs.?.eql(other.external_docs.?)) return false;
        return optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `Tag` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "name");
        try w.writeString(_.name);
        try w.writeOptStringField(&first, "summary", _.summary);
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeOptStringField(&first, "parent", _.parent);
        try w.writeOptStringField(&first, "kind", _.kind);
        if (ed := _.external_docs) {
            try w.writeFieldKey(&first, "externalDocs");
            try ed.writeJson(w);
        }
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

/// Builder for constructing `Tag`.
pub struct TagBuilder {
    pub inner: Tag = .{},

    /// Construct a new `TagBuilder`.
    pub static fn new(): TagBuilder {
        return TagBuilder {};
    }

    /// Set name of the tag.
    pub fn name(tag_name: []const u8): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.name = tag_name;
        return next;
    }

    /// Set short summary for the tag.
    pub fn summary(s: ([]const u8)?): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.summary = s;
        return next;
    }

    /// Set additional description for the tag.
    pub fn description(desc: ([]const u8)?): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.description = desc;
        return next;
    }

    /// Set parent tag name.
    pub fn parent(p: ([]const u8)?): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.parent = p;
        return next;
    }

    /// Set tag kind.
    pub fn kind(k: ([]const u8)?): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.kind = k;
        return next;
    }

    /// Set external documentation for the tag.
    pub fn externalDocs(ed: ExternalDocs?): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.external_docs = ed;
        return next;
    }

    /// Set OpenAPI extensions (`x-something`) for the tag.
    pub fn extensions(ext: Extensions?): TagBuilder {
        let next = TagBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `Tag`.
    pub fn build(): Tag {
        return _.inner;
    }
}
