// Implements OpenAPI Link Object types for responses
// mirroring `crates.io/utoipa@6.0.0/src/openapi/link.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Extensions, JsonWriter } from "./extensions.cp";
import { Server } from "./server.cp";
import { Ref } from "./schema_types.cp";

/// Single parameter key-value pair inside a `Link`.
pub struct LinkParameterEntry {
    pub name: []const u8 = "",
    pub value: JsonValue = .{},
}

/// OpenAPI Link Object representing a design-time link from a response to another operation.
pub struct Link {
    /// Relative or absolute URI reference to an OAS operation (mutually exclusive with `operation_id`).
    pub operation_ref: []const u8 = "",
    /// Name of an existing, resolvable OAS operation (mutually exclusive with `operation_ref`).
    pub operation_id: []const u8 = "",
    /// Map of parameter names to literal JSON values or runtime expressions (e.g. `"$path.id"`).
    pub parameters: std.ArrayListUnmanaged(LinkParameterEntry) = .empty,
    /// Literal value or runtime expression to use as the request body.
    pub request_body: JsonValue? = null,
    /// Description of the link (supports markdown syntax).
    pub description: []const u8 = "",
    /// Optional `Server` object to be used by the target operation.
    pub server: Server? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new empty `Link`.
    pub static fn new(): Link {
        return Link {};
    }

    /// Release all heap memory owned by this `Link`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parameters.deinit(alloc);
        if (_.server != null) _.server.?.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    /// Look up a link parameter by name.
    pub fn getParameter(name: []const u8): JsonValue? {
        for (p of _.parameters.items) {
            if (std.mem.eql(u8, p.name, name)) return p.value;
        }
        return null;
    }

    /// Write this `Link` into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeNonEmptyStringField(&first, "operationRef", _.operation_ref);
        try w.writeNonEmptyStringField(&first, "operationId", _.operation_id);
        if (_.parameters.items.len > 0) {
            try w.writeFieldKey(&first, "parameters");
            try w.beginObject();
            let pf = true;
            for (p of _.parameters.items) {
                try w.writeFieldKey(&pf, p.name);
                try w.writeJsonValue(p.value);
            }
            try w.endObject(!pf);
        }
        try w.writeOptJsonValueField(&first, "requestBody", _.request_body);
        try w.writeNonEmptyStringField(&first, "description", _.description);
        if (srv := _.server) {
            try w.writeFieldKey(&first, "server");
            try srv.writeJson(w);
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

/// Fluent builder for constructing `Link`.
pub struct LinkBuilder {
    pub inner: Link = .{},

    pub static fn new(): LinkBuilder {
        return LinkBuilder {};
    }

    pub fn operationRef(val: []const u8): LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        next.inner.operation_ref = val;
        return next;
    }

    pub fn operationId(val: []const u8): LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        next.inner.operation_id = val;
        return next;
    }

    pub fn parameter(alloc: std.mem.Allocator, name: []const u8, value: JsonValue): !LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.parameters.items.len) {
            if (std.mem.eql(u8, next.inner.parameters.items[i].name, name)) {
                next.inner.parameters.items[i].value = value;
                return next;
            }
            i += 1;
        }
        try next.inner.parameters.append(alloc, LinkParameterEntry { name: name, value: value });
        return next;
    }

    pub fn requestBody(val: JsonValue?): LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        next.inner.request_body = val;
        return next;
    }

    pub fn description(val: []const u8): LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn server(val: Server?): LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        next.inner.server = val;
        return next;
    }

    pub fn extensions(ext: Extensions?): LinkBuilder {
        let next = LinkBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Link {
        return _.inner;
    }

    pub fn toRefOr(): RefOrLink {
        return RefOrLink.fromLink(_.inner);
    }
}

/// Discriminant for `RefOrLink`.
pub enum RefOrLinkKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Link`.
pub struct RefOrLink {
    pub kind: RefOrLinkKind = RefOrLinkKind.T,
    pub ref_val: Ref = .{},
    pub link_val: Link = .{},

    pub static fn fromRef(r: Ref): RefOrLink {
        return RefOrLink { kind: RefOrLinkKind.Ref, ref_val: r };
    }

    pub static fn fromLink(l: Link): RefOrLink {
        return RefOrLink { kind: RefOrLinkKind.T, link_val: l };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.link_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.link_val.writeJson(w),
        }
    }
}
