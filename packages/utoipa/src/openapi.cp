// Implements OpenAPI Root Document (OpenApi, OpenApiBuilder) and Components (Components,
// ComponentsBuilder) types, merge/nest/nestWithPathComposer, and JSON serialization
// mirroring `crates.io/utoipa@6.0.0/src/openapi.rs` and `src/openapi/schema.rs`.

const std = @import("std");
import { Extensions, OpenApiVersion, JsonWriter, isValidJson } from "./extensions.cp";
import { ExternalDocs } from "./external_docs.cp";
import { Tag } from "./tag.cp";
import { Info } from "./info.cp";
import { Server } from "./server.cp";
import { SecurityRequirement, SecurityScheme } from "./security.cp";
import { Ref, RefOrSchema } from "./schema_types.cp";
import { writeRefOrSchemaJson } from "./schema_composed.cp";
import { RefOrExample } from "./example.cp";
import { RefOrHeader } from "./header.cp";
import { RefOrContent } from "./content.cp";
import { RefOrLink } from "./link.cp";
import { RefOrRequestBody } from "./request_body.cp";
import { RefOrResponse } from "./response.cp";
import { RefOrParameter, RefOrCallback, PathItem, Paths } from "./path.cp";

// ============================================================================
// RefOrSecurityScheme & Component Entry Types
// ============================================================================

/// Discriminant for `RefOrSecurityScheme`.
pub enum RefOrSecuritySchemeKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `SecurityScheme`.
pub struct RefOrSecurityScheme {
    pub kind: RefOrSecuritySchemeKind = RefOrSecuritySchemeKind.T,
    pub ref_val: Ref = .{},
    pub scheme_val: SecurityScheme = .{},

    pub static fn fromRef(r: Ref): RefOrSecurityScheme {
        return RefOrSecurityScheme { kind: RefOrSecuritySchemeKind.Ref, ref_val: r };
    }

    pub static fn fromScheme(s: SecurityScheme): RefOrSecurityScheme {
        return RefOrSecurityScheme { kind: RefOrSecuritySchemeKind.T, scheme_val: s };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.scheme_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.scheme_val.writeJson(w),
        }
    }
}

pub struct ComponentSchemaEntry {
    pub name: []const u8 = "",
    pub schema: RefOrSchema = .{},
}

pub struct ComponentResponseEntry {
    pub name: []const u8 = "",
    pub response: RefOrResponse = .{},
}

pub struct ComponentParameterEntry {
    pub name: []const u8 = "",
    pub parameter: RefOrParameter = .{},
}

pub struct ComponentExampleEntry {
    pub name: []const u8 = "",
    pub example: RefOrExample = .{},
}

pub struct ComponentRequestBodyEntry {
    pub name: []const u8 = "",
    pub request_body: RefOrRequestBody = .{},
}

pub struct ComponentHeaderEntry {
    pub name: []const u8 = "",
    pub header: RefOrHeader = .{},
}

pub struct ComponentLinkEntry {
    pub name: []const u8 = "",
    pub link: RefOrLink = .{},
}

pub struct ComponentCallbackEntry {
    pub name: []const u8 = "",
    pub callback: RefOrCallback = .{},
}

pub struct ComponentPathItemEntry {
    pub name: []const u8 = "",
    pub path_item: PathItem = .{},
}

pub struct ComponentMediaTypeEntry {
    pub name: []const u8 = "",
    pub media_type: RefOrContent = .{},
}

pub struct ComponentSecuritySchemeEntry {
    pub name: []const u8 = "",
    pub security_scheme: RefOrSecurityScheme = .{},
}

// ============================================================================
// Components & ComponentsBuilder
// ============================================================================

/// OpenAPI Components Object holding reusable schemas, responses, parameters, examples,
/// request bodies, headers, links, callbacks, path items, media types, and security schemes.
pub struct Components {
    pub schemas: std.ArrayListUnmanaged(ComponentSchemaEntry) = .empty,
    pub responses: std.ArrayListUnmanaged(ComponentResponseEntry) = .empty,
    pub parameters: std.ArrayListUnmanaged(ComponentParameterEntry) = .empty,
    pub examples: std.ArrayListUnmanaged(ComponentExampleEntry) = .empty,
    pub request_bodies: std.ArrayListUnmanaged(ComponentRequestBodyEntry) = .empty,
    pub headers: std.ArrayListUnmanaged(ComponentHeaderEntry) = .empty,
    pub links: std.ArrayListUnmanaged(ComponentLinkEntry) = .empty,
    pub callbacks: std.ArrayListUnmanaged(ComponentCallbackEntry) = .empty,
    pub path_items: std.ArrayListUnmanaged(ComponentPathItemEntry) = .empty,
    pub media_types: std.ArrayListUnmanaged(ComponentMediaTypeEntry) = .empty,
    pub security_schemes: std.ArrayListUnmanaged(ComponentSecuritySchemeEntry) = .empty,
    pub extensions: Extensions? = null,

    pub static fn new(): Components {
        return Components {};
    }

    pub fn hasSchema(name: []const u8): bool {
        for (e of _.schemas.items) {
            if (std.mem.eql(u8, e.name, name)) return true;
        }
        return false;
    }

    pub fn hasResponse(name: []const u8): bool {
        for (e of _.responses.items) {
            if (std.mem.eql(u8, e.name, name)) return true;
        }
        return false;
    }

    pub fn hasSecurityScheme(name: []const u8): bool {
        for (e of _.security_schemes.items) {
            if (std.mem.eql(u8, e.name, name)) return true;
        }
        return false;
    }

    pub fn addSchema(*_, alloc: std.mem.Allocator, name: []const u8, s: RefOrSchema): !void {
        let i: usize = 0;
        while (i < _.schemas.items.len) {
            if (std.mem.eql(u8, _.schemas.items[i].name, name)) {
                _.schemas.items[i].schema = s;
                return;
            }
            i += 1;
        }
        try _.schemas.append(alloc, ComponentSchemaEntry { name: name, schema: s });
    }

    pub fn addResponse(*_, alloc: std.mem.Allocator, name: []const u8, r: RefOrResponse): !void {
        let i: usize = 0;
        while (i < _.responses.items.len) {
            if (std.mem.eql(u8, _.responses.items[i].name, name)) {
                _.responses.items[i].response = r;
                return;
            }
            i += 1;
        }
        try _.responses.append(alloc, ComponentResponseEntry { name: name, response: r });
    }

    pub fn addSecurityScheme(*_, alloc: std.mem.Allocator, name: []const u8, s: RefOrSecurityScheme): !void {
        let i: usize = 0;
        while (i < _.security_schemes.items.len) {
            if (std.mem.eql(u8, _.security_schemes.items[i].name, name)) {
                _.security_schemes.items[i].security_scheme = s;
                return;
            }
            i += 1;
        }
        try _.security_schemes.append(alloc, ComponentSecuritySchemeEntry {
            name: name,
            security_scheme: s,
        });
    }

    pub fn addSecuritySchemesFromSlice(*_, alloc: std.mem.Allocator, items_slice: []const ComponentSecuritySchemeEntry): !void {
        for (item of items_slice) {
            try _.addSecurityScheme(alloc, item.name, item.security_scheme);
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.schemas.items.len) { _.schemas.items[i].schema.deinit(alloc); i += 1; }
        _.schemas.deinit(alloc);
        i = 0;
        while (i < _.responses.items.len) { _.responses.items[i].response.deinit(alloc); i += 1; }
        _.responses.deinit(alloc);
        i = 0;
        while (i < _.parameters.items.len) { _.parameters.items[i].parameter.deinit(alloc); i += 1; }
        _.parameters.deinit(alloc);
        i = 0;
        while (i < _.examples.items.len) { _.examples.items[i].example.deinit(alloc); i += 1; }
        _.examples.deinit(alloc);
        i = 0;
        while (i < _.request_bodies.items.len) { _.request_bodies.items[i].request_body.deinit(alloc); i += 1; }
        _.request_bodies.deinit(alloc);
        i = 0;
        while (i < _.headers.items.len) { _.headers.items[i].header.deinit(alloc); i += 1; }
        _.headers.deinit(alloc);
        i = 0;
        while (i < _.links.items.len) { _.links.items[i].link.deinit(alloc); i += 1; }
        _.links.deinit(alloc);
        i = 0;
        while (i < _.callbacks.items.len) { _.callbacks.items[i].callback.deinit(alloc); i += 1; }
        _.callbacks.deinit(alloc);
        i = 0;
        while (i < _.path_items.items.len) { _.path_items.items[i].path_item.deinit(alloc); i += 1; }
        _.path_items.deinit(alloc);
        i = 0;
        while (i < _.media_types.items.len) { _.media_types.items[i].media_type.deinit(alloc); i += 1; }
        _.media_types.deinit(alloc);
        i = 0;
        while (i < _.security_schemes.items.len) { _.security_schemes.items[i].security_scheme.deinit(alloc); i += 1; }
        _.security_schemes.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        if (_.schemas.items.len > 0) {
            try w.writeFieldKey(&first, "schemas");
            try w.beginObject();
            let f = true;
            for (e of _.schemas.items) { try w.writeFieldKey(&f, e.name); try writeRefOrSchemaJson(w, e.schema); }
            try w.endObject(!f);
        }
        if (_.responses.items.len > 0) {
            try w.writeFieldKey(&first, "responses");
            try w.beginObject();
            let f = true;
            for (e of _.responses.items) { try w.writeFieldKey(&f, e.name); try e.response.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.parameters.items.len > 0) {
            try w.writeFieldKey(&first, "parameters");
            try w.beginObject();
            let f = true;
            for (e of _.parameters.items) { try w.writeFieldKey(&f, e.name); try e.parameter.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.examples.items.len > 0) {
            try w.writeFieldKey(&first, "examples");
            try w.beginObject();
            let f = true;
            for (e of _.examples.items) { try w.writeFieldKey(&f, e.name); try e.example.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.request_bodies.items.len > 0) {
            try w.writeFieldKey(&first, "requestBodies");
            try w.beginObject();
            let f = true;
            for (e of _.request_bodies.items) { try w.writeFieldKey(&f, e.name); try e.request_body.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.headers.items.len > 0) {
            try w.writeFieldKey(&first, "headers");
            try w.beginObject();
            let f = true;
            for (e of _.headers.items) { try w.writeFieldKey(&f, e.name); try e.header.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.links.items.len > 0) {
            try w.writeFieldKey(&first, "links");
            try w.beginObject();
            let f = true;
            for (e of _.links.items) { try w.writeFieldKey(&f, e.name); try e.link.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.callbacks.items.len > 0) {
            try w.writeFieldKey(&first, "callbacks");
            try w.beginObject();
            let f = true;
            for (e of _.callbacks.items) { try w.writeFieldKey(&f, e.name); try e.callback.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.path_items.items.len > 0) {
            try w.writeFieldKey(&first, "pathItems");
            try w.beginObject();
            let f = true;
            for (e of _.path_items.items) { try w.writeFieldKey(&f, e.name); try e.path_item.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.media_types.items.len > 0) {
            try w.writeFieldKey(&first, "mediaTypes");
            try w.beginObject();
            let f = true;
            for (e of _.media_types.items) { try w.writeFieldKey(&f, e.name); try e.media_type.writeJson(w); }
            try w.endObject(!f);
        }
        if (_.security_schemes.items.len > 0) {
            try w.writeFieldKey(&first, "securitySchemes");
            try w.beginObject();
            let f = true;
            for (e of _.security_schemes.items) { try w.writeFieldKey(&f, e.name); try e.security_scheme.writeJson(w); }
            try w.endObject(!f);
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

/// Fluent builder for constructing `Components`.
pub struct ComponentsBuilder {
    pub inner: Components = .{},

    pub static fn new(): ComponentsBuilder {
        return ComponentsBuilder {};
    }

    pub fn schema(alloc: std.mem.Allocator, name: []const u8, s: RefOrSchema): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        try next.inner.addSchema(alloc, name, s);
        return next;
    }

    pub fn response(alloc: std.mem.Allocator, name: []const u8, r: RefOrResponse): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        try next.inner.addResponse(alloc, name, r);
        return next;
    }

    pub fn parameter(alloc: std.mem.Allocator, name: []const u8, p: RefOrParameter): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.parameters.items.len) {
            if (std.mem.eql(u8, next.inner.parameters.items[i].name, name)) {
                next.inner.parameters.items[i].parameter = p;
                return next;
            }
            i += 1;
        }
        try next.inner.parameters.append(alloc, ComponentParameterEntry { name: name, parameter: p });
        return next;
    }

    pub fn example(alloc: std.mem.Allocator, name: []const u8, ex: RefOrExample): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.examples.items.len) {
            if (std.mem.eql(u8, next.inner.examples.items[i].name, name)) {
                next.inner.examples.items[i].example = ex;
                return next;
            }
            i += 1;
        }
        try next.inner.examples.append(alloc, ComponentExampleEntry { name: name, example: ex });
        return next;
    }

    pub fn requestBody(alloc: std.mem.Allocator, name: []const u8, rb: RefOrRequestBody): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.request_bodies.items.len) {
            if (std.mem.eql(u8, next.inner.request_bodies.items[i].name, name)) {
                next.inner.request_bodies.items[i].request_body = rb;
                return next;
            }
            i += 1;
        }
        try next.inner.request_bodies.append(alloc, ComponentRequestBodyEntry { name: name, request_body: rb });
        return next;
    }

    pub fn header(alloc: std.mem.Allocator, name: []const u8, h: RefOrHeader): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.headers.items.len) {
            if (std.mem.eql(u8, next.inner.headers.items[i].name, name)) {
                next.inner.headers.items[i].header = h;
                return next;
            }
            i += 1;
        }
        try next.inner.headers.append(alloc, ComponentHeaderEntry { name: name, header: h });
        return next;
    }

    pub fn link(alloc: std.mem.Allocator, name: []const u8, l: RefOrLink): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.links.items.len) {
            if (std.mem.eql(u8, next.inner.links.items[i].name, name)) {
                next.inner.links.items[i].link = l;
                return next;
            }
            i += 1;
        }
        try next.inner.links.append(alloc, ComponentLinkEntry { name: name, link: l });
        return next;
    }

    pub fn callback(alloc: std.mem.Allocator, name: []const u8, cb: RefOrCallback): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.callbacks.items.len) {
            if (std.mem.eql(u8, next.inner.callbacks.items[i].name, name)) {
                next.inner.callbacks.items[i].callback = cb;
                return next;
            }
            i += 1;
        }
        try next.inner.callbacks.append(alloc, ComponentCallbackEntry { name: name, callback: cb });
        return next;
    }

    pub fn pathItem(alloc: std.mem.Allocator, name: []const u8, pi: PathItem): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.path_items.items.len) {
            if (std.mem.eql(u8, next.inner.path_items.items[i].name, name)) {
                next.inner.path_items.items[i].path_item = pi;
                return next;
            }
            i += 1;
        }
        try next.inner.path_items.append(alloc, ComponentPathItemEntry { name: name, path_item: pi });
        return next;
    }

    pub fn mediaType(alloc: std.mem.Allocator, name: []const u8, mt: RefOrContent): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.media_types.items.len) {
            if (std.mem.eql(u8, next.inner.media_types.items[i].name, name)) {
                next.inner.media_types.items[i].media_type = mt;
                return next;
            }
            i += 1;
        }
        try next.inner.media_types.append(alloc, ComponentMediaTypeEntry { name: name, media_type: mt });
        return next;
    }

    pub fn securityScheme(alloc: std.mem.Allocator, name: []const u8, s: RefOrSecurityScheme): !ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        try next.inner.addSecurityScheme(alloc, name, s);
        return next;
    }

    pub fn extensions(ext: Extensions?): ComponentsBuilder {
        let next = ComponentsBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Components {
        return _.inner;
    }
}

// ============================================================================
// OpenApi & OpenApiBuilder
// ============================================================================

/// Root object of an OpenAPI 3.1 / 3.2 document.
pub struct OpenApi {
    /// OpenAPI document version (defaults to `OpenApiVersion.Version31` -> `"3.1.0"`).
    pub openapi: OpenApiVersion = OpenApiVersion.Version31,
    /// Metadata about the API.
    pub info: Info = .{},
    /// Optional list of target servers.
    pub servers: std.ArrayListUnmanaged(Server) = .empty,
    pub has_servers: bool = false,
    /// Available paths and operations for the API.
    pub paths: Paths = .{},
    /// Optional webhooks initiated by the API provider.
    pub webhooks: Paths? = null,
    /// Optional reusable components (schemas, responses, security schemes, etc.).
    pub components: Components? = null,
    /// Optional global security requirements.
    pub security: std.ArrayListUnmanaged(SecurityRequirement) = .empty,
    pub has_security: bool = false,
    /// Optional list of tags used by the specification.
    pub tags: std.ArrayListUnmanaged(Tag) = .empty,
    pub has_tags: bool = false,
    /// Optional global external documentation reference.
    pub external_docs: ExternalDocs? = null,
    /// Optional default JSON Schema dialect (`jsonSchemaDialect`).
    pub json_schema_dialect: ([]const u8)? = null,
    /// Optional `$schema` override.
    pub schema: []const u8 = "",
    /// Optional `$self` base URI identifying this document (OpenAPI 3.2).
    pub self_uri: ([]const u8)? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `OpenApi` document with `Info` and `Paths`.
    pub static fn new(info: Info, paths: Paths): OpenApi {
        return OpenApi {
            openapi: OpenApiVersion.Version31,
            info: info,
            paths: paths,
        };
    }

    /// Release all heap memory owned by this `OpenApi` document.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.info.deinit(alloc);
        let i: usize = 0;
        while (i < _.servers.items.len) { _.servers.items[i].deinit(alloc); i += 1; }
        _.servers.deinit(alloc);
        _.paths.deinit(alloc);
        if (_.webhooks != null) _.webhooks.?.deinit(alloc);
        if (_.components != null) _.components.?.deinit(alloc);
        i = 0;
        while (i < _.security.items.len) { _.security.items[i].deinit(alloc); i += 1; }
        _.security.deinit(alloc);
        i = 0;
        while (i < _.tags.items.len) { _.tags.items[i].deinit(alloc); i += 1; }
        _.tags.deinit(alloc);
        if (_.external_docs != null) _.external_docs.?.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    /// Merge `other` `OpenApi` into `self` (deduplicating servers, paths, components,
    /// security requirements, and tags). `info`, `openapi`, `external_docs`, and `schema`
    /// are preserved from `self`.
    pub fn merge(*_, alloc: std.mem.Allocator, other: OpenApi): !void {
        if (other.has_servers) {
            _.has_servers = true;
            for (srv of other.servers.items) {
                let exists = false;
                for (cur of _.servers.items) {
                    if (cur.eql(srv)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    try _.servers.append(alloc, srv);
                }
            }
        }

        if (!other.paths.isEmpty()) {
            try _.paths.merge(alloc, other.paths);
        }

        if (other_comp := other.components) {
            if (_.components == null) {
                _.components = Components.new();
            }
            for (e of other_comp.schemas.items) {
                if (!_.components.?.hasSchema(e.name)) {
                    try _.components.?.schemas.append(alloc, e);
                }
            }
            for (e of other_comp.responses.items) {
                if (!_.components.?.hasResponse(e.name)) {
                    try _.components.?.responses.append(alloc, e);
                }
            }
            for (e of other_comp.security_schemes.items) {
                if (!_.components.?.hasSecurityScheme(e.name)) {
                    try _.components.?.security_schemes.append(alloc, e);
                }
            }
        }

        if (other.has_security) {
            _.has_security = true;
            for (req of other.security.items) {
                let exists = false;
                for (cur of _.security.items) {
                    if (cur.eql(req)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    try _.security.append(alloc, req);
                }
            }
        }

        if (other.has_tags) {
            _.has_tags = true;
            for (t of other.tags.items) {
                let exists = false;
                for (cur of _.tags.items) {
                    if (cur.eql(t)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    try _.tags.append(alloc, t);
                }
            }
        }
    }

    /// Chainable merge returning the combined `OpenApi`.
    pub fn mergeFrom(alloc: std.mem.Allocator, other: OpenApi): !OpenApi {
        let next = OpenApi {
            openapi: _.openapi,
            info: _.info,
            servers: _.servers,
            has_servers: _.has_servers,
            paths: _.paths,
            webhooks: _.webhooks,
            components: _.components,
            security: _.security,
            has_security: _.has_security,
            tags: _.tags,
            has_tags: _.has_tags,
            external_docs: _.external_docs,
            json_schema_dialect: _.json_schema_dialect,
            schema: _.schema,
            self_uri: _.self_uri,
            extensions: _.extensions,
        };
        try next.merge(alloc, other);
        return next;
    }

    /// Nest `other` `OpenApi` under `base_path`, prepending `base_path` to every path in `other`
    /// and merging the rest of `other` into `self`.
    pub fn nest(alloc: std.mem.Allocator, base_path: []const u8, other: OpenApi): !OpenApi {
        let next = OpenApi {
            openapi: _.openapi,
            info: _.info,
            servers: _.servers,
            has_servers: _.has_servers,
            paths: _.paths,
            webhooks: _.webhooks,
            components: _.components,
            security: _.security,
            has_security: _.has_security,
            tags: _.tags,
            has_tags: _.has_tags,
            external_docs: _.external_docs,
            json_schema_dialect: _.json_schema_dialect,
            schema: _.schema,
            self_uri: _.self_uri,
            extensions: _.extensions,
        };
        for (e of other.paths.paths.items) {
            const parts: [2][]const u8 = [ base_path, e.path ];
            const combined = try std.mem.concat(alloc, u8, parts[0..]);
            try next.paths.addPathItem(alloc, combined, true, e.item);
        }
        const rest = OpenApi {
            openapi: other.openapi,
            info: other.info,
            servers: other.servers,
            has_servers: other.has_servers,
            paths: Paths.new(),
            webhooks: other.webhooks,
            components: other.components,
            security: other.security,
            has_security: other.has_security,
            tags: other.tags,
            has_tags: other.has_tags,
            external_docs: other.external_docs,
            json_schema_dialect: other.json_schema_dialect,
            schema: other.schema,
            self_uri: other.self_uri,
            extensions: other.extensions,
        };
        try next.merge(alloc, rest);
        return next;
    }

    /// Nest `other` `OpenApi` using a custom path composer function `fn(alloc, base, path) ![]u8`.
    pub fn nestWithPathComposer(
        alloc: std.mem.Allocator,
        base_path: []const u8,
        other: OpenApi,
        composer: *const fn (std.mem.Allocator, []const u8, []const u8) anyerror![]u8,
    ): !OpenApi {
        let next = OpenApi {
            openapi: _.openapi,
            info: _.info,
            servers: _.servers,
            has_servers: _.has_servers,
            paths: _.paths,
            webhooks: _.webhooks,
            components: _.components,
            security: _.security,
            has_security: _.has_security,
            tags: _.tags,
            has_tags: _.has_tags,
            external_docs: _.external_docs,
            json_schema_dialect: _.json_schema_dialect,
            schema: _.schema,
            self_uri: _.self_uri,
            extensions: _.extensions,
        };
        for (e of other.paths.paths.items) {
            const combined = try composer(alloc, base_path, e.path);
            try next.paths.addPathItem(alloc, combined, true, e.item);
        }
        const rest = OpenApi {
            openapi: other.openapi,
            info: other.info,
            servers: other.servers,
            has_servers: other.has_servers,
            paths: Paths.new(),
            webhooks: other.webhooks,
            components: other.components,
            security: other.security,
            has_security: other.has_security,
            tags: other.tags,
            has_tags: other.has_tags,
            external_docs: other.external_docs,
            json_schema_dialect: other.json_schema_dialect,
            schema: other.schema,
            self_uri: other.self_uri,
            extensions: other.extensions,
        };
        try next.merge(alloc, rest);
        return next;
    }

    /// Write this `OpenApi` document into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "openapi");
        try w.writeString(_.openapi.asStr());
        try w.writeFieldKey(&first, "info");
        try _.info.writeJson(w);
        if (_.has_servers) {
            try w.writeFieldKey(&first, "servers");
            try w.beginArray();
            let sf = true;
            for (srv of _.servers.items) {
                try w.writeArraySep(&sf);
                try srv.writeJson(w);
            }
            try w.endArray(!sf);
        }
        try w.writeFieldKey(&first, "paths");
        try _.paths.writeJson(w);
        if (wh := _.webhooks) {
            try w.writeFieldKey(&first, "webhooks");
            try wh.writeJson(w);
        }
        if (comp := _.components) {
            try w.writeFieldKey(&first, "components");
            try comp.writeJson(w);
        }
        if (_.has_security) {
            try w.writeFieldKey(&first, "security");
            try w.beginArray();
            let secf = true;
            for (sec of _.security.items) {
                try w.writeArraySep(&secf);
                try sec.writeJson(w);
            }
            try w.endArray(!secf);
        }
        if (_.has_tags) {
            try w.writeFieldKey(&first, "tags");
            try w.beginArray();
            let tf = true;
            for (t of _.tags.items) {
                try w.writeArraySep(&tf);
                try t.writeJson(w);
            }
            try w.endArray(!tf);
        }
        if (ed := _.external_docs) {
            try w.writeFieldKey(&first, "externalDocs");
            try ed.writeJson(w);
        }
        try w.writeOptStringField(&first, "jsonSchemaDialect", _.json_schema_dialect);
        try w.writeNonEmptyStringField(&first, "$schema", _.schema);
        try w.writeOptStringField(&first, "$self", _.self_uri);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    /// Serialize this `OpenApi` document to a compact JSON string.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize this `OpenApi` document to a pretty-printed JSON string.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize and validate the generated JSON against strict RFC 8259 rules.
    pub fn validateJson(alloc: std.mem.Allocator): !bool {
        const json = try _.toJson(alloc);
        defer { unsafe { alloc.free(json); } }
        return isValidJson(json);
    }
}

/// Fluent builder for constructing an `OpenApi` root document.
pub struct OpenApiBuilder {
    pub inner: OpenApi = .{},

    pub static fn new(): OpenApiBuilder {
        return OpenApiBuilder {};
    }

    pub fn openapi(ver: OpenApiVersion): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.openapi = ver;
        return next;
    }

    pub fn info(val: Info): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.info = val;
        return next;
    }

    pub fn server(alloc: std.mem.Allocator, srv: Server): !OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.has_servers = true;
        try next.inner.servers.append(alloc, srv);
        return next;
    }

    pub fn servers(alloc: std.mem.Allocator, items_slice: ([]const Server)?): !OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.servers.clearRetainingCapacity();
        if (srvs := items_slice) {
            next.inner.has_servers = true;
            for (s of srvs) try next.inner.servers.append(alloc, s);
        } else {
            next.inner.has_servers = false;
        }
        return next;
    }

    pub fn paths(p: Paths): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.paths = p;
        return next;
    }

    pub fn webhooks(wh: Paths?): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.webhooks = wh;
        return next;
    }

    pub fn components(comp: Components?): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.components = comp;
        return next;
    }

    pub fn security(alloc: std.mem.Allocator, req: SecurityRequirement): !OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.has_security = true;
        try next.inner.security.append(alloc, req);
        return next;
    }

    pub fn tag(alloc: std.mem.Allocator, t: Tag): !OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.has_tags = true;
        try next.inner.tags.append(alloc, t);
        return next;
    }

    pub fn tags(alloc: std.mem.Allocator, items_slice: ([]const Tag)?): !OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.tags.clearRetainingCapacity();
        if (ts := items_slice) {
            next.inner.has_tags = true;
            for (t of ts) try next.inner.tags.append(alloc, t);
        } else {
            next.inner.has_tags = false;
        }
        return next;
    }

    pub fn externalDocs(ed: ExternalDocs?): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.external_docs = ed;
        return next;
    }

    pub fn jsonSchemaDialect(val: ([]const u8)?): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.json_schema_dialect = val;
        return next;
    }

    pub fn schema(val: []const u8): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.schema = val;
        return next;
    }

    pub fn selfUri(val: ([]const u8)?): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.self_uri = val;
        return next;
    }

    pub fn extensions(ext: Extensions?): OpenApiBuilder {
        let next = OpenApiBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): OpenApi {
        return _.inner;
    }
}
