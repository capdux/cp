// Implements OpenAPI Content (Media Type Object) types for request bodies and responses
// mirroring `crates.io/utoipa@6.0.0/src/openapi/content.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Extensions, JsonWriter } from "./extensions.cp";
import { Ref, RefOrSchema } from "./schema_types.cp";
import { writeRefOrSchemaJson } from "./schema_composed.cp";
import { RefOrExample } from "./example.cp";
import { NamedExampleEntry } from "./header.cp";
import { Encoding, EncodingPropertyEntry } from "./encoding.cp";

/// OpenAPI Media Type Object holding schema, examples, and encoding for request/response bodies.
pub struct Content {
    /// Schema used in response body or request body.
    pub schema: RefOrSchema? = null,
    /// Schema used for each item in a streaming or event-based media type (OpenAPI 3.2).
    pub item_schema: RefOrSchema? = null,
    /// Description of this media type (supports markdown syntax).
    pub description: ([]const u8)? = null,
    /// Single example value for request body or response body.
    pub example: JsonValue? = null,
    /// Named examples (mutually exclusive with `example`).
    pub examples: std.ArrayListUnmanaged(NamedExampleEntry) = .empty,
    /// Map between a property name and its `Encoding` information.
    pub encoding: std.ArrayListUnmanaged(EncodingPropertyEntry) = .empty,
    /// Encoding information for tuple-like sequential/array items (OpenAPI 3.2).
    pub prefix_encoding: std.ArrayListUnmanaged(Encoding) = .empty,
    /// Encoding information for each item in a sequential/array media type (OpenAPI 3.2).
    pub item_encoding: (*Encoding)? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `Content` object for the provided optional schema.
    pub static fn new(schema: RefOrSchema?): Content {
        return Content { schema: schema };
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
        i = 0;
        while (i < _.encoding.items.len) {
            _.encoding.items[i].encoding.deinit(alloc);
            i += 1;
        }
        _.encoding.deinit(alloc);
        i = 0;
        while (i < _.prefix_encoding.items.len) {
            _.prefix_encoding.items[i].deinit(alloc);
            i += 1;
        }
        _.prefix_encoding.deinit(alloc);
        if (ie := _.item_encoding) {
            ie.deinit(alloc);
            unsafe { alloc.destroy(ie); }
            _.item_encoding = null;
        }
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
        if (_.encoding.items.len > 0) {
            try w.writeFieldKey(&first, "encoding");
            try w.beginObject();
            let encf = true;
            for (e of _.encoding.items) {
                try w.writeFieldKey(&encf, e.property_name);
                try e.encoding.writeJson(w);
            }
            try w.endObject(!encf);
        }
        if (_.prefix_encoding.items.len > 0) {
            try w.writeFieldKey(&first, "prefixEncoding");
            try w.beginArray();
            let pf = true;
            for (pe of _.prefix_encoding.items) {
                try w.writeArraySep(&pf);
                try pe.writeJson(w);
            }
            try w.endArray(!pf);
        }
        if (ie := _.item_encoding) {
            try w.writeFieldKey(&first, "itemEncoding");
            try ie.writeJson(w);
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

/// Fluent builder for constructing `Content`.
pub struct ContentBuilder {
    pub inner: Content = .{},

    pub static fn new(): ContentBuilder {
        return ContentBuilder {};
    }

    pub fn schema(val: RefOrSchema?): ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        next.inner.schema = val;
        return next;
    }

    pub fn itemSchema(val: RefOrSchema?): ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        next.inner.item_schema = val;
        return next;
    }

    pub fn description(val: ([]const u8)?): ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn example(val: JsonValue?): ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    pub fn addExample(alloc: std.mem.Allocator, name: []const u8, ex: RefOrExample): !ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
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

    pub fn encoding(alloc: std.mem.Allocator, property_name: []const u8, enc: Encoding): !ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.encoding.items.len) {
            if (std.mem.eql(u8, next.inner.encoding.items[i].property_name, property_name)) {
                next.inner.encoding.items[i].encoding = enc;
                return next;
            }
            i += 1;
        }
        try next.inner.encoding.append(alloc, EncodingPropertyEntry {
            property_name: property_name,
            encoding: enc,
        });
        return next;
    }

    pub fn prefixEncoding(alloc: std.mem.Allocator, items_slice: []const Encoding): !ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        next.inner.prefix_encoding.clearRetainingCapacity();
        for (item of items_slice) {
            try next.inner.prefix_encoding.append(alloc, item);
        }
        return next;
    }

    pub fn itemEncoding(alloc: std.mem.Allocator, ie: Encoding?): !ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        if (val := ie) {
            let ptr = try unsafe { alloc.create(Encoding) };
            ptr.* = val;
            next.inner.item_encoding = ptr;
        } else {
            next.inner.item_encoding = null;
        }
        return next;
    }

    pub fn extensions(ext: Extensions?): ContentBuilder {
        let next = ContentBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Content {
        return _.inner;
    }

    pub fn toRefOr(): RefOrContent {
        return RefOrContent.fromContent(_.inner);
    }
}

/// Discriminant for `RefOrContent`.
pub enum RefOrContentKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Content`.
pub struct RefOrContent {
    pub kind: RefOrContentKind = RefOrContentKind.T,
    pub ref_val: Ref = .{},
    pub content_val: Content = .{},

    pub static fn fromRef(r: Ref): RefOrContent {
        return RefOrContent { kind: RefOrContentKind.Ref, ref_val: r };
    }

    pub static fn fromContent(c: Content): RefOrContent {
        return RefOrContent { kind: RefOrContentKind.T, content_val: c };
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

/// Named content-type entry used across `RequestBody`, `Response`, and `Parameter`.
pub struct NamedContentEntry {
    pub content_type: []const u8 = "",
    pub content: RefOrContent = .{},
}
