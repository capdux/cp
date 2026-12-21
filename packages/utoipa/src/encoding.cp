// Implements OpenAPI Encoding Object types for multipart and form-urlencoded content
// mirroring `crates.io/utoipa@6.0.0/src/openapi/encoding.rs`.

const std = @import("std");
import { Extensions, ParameterStyle, JsonWriter } from "./extensions.cp";
import { Ref } from "./schema_types.cp";
import { Header, RefOrHeader } from "./header.cp";

/// Named header entry inside `Encoding.headers`.
pub struct EncodingHeaderEntry {
    pub name: []const u8 = "",
    pub header: RefOrHeader = .{},
}

/// Named nested encoding entry inside `Encoding.encoding`.
pub struct EncodingPropertyEntry {
    pub property_name: []const u8 = "",
    pub encoding: Encoding = .{},
}

/// A single OpenAPI Encoding definition applied to a schema property.
pub struct Encoding {
    /// Content-Type for encoding a specific property.
    pub content_type: ([]const u8)? = null,
    /// Map of additional headers (e.g. `Content-Disposition`).
    pub headers: std.ArrayListUnmanaged(EncodingHeaderEntry) = .empty,
    /// Describes how a specific property value will be serialized.
    pub style: ParameterStyle? = null,
    /// Whether array/object property values generate separate parameters.
    pub explode: bool? = null,
    /// Whether RFC 3986 reserved characters are allowed without percent-encoding.
    pub allow_reserved: bool? = null,
    /// Encoding information for nested object properties (OpenAPI 3.2).
    pub encoding: std.ArrayListUnmanaged(EncodingPropertyEntry) = .empty,
    /// Encoding information for tuple-like nested array items (OpenAPI 3.2).
    pub prefix_encoding: std.ArrayListUnmanaged(Encoding) = .empty,
    /// Encoding information for each nested array item (OpenAPI 3.2).
    pub item_encoding: (*Encoding)? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    pub static fn new(): Encoding {
        return Encoding {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            _.headers.items[i].header.deinit(alloc);
            i += 1;
        }
        _.headers.deinit(alloc);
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
        try w.writeOptStringField(&first, "contentType", _.content_type);
        if (_.headers.items.len > 0) {
            try w.writeFieldKey(&first, "headers");
            try w.beginObject();
            let hf = true;
            for (h of _.headers.items) {
                try w.writeFieldKey(&hf, h.name);
                try h.header.writeJson(w);
            }
            try w.endObject(!hf);
        }
        if (st := _.style) {
            try w.writeFieldKey(&first, "style");
            try w.writeString(st.asStr());
        }
        try w.writeOptBoolField(&first, "explode", _.explode);
        try w.writeOptBoolField(&first, "allowReserved", _.allow_reserved);
        if (_.encoding.items.len > 0) {
            try w.writeFieldKey(&first, "encoding");
            try w.beginObject();
            let ef = true;
            for (e of _.encoding.items) {
                try w.writeFieldKey(&ef, e.property_name);
                try e.encoding.writeJson(w);
            }
            try w.endObject(!ef);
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

/// Fluent builder for constructing `Encoding`.
pub struct EncodingBuilder {
    pub inner: Encoding = .{},

    pub static fn new(): EncodingBuilder {
        return EncodingBuilder {};
    }

    pub fn contentType(val: ([]const u8)?): EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        next.inner.content_type = val;
        return next;
    }

    pub fn header(alloc: std.mem.Allocator, header_name: []const u8, h: Header): !EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.headers.items.len) {
            if (std.mem.eql(u8, next.inner.headers.items[i].name, header_name)) {
                next.inner.headers.items[i].header = RefOrHeader.fromHeader(h);
                return next;
            }
            i += 1;
        }
        try next.inner.headers.append(alloc, EncodingHeaderEntry {
            name: header_name,
            header: RefOrHeader.fromHeader(h),
        });
        return next;
    }

    pub fn headerRef(alloc: std.mem.Allocator, header_name: []const u8, r: Ref): !EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.headers.items.len) {
            if (std.mem.eql(u8, next.inner.headers.items[i].name, header_name)) {
                next.inner.headers.items[i].header = RefOrHeader.fromRef(r);
                return next;
            }
            i += 1;
        }
        try next.inner.headers.append(alloc, EncodingHeaderEntry {
            name: header_name,
            header: RefOrHeader.fromRef(r),
        });
        return next;
    }

    pub fn style(val: ParameterStyle?): EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        next.inner.style = val;
        return next;
    }

    pub fn explode(val: bool?): EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        next.inner.explode = val;
        return next;
    }

    pub fn allowReserved(val: bool?): EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        next.inner.allow_reserved = val;
        return next;
    }

    pub fn encoding(alloc: std.mem.Allocator, property_name: []const u8, enc: Encoding): !EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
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

    pub fn prefixEncoding(alloc: std.mem.Allocator, items_slice: []const Encoding): !EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        next.inner.prefix_encoding.clearRetainingCapacity();
        for (item of items_slice) {
            try next.inner.prefix_encoding.append(alloc, item);
        }
        return next;
    }

    pub fn itemEncoding(alloc: std.mem.Allocator, ie: Encoding?): !EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        if (val := ie) {
            let ptr = try unsafe { alloc.create(Encoding) };
            ptr.* = val;
            next.inner.item_encoding = ptr;
        } else {
            next.inner.item_encoding = null;
        }
        return next;
    }

    pub fn extensions(ext: Extensions?): EncodingBuilder {
        let next = EncodingBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Encoding {
        return _.inner;
    }
}
