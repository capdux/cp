// Implements OpenAPI Request Body Object types and RequestBodyExt helpers
// mirroring `crates.io/utoipa@6.0.0/src/openapi/request_body.rs`.

const std = @import("std");
import { Extensions, Required, JsonWriter } from "./extensions.cp";
import { Ref, RefOrSchema } from "./schema_types.cp";
import { Content, RefOrContent, NamedContentEntry } from "./content.cp";

/// OpenAPI Request Body Object.
pub struct RequestBody {
    /// Additional description of `RequestBody` supporting markdown syntax.
    pub description: ([]const u8)? = null,
    /// Map of request body contents mapped by content type (e.g. `"application/json"`).
    pub content: std.ArrayListUnmanaged(NamedContentEntry) = .empty,
    /// Determines whether request body is required in the request.
    pub required: Required? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new empty `RequestBody`.
    pub static fn new(): RequestBody {
        return RequestBody {};
    }

    /// Release all heap memory owned by this `RequestBody`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.content.items.len) {
            _.content.items[i].content.deinit(alloc);
            i += 1;
        }
        _.content.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    /// Look up a content representation by media type.
    pub fn getContent(content_type: []const u8): RefOrContent? {
        for (c of _.content.items) {
            if (std.mem.eql(u8, c.content_type, content_type)) return c.content;
        }
        return null;
    }

    /// Insert or replace a content entry.
    pub fn setContent(*_, alloc: std.mem.Allocator, content_type: []const u8, c: RefOrContent): !void {
        let i: usize = 0;
        while (i < _.content.items.len) {
            if (std.mem.eql(u8, _.content.items[i].content_type, content_type)) {
                _.content.items[i].content = c;
                return;
            }
            i += 1;
        }
        try _.content.append(alloc, NamedContentEntry {
            content_type: content_type,
            content: c,
        });
    }

    /// Convenience extension (mirrors `RequestBodyExt::json_schema_ref`): adds
    /// `"application/json"` content referencing `#/components/schemas/<ref_name>`.
    pub fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: []const u8): !RequestBody {
        let next = RequestBody {
            description: _.description,
            content: _.content,
            required: _.required,
            extensions: _.extensions,
        };
        const r = try Ref.fromSchemaName(alloc, ref_name);
        try next.setContent(alloc, "application/json", RefOrContent.fromContent(Content.new(RefOrSchema.fromRef(r))));
        return next;
    }

    /// Write this `RequestBody` into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeFieldKey(&first, "content");
        try w.beginObject();
        let cf = true;
        for (c of _.content.items) {
            try w.writeFieldKey(&cf, c.content_type);
            try c.content.writeJson(w);
        }
        try w.endObject(!cf);
        if (req := _.required) {
            try w.writeFieldKey(&first, "required");
            try w.writeBool(req.asBool());
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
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

/// Fluent builder for constructing `RequestBody`.
pub struct RequestBodyBuilder {
    pub inner: RequestBody = .{},

    pub static fn new(): RequestBodyBuilder {
        return RequestBodyBuilder {};
    }

    pub fn description(val: ([]const u8)?): RequestBodyBuilder {
        let next = RequestBodyBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn required(val: Required?): RequestBodyBuilder {
        let next = RequestBodyBuilder { inner: _.inner };
        next.inner.required = val;
        return next;
    }

    pub fn content(alloc: std.mem.Allocator, content_type: []const u8, c: Content): !RequestBodyBuilder {
        let next = RequestBodyBuilder { inner: _.inner };
        try next.inner.setContent(alloc, content_type, RefOrContent.fromContent(c));
        return next;
    }

    pub fn contentRef(alloc: std.mem.Allocator, content_type: []const u8, r: Ref): !RequestBodyBuilder {
        let next = RequestBodyBuilder { inner: _.inner };
        try next.inner.setContent(alloc, content_type, RefOrContent.fromRef(r));
        return next;
    }

    /// Convenience extension (mirrors `RequestBodyExt::json_schema_ref`).
    pub fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: []const u8): !RequestBodyBuilder {
        const r = try Ref.fromSchemaName(alloc, ref_name);
        return _.content(alloc, "application/json", Content.new(RefOrSchema.fromRef(r)));
    }

    pub fn extensions(ext: Extensions?): RequestBodyBuilder {
        let next = RequestBodyBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): RequestBody {
        return _.inner;
    }

    pub fn toRefOr(): RefOrRequestBody {
        return RefOrRequestBody.fromRequestBody(_.inner);
    }
}

/// Discriminant for `RefOrRequestBody`.
pub enum RefOrRequestBodyKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `RequestBody`.
pub struct RefOrRequestBody {
    pub kind: RefOrRequestBodyKind = RefOrRequestBodyKind.T,
    pub ref_val: Ref = .{},
    pub body_val: RequestBody = .{},

    pub static fn fromRef(r: Ref): RefOrRequestBody {
        return RefOrRequestBody { kind: RefOrRequestBodyKind.Ref, ref_val: r };
    }

    pub static fn fromRequestBody(b: RequestBody): RefOrRequestBody {
        return RefOrRequestBody { kind: RefOrRequestBodyKind.T, body_val: b };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.body_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.body_val.writeJson(w),
        }
    }
}
