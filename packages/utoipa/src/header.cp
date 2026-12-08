// Implements OpenAPI Header Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/header.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Extensions, Deprecated, ParameterStyle, JsonWriter } from "./extensions.cp";
import { Type, Object, Ref, RefOrSchema } from "./schema_types.cp";
import { writeRefOrSchemaJson } from "./schema_composed.cp";
import { RefOrExample } from "./example.cp";

// ============================================================================
// Header Example & Media Type Content Entries
// ============================================================================

/// Named example entry used on `Header` and `HeaderContent`.
pub struct NamedExampleEntry {
    pub name: []const u8 = "",
    pub example: RefOrExample = .{},
}

/// Media Type representation used inside `Header.content` (OpenAPI 3.1/3.2).
pub struct HeaderContent {
    pub schema: RefOrSchema? = null,
    pub item_schema: RefOrSchema? = null,
    pub description: ([]const u8)? = null,
    pub example: JsonValue? = null,
    pub examples: std.ArrayListUnmanaged(NamedExampleEntry) = .empty,
    pub extensions: Extensions? = null,

    pub static fn new(schema: RefOrSchema?): HeaderContent {
        return HeaderContent { schema: schema };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.schema != null) _.schema.?.deinit(alloc);
        if (_.item_schema != null) _.item_schema.?.deinit(alloc);
        let i: usize = 0;
        while (i < _.examples.items.len) {
            _.examples.items[i].example.deinit(alloc);
            i += 1;
        }
        _.examples.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        if (s := _.schema) {
            try w.writeFieldKey(&first, "schema");
            try writeRefOrSchemaJson(w, s);
        }
        if (is := _.item_schema) {
            try w.writeFieldKey(&first, "itemSchema");
            try writeRefOrSchemaJson(w, is);
        }
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeOptJsonValueField(&first, "example", _.example);
        if (_.examples.items.len > 0) {
            try w.writeFieldKey(&first, "examples");
            try w.beginObject();
            let ef = true;
            for (e of _.examples.items) {
                try w.writeFieldKey(&ef, e.name);
                try e.example.writeJson(w);
            }
            try w.endObject(!ef);
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }
}

/// Discriminant for `RefOrHeaderContent`.
pub enum RefOrHeaderContentKind {
    Ref,
    T,
}

/// Either a `$ref` or an inline `HeaderContent`.
pub struct RefOrHeaderContent {
    pub kind: RefOrHeaderContentKind = RefOrHeaderContentKind.T,
    pub ref_val: Ref = .{},
    pub content_val: HeaderContent = .{},

    pub static fn fromRef(r: Ref): RefOrHeaderContent {
        return RefOrHeaderContent { kind: RefOrHeaderContentKind.Ref, ref_val: r };
    }

    pub static fn fromContent(c: HeaderContent): RefOrHeaderContent {
        return RefOrHeaderContent { kind: RefOrHeaderContentKind.T, content_val: c };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.content_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.content_val.writeJson(w),
        }
    }
}

/// Named content entry on `Header`.
pub struct HeaderContentEntry {
    pub content_type: []const u8 = "",
    pub content: RefOrHeaderContent = .{},
}

// ============================================================================
// Header & HeaderBuilder
// ============================================================================

/// OpenAPI Header Object for response headers and multipart encoding headers.
pub struct Header {
    /// Schema of header type (defaults to `Type.String` via `Header.defaultValue()`).
    pub schema: RefOrSchema? = null,
    /// Additional description of the header value.
    pub description: ([]const u8)? = null,
    /// Declares the header deprecated status.
    pub deprecated: Deprecated? = null,
    /// Describes how the header value will be serialized.
    pub style: ParameterStyle? = null,
    /// When `true`, generates separate header values for array/object items.
    pub explode: bool? = null,
    /// Example of the header potential value.
    pub example: JsonValue? = null,
    /// Map of named examples.
    pub examples: std.ArrayListUnmanaged(NamedExampleEntry) = .empty,
    /// Map containing media type representations for the header.
    pub content: std.ArrayListUnmanaged(HeaderContentEntry) = .empty,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a default `Header` with `String` schema (matches `Header::default()` in utoipa).
    pub static fn defaultValue(): Header {
        return Header {
            schema: RefOrSchema.fromObject(Object.withType(Type.String)),
        };
    }

    /// Construct a new `Header` with a custom `RefOrSchema`.
    pub static fn new(component: RefOrSchema): Header {
        return Header {
            schema: component,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.schema != null) _.schema.?.deinit(alloc);
        let i: usize = 0;
        while (i < _.examples.items.len) {
            _.examples.items[i].example.deinit(alloc);
            i += 1;
        }
        _.examples.deinit(alloc);
        i = 0;
        while (i < _.content.items.len) {
            _.content.items[i].content.deinit(alloc);
            i += 1;
        }
        _.content.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        if (s := _.schema) {
            try w.writeFieldKey(&first, "schema");
            try writeRefOrSchemaJson(w, s);
        }
        try w.writeOptStringField(&first, "description", _.description);
        if (dep := _.deprecated) {
            try w.writeFieldKey(&first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (st := _.style) {
            try w.writeFieldKey(&first, "style");
            try w.writeString(st.asStr());
        }
        try w.writeOptBoolField(&first, "explode", _.explode);
        try w.writeOptJsonValueField(&first, "example", _.example);
        if (_.examples.items.len > 0) {
            try w.writeFieldKey(&first, "examples");
            try w.beginObject();
            let ef = true;
            for (e of _.examples.items) {
                try w.writeFieldKey(&ef, e.name);
                try e.example.writeJson(w);
            }
            try w.endObject(!ef);
        }
        if (_.content.items.len > 0) {
            try w.writeFieldKey(&first, "content");
            try w.beginObject();
            let cf = true;
            for (c of _.content.items) {
                try w.writeFieldKey(&cf, c.content_type);
                try c.content.writeJson(w);
            }
            try w.endObject(!cf);
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Fluent builder for constructing `Header`.
pub struct HeaderBuilder {
    pub inner: Header = Header.defaultValue(),

    pub static fn new(): HeaderBuilder {
        return HeaderBuilder { inner: Header.defaultValue() };
    }

    pub fn schema(component: RefOrSchema?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.schema = component;
        return next;
    }

    pub fn content(alloc: std.mem.Allocator, content_type: []const u8, c: RefOrHeaderContent): !HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.content.items.len) {
            if (std.mem.eql(u8, next.inner.content.items[i].content_type, content_type)) {
                next.inner.content.items[i].content = c;
                return next;
            }
            i += 1;
        }
        try next.inner.content.append(alloc, HeaderContentEntry {
            content_type: content_type,
            content: c,
        });
        return next;
    }

    pub fn description(val: ([]const u8)?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn deprecated(val: Deprecated?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.deprecated = val;
        return next;
    }

    pub fn style(val: ParameterStyle?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.style = val;
        return next;
    }

    pub fn explode(val: bool?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.explode = val;
        return next;
    }

    pub fn example(val: JsonValue?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    pub fn addExample(alloc: std.mem.Allocator, name: []const u8, ex: RefOrExample): !HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.examples.items.len) {
            if (std.mem.eql(u8, next.inner.examples.items[i].name, name)) {
                next.inner.examples.items[i].example = ex;
                return next;
            }
            i += 1;
        }
        try next.inner.examples.append(alloc, NamedExampleEntry { name: name, example: ex });
        return next;
    }

    pub fn extensions(ext: Extensions?): HeaderBuilder {
        let next = HeaderBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Header {
        return _.inner;
    }

    pub fn toRefOr(): RefOrHeader {
        return RefOrHeader.fromHeader(_.inner);
    }
}

/// Discriminant for `RefOrHeader`.
pub enum RefOrHeaderKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Header`.
pub struct RefOrHeader {
    pub kind: RefOrHeaderKind = RefOrHeaderKind.T,
    pub ref_val: Ref = .{},
    pub header_val: Header = .{},

    pub static fn fromRef(r: Ref): RefOrHeader {
        return RefOrHeader { kind: RefOrHeaderKind.Ref, ref_val: r };
    }

    pub static fn fromHeader(h: Header): RefOrHeader {
        return RefOrHeader { kind: RefOrHeaderKind.T, header_val: h };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.header_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.header_val.writeJson(w),
        }
    }
}
