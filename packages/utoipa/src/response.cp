// Implements OpenAPI Response and Responses Object types and ResponseExt helpers
// mirroring `crates.io/utoipa@6.0.0/src/openapi/response.rs`.

const std = @import("std");
import { Extensions, JsonWriter } from "./extensions.cp";
import { Ref, RefOrSchema } from "./schema_types.cp";
import { Header, RefOrHeader } from "./header.cp";
import { Content, RefOrContent, NamedContentEntry } from "./content.cp";
import { RefOrLink } from "./link.cp";

/// Named header entry inside a `Response`.
pub struct ResponseHeaderEntry {
    pub name: []const u8 = "",
    pub header: RefOrHeader = .{},
}

/// Named link entry inside a `Response`.
pub struct ResponseLinkEntry {
    pub name: []const u8 = "",
    pub link: RefOrLink = .{},
}

// ============================================================================
// Response & ResponseBuilder
// ============================================================================

/// OpenAPI Response Object describing a single operation response.
pub struct Response {
    /// Short summary of the response (OpenAPI 3.2).
    pub summary: ([]const u8)? = null,
    /// Description of the response (supports markdown syntax).
    pub description: []const u8 = "",
    /// Map of response headers by name (`Content-Type` is ignored per spec).
    pub headers: std.ArrayListUnmanaged(ResponseHeaderEntry) = .empty,
    /// Insertion-ordered map of response `Content` objects by media type (e.g. `"application/json"`).
    pub content: std.ArrayListUnmanaged(NamedContentEntry) = .empty,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,
    /// Map of operation links that can be followed from this response.
    pub links: std.ArrayListUnmanaged(ResponseLinkEntry) = .empty,

    /// Construct a new `Response` with the given description.
    pub static fn new(description: []const u8): Response {
        return Response { description: description };
    }

    /// Construct an empty default `Response`.
    pub static fn defaultValue(): Response {
        return Response {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            _.headers.items[i].header.deinit(alloc);
            i += 1;
        }
        _.headers.deinit(alloc);
        i = 0;
        while (i < _.content.items.len) {
            _.content.items[i].content.deinit(alloc);
            i += 1;
        }
        _.content.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
        i = 0;
        while (i < _.links.items.len) {
            _.links.items[i].link.deinit(alloc);
            i += 1;
        }
        _.links.deinit(alloc);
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

    /// Convenience extension (mirrors `ResponseExt::json_schema_ref`): adds
    /// `"application/json"` content referencing `#/components/schemas/<ref_name>`.
    pub fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: []const u8): !Response {
        let next = Response {
            summary: _.summary,
            description: _.description,
            headers: _.headers,
            content: _.content,
            extensions: _.extensions,
            links: _.links,
        };
        const r = try Ref.fromSchemaName(alloc, ref_name);
        try next.setContent(alloc, "application/json", RefOrContent.fromContent(Content.new(RefOrSchema.fromRef(r))));
        return next;
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeOptStringField(&first, "summary", _.summary);
        try w.writeNonEmptyStringField(&first, "description", _.description);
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
        if (_.links.items.len > 0) {
            try w.writeFieldKey(&first, "links");
            try w.beginObject();
            let lf = true;
            for (l of _.links.items) {
                try w.writeFieldKey(&lf, l.name);
                try l.link.writeJson(w);
            }
            try w.endObject(!lf);
        }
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

/// Fluent builder for constructing `Response`.
pub struct ResponseBuilder {
    pub inner: Response = .{},

    pub static fn new(): ResponseBuilder {
        return ResponseBuilder {};
    }

    pub fn description(val: []const u8): ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn summary(val: ([]const u8)?): ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        next.inner.summary = val;
        return next;
    }

    pub fn content(alloc: std.mem.Allocator, content_type: []const u8, c: Content): !ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        try next.inner.setContent(alloc, content_type, RefOrContent.fromContent(c));
        return next;
    }

    pub fn contentRef(alloc: std.mem.Allocator, content_type: []const u8, r: Ref): !ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        try next.inner.setContent(alloc, content_type, RefOrContent.fromRef(r));
        return next;
    }

    pub fn header(alloc: std.mem.Allocator, name: []const u8, h: Header): !ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.headers.items.len) {
            if (std.mem.eql(u8, next.inner.headers.items[i].name, name)) {
                next.inner.headers.items[i].header = RefOrHeader.fromHeader(h);
                return next;
            }
            i += 1;
        }
        try next.inner.headers.append(alloc, ResponseHeaderEntry {
            name: name,
            header: RefOrHeader.fromHeader(h),
        });
        return next;
    }

    pub fn headerRef(alloc: std.mem.Allocator, name: []const u8, r: Ref): !ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.headers.items.len) {
            if (std.mem.eql(u8, next.inner.headers.items[i].name, name)) {
                next.inner.headers.items[i].header = RefOrHeader.fromRef(r);
                return next;
            }
            i += 1;
        }
        try next.inner.headers.append(alloc, ResponseHeaderEntry {
            name: name,
            header: RefOrHeader.fromRef(r),
        });
        return next;
    }

    pub fn link(alloc: std.mem.Allocator, name: []const u8, l: RefOrLink): !ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.links.items.len) {
            if (std.mem.eql(u8, next.inner.links.items[i].name, name)) {
                next.inner.links.items[i].link = l;
                return next;
            }
            i += 1;
        }
        try next.inner.links.append(alloc, ResponseLinkEntry {
            name: name,
            link: l,
        });
        return next;
    }

    /// Convenience extension (mirrors `ResponseExt::json_schema_ref`).
    pub fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: []const u8): !ResponseBuilder {
        const r = try Ref.fromSchemaName(alloc, ref_name);
        return _.content(alloc, "application/json", Content.new(RefOrSchema.fromRef(r)));
    }

    pub fn extensions(ext: Extensions?): ResponseBuilder {
        let next = ResponseBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Response {
        return _.inner;
    }

    pub fn toRefOr(): RefOrResponse {
        return RefOrResponse.fromResponse(_.inner);
    }
}

/// Discriminant for `RefOrResponse`.
pub enum RefOrResponseKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Response`.
pub struct RefOrResponse {
    pub kind: RefOrResponseKind = RefOrResponseKind.T,
    pub ref_val: Ref = .{},
    pub response_val: Response = .{},

    pub static fn fromRef(r: Ref): RefOrResponse {
        return RefOrResponse { kind: RefOrResponseKind.Ref, ref_val: r };
    }

    pub static fn fromResponse(resp: Response): RefOrResponse {
        return RefOrResponse { kind: RefOrResponseKind.T, response_val: resp };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.response_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.response_val.writeJson(w),
        }
    }
}

// ============================================================================
// Responses & ResponsesBuilder
// ============================================================================

/// Status-code to `RefOrResponse` entry inside `Responses`.
pub struct StatusResponseEntry {
    pub code: []const u8 = "",
    pub response: RefOrResponse = .{},
}

/// OpenAPI Responses Object mapping HTTP status codes (or `"default"`) to `RefOrResponse`.
pub struct Responses {
    pub responses: std.ArrayListUnmanaged(StatusResponseEntry) = .empty,
    pub extensions: Extensions? = null,

    pub static fn new(): Responses {
        return Responses {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.responses.items.len) {
            _.responses.items[i].response.deinit(alloc);
            i += 1;
        }
        _.responses.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    /// Look up a response by HTTP status code (e.g. `"200"`, `"404"`, `"default"`).
    pub fn get(code: []const u8): RefOrResponse? {
        for (e of _.responses.items) {
            if (std.mem.eql(u8, e.code, code)) return e.response;
        }
        return null;
    }

    /// Insert or replace a status-code response entry.
    pub fn insert(*_, alloc: std.mem.Allocator, code: []const u8, resp: RefOrResponse): !void {
        let i: usize = 0;
        while (i < _.responses.items.len) {
            if (std.mem.eql(u8, _.responses.items[i].code, code)) {
                _.responses.items[i].response = resp;
                return;
            }
            i += 1;
        }
        try _.responses.append(alloc, StatusResponseEntry {
            code: code,
            response: resp,
        });
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        for (e of _.responses.items) {
            try w.writeFieldKey(&first, e.code);
            try e.response.writeJson(w);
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

/// Fluent builder for constructing `Responses`.
pub struct ResponsesBuilder {
    pub inner: Responses = .{},

    pub static fn new(): ResponsesBuilder {
        return ResponsesBuilder {};
    }

    pub fn response(alloc: std.mem.Allocator, code: []const u8, resp: RefOrResponse): !ResponsesBuilder {
        let next = ResponsesBuilder { inner: _.inner };
        try next.inner.insert(alloc, code, resp);
        return next;
    }

    pub fn responsesFromSlice(alloc: std.mem.Allocator, items_slice: []const StatusResponseEntry): !ResponsesBuilder {
        let next = ResponsesBuilder { inner: _.inner };
        for (item of items_slice) {
            try next.inner.insert(alloc, item.code, item.response);
        }
        return next;
    }

    pub fn extensions(ext: Extensions?): ResponsesBuilder {
        let next = ResponsesBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Responses {
        return _.inner;
    }
}
