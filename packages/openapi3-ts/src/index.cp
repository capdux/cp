// Source: npm/openapi3-ts@4.6.2 (https://github.com/metadevpro/openapi3-ts, MIT) | Upstream LOC: 485 -> CP LOC: 508 (104.7%)
const std = @import("std");
import { startsWith, strEq } from "cap:ascii";

pub err OpenApiError { InvalidExtension, InvalidOpenApiVersion, OutOfMemory }
pub enum OasVersion { v30, v31, v32 }
pub struct Entry { pub key: []const u8, pub value: []const u8 }

pub struct SpecificationExtension {
    pub entries: std.ArrayList(Entry) = .empty,

    pub static fn init(): SpecificationExtension { return SpecificationExtension{}; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.entries.deinit(allocator); }
    pub static fn isValidExtension(name: []const u8): bool { return startsWith(name, "x-"); }

    pub fn getExtension(name: []const u8): !([]const u8)? {
        if (!SpecificationExtension.isValidExtension(name)) return error.InvalidExtension;
        for (item of _.entries.items) {
            if (strEq(item.key, name)) return item.value;
        }
        return null;
    }

    pub fn addExtension(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        if (!SpecificationExtension.isValidExtension(name)) return error.InvalidExtension;
        for (*item of _.entries.items) {
            if (strEq(item.key, name)) {
                item.value = value;
                return;
            }
        }
        try _.entries.append(allocator, Entry{ key: name, value: value });
    }

    pub fn listExtensions(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        for (item of _.entries.items) {
            if (SpecificationExtension.isValidExtension(item.key)) try out.append(allocator, item.key);
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub fn getExtension(ext: SpecificationExtension, name: []const u8): ([]const u8)? {
    if (!SpecificationExtension.isValidExtension(name)) return null;
    for (item of ext.entries.items) {
        if (strEq(item.key, name)) return item.value;
    }
    return null;
}

pub fn addExtension(ext: *SpecificationExtension, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
    if (!SpecificationExtension.isValidExtension(name)) return;
    try ext.addExtension(allocator, name, value);
}

pub struct ServerVariable {
    pub default_value: []const u8,
    pub enum_values: []const []const u8 = &.{},
    pub description: ([]const u8)? = null,

    pub static fn init(default_value: []const u8, enum_values: []const []const u8, description: ([]const u8)?): ServerVariable {
        return ServerVariable{ default_value: default_value, enum_values: enum_values, description: description };
    }
}

pub struct ServerVariableEntry { pub name: []const u8, pub variable: ServerVariable }

pub struct Server {
    pub url: []const u8,
    pub description: ([]const u8)? = null,
    pub variables: std.ArrayList(ServerVariableEntry) = .empty,

    pub static fn init(url: []const u8, description: ([]const u8)?): Server {
        return Server{ url: url, description: description };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) { _.variables.deinit(allocator); }

    pub fn addVariable(*_, allocator: std.mem.Allocator, name: []const u8, variable: ServerVariable): !void {
        for (*item of _.variables.items) {
            if (strEq(item.name, name)) {
                item.variable = variable;
                return;
            }
        }
        try _.variables.append(allocator, ServerVariableEntry{ name: name, variable: variable });
    }
}

pub struct ContactObject {
    pub name: ([]const u8)? = null,
    pub url: ([]const u8)? = null,
    pub email: ([]const u8)? = null,
}

pub struct LicenseObject {
    pub name: []const u8,
    pub identifier: ([]const u8)? = null,
    pub url: ([]const u8)? = null,
}

pub struct InfoObject {
    pub title: []const u8 = "app",
    pub summary: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub terms_of_service: ([]const u8)? = null,
    pub contact: ContactObject? = null,
    pub license: LicenseObject? = null,
    pub version: []const u8 = "version",
}

pub struct ExternalDocumentationObject {
    pub description: ([]const u8)? = null,
    pub url: []const u8,
}

pub struct TagObject {
    pub name: []const u8,
    pub description: ([]const u8)? = null,
    pub external_docs: ExternalDocumentationObject? = null,
}

pub struct SchemaOrRef {
    pub ref: ([]const u8)? = null,
    pub schema_type: ([]const u8)? = null,
    pub format: ([]const u8)? = null,
    pub title: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub raw_json: ([]const u8)? = null,
}

pub fn isReferenceObject(obj: SchemaOrRef): bool { return obj.ref != null; }
pub fn isSchemaObject(obj: SchemaOrRef): bool { return obj.ref == null; }

pub struct PathItemObject {
    pub ref: ([]const u8)? = null,
    pub summary: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub get_json: ([]const u8)? = null,
    pub put_json: ([]const u8)? = null,
    pub post_json: ([]const u8)? = null,
    pub delete_json: ([]const u8)? = null,
    pub options_json: ([]const u8)? = null,
    pub head_json: ([]const u8)? = null,
    pub patch_json: ([]const u8)? = null,
    pub trace_json: ([]const u8)? = null,
    pub query_json: ([]const u8)? = null,
}

pub struct PathEntry { pub path: []const u8, pub item: PathItemObject }

pub struct ComponentsObject {
    pub schemas: std.ArrayList(Entry) = .empty,
    pub responses: std.ArrayList(Entry) = .empty,
    pub parameters: std.ArrayList(Entry) = .empty,
    pub examples: std.ArrayList(Entry) = .empty,
    pub request_bodies: std.ArrayList(Entry) = .empty,
    pub headers: std.ArrayList(Entry) = .empty,
    pub security_schemes: std.ArrayList(Entry) = .empty,
    pub links: std.ArrayList(Entry) = .empty,
    pub callbacks: std.ArrayList(Entry) = .empty,
    pub path_items: std.ArrayList(Entry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.schemas.deinit(allocator);
        _.responses.deinit(allocator);
        _.parameters.deinit(allocator);
        _.examples.deinit(allocator);
        _.request_bodies.deinit(allocator);
        _.headers.deinit(allocator);
        _.security_schemes.deinit(allocator);
        _.links.deinit(allocator);
        _.callbacks.deinit(allocator);
        _.path_items.deinit(allocator);
    }
}

pub struct OpenAPIObject {
    pub openapi: []const u8 = "3.0.0",
    pub info: InfoObject = InfoObject{},
    pub json_schema_dialect: ([]const u8)? = null,
    pub servers: std.ArrayList(Server) = .empty,
    pub paths: std.ArrayList(PathEntry) = .empty,
    pub webhooks: std.ArrayList(PathEntry) = .empty,
    pub components: ComponentsObject = ComponentsObject{},
    pub tags: std.ArrayList(TagObject) = .empty,
    pub external_docs: ExternalDocumentationObject? = null,
    pub extensions: SpecificationExtension = SpecificationExtension{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*s of _.servers.items) s.deinit(allocator);
        _.servers.deinit(allocator);
        _.paths.deinit(allocator);
        _.webhooks.deinit(allocator);
        _.components.deinit(allocator);
        _.tags.deinit(allocator);
        _.extensions.deinit(allocator);
    }
}

pub fn getPath(paths: []const PathEntry, path: []const u8): PathItemObject? {
    if (SpecificationExtension.isValidExtension(path)) return null;
    for (entry of paths) {
        if (strEq(entry.path, path)) return entry.item;
    }
    return null;
}

fn upsertEntry(list: *std.ArrayList(Entry), allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
    for (*item of list.items) {
        if (strEq(item.key, key)) {
            item.value = value;
            return;
        }
    }
    try list.append(allocator, Entry{ key: key, value: value });
}

fn mergePathItem(dst: *PathItemObject, src: PathItemObject) {
    if (src.ref != null) dst.ref = src.ref;
    if (src.summary != null) dst.summary = src.summary;
    if (src.description != null) dst.description = src.description;
    if (src.get_json != null) dst.get_json = src.get_json;
    if (src.put_json != null) dst.put_json = src.put_json;
    if (src.post_json != null) dst.post_json = src.post_json;
    if (src.delete_json != null) dst.delete_json = src.delete_json;
    if (src.options_json != null) dst.options_json = src.options_json;
    if (src.head_json != null) dst.head_json = src.head_json;
    if (src.patch_json != null) dst.patch_json = src.patch_json;
    if (src.trace_json != null) dst.trace_json = src.trace_json;
    if (src.query_json != null) dst.query_json = src.query_json;
}

fn appendJsonEscaped(out: *std.ArrayList(u8), allocator: std.mem.Allocator, s: []const u8): !void {
    try out.append(allocator, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, c),
        }
    }
    try out.append(allocator, '"');
}

fn appendJsonEntryMap(out: *std.ArrayList(u8), allocator: std.mem.Allocator, entries: []const Entry): !void {
    try out.append(allocator, '{');
    let idx: usize = 0;
    for (item of entries) {
        if (idx > 0) try out.append(allocator, ',');
        idx += 1;
        try appendJsonEscaped(out, allocator, item.key);
        try out.append(allocator, ':');
        if (item.value.len > 0 && (item.value[0] == '{' || item.value[0] == '[' || item.value[0] == '"')) {
            try out.appendSlice(allocator, item.value);
        } else {
            try appendJsonEscaped(out, allocator, item.value);
        }
    }
    try out.append(allocator, '}');
}

fn appendOptField(out: *std.ArrayList(u8), allocator: std.mem.Allocator, first: *bool, key: []const u8, val: ([]const u8)?, raw: bool): !void {
    const v = val orelse return;
    if (!first.*) try out.append(allocator, ',');
    try appendJsonEscaped(out, allocator, key);
    try out.append(allocator, ':');
    if (raw) try out.appendSlice(allocator, v) else try appendJsonEscaped(out, allocator, v);
    first.* = false;
}

fn appendPathItemJson(out: *std.ArrayList(u8), allocator: std.mem.Allocator, item: PathItemObject): !void {
    try out.append(allocator, '{');
    let first = true;
    try appendOptField(out, allocator, *first, "$ref", item.ref, false);
    try appendOptField(out, allocator, *first, "summary", item.summary, false);
    try appendOptField(out, allocator, *first, "description", item.description, false);
    try appendOptField(out, allocator, *first, "get", item.get_json, true);
    try appendOptField(out, allocator, *first, "post", item.post_json, true);
    try appendOptField(out, allocator, *first, "put", item.put_json, true);
    try appendOptField(out, allocator, *first, "delete", item.delete_json, true);
    try appendOptField(out, allocator, *first, "patch", item.patch_json, true);
    try appendOptField(out, allocator, *first, "options", item.options_json, true);
    try appendOptField(out, allocator, *first, "head", item.head_json, true);
    try appendOptField(out, allocator, *first, "trace", item.trace_json, true);
    try appendOptField(out, allocator, *first, "query", item.query_json, true);
    try out.append(allocator, '}');
}

pub struct OpenApiBuilder {
    pub root_doc: OpenAPIObject = OpenAPIObject{},

    pub static fn create(version: OasVersion): OpenApiBuilder {
        const ver_str: []const u8 = switch (version) {
            .v30 => "3.0.0",
            .v31 => "3.1.0",
            .v32 => "3.2.0",
        };
        return OpenApiBuilder{ root_doc: OpenAPIObject{ openapi: ver_str } };
    }

    pub static fn create30(): OpenApiBuilder { return OpenApiBuilder.create(.v30); }
    pub static fn create31(): OpenApiBuilder { return OpenApiBuilder.create(.v31); }
    pub static fn create32(): OpenApiBuilder { return OpenApiBuilder.create(.v32); }

    pub fn deinit(*_, allocator: std.mem.Allocator) { _.root_doc.deinit(allocator); }
    pub fn getSpec(): OpenAPIObject { return _.root_doc; }

    pub static fn isValidOpenApiVersion(v: []const u8): bool {
        if (v.len < 5) return false;
        let parts: usize = 0;
        let major: u32 = 0;
        let seg_len: usize = 0;
        for (c of v) {
            if (c == '.') {
                if (seg_len == 0) return false;
                parts += 1;
                seg_len = 0;
                continue;
            }
            if (c < '0' || c > '9') return false;
            if (parts == 0) major = major * 10 + (c - '0');
            seg_len += 1;
        }
        return parts == 2 && seg_len > 0 && major >= 3;
    }

    pub fn addOpenApiVersion(*_, open_api_version: []const u8): !*OpenApiBuilder {
        if (!OpenApiBuilder.isValidOpenApiVersion(open_api_version)) return error.InvalidOpenApiVersion;
        _.root_doc.openapi = open_api_version;
        return _;
    }

    pub fn addInfo(*_, info: InfoObject): *OpenApiBuilder { _.root_doc.info = info; return _; }
    pub fn addContact(*_, contact: ContactObject): *OpenApiBuilder { _.root_doc.info.contact = contact; return _; }
    pub fn addLicense(*_, license: LicenseObject): *OpenApiBuilder { _.root_doc.info.license = license; return _; }
    pub fn addTitle(*_, title: []const u8): *OpenApiBuilder { _.root_doc.info.title = title; return _; }
    pub fn addDescription(*_, description: []const u8): *OpenApiBuilder { _.root_doc.info.description = description; return _; }
    pub fn addTermsOfService(*_, tos: []const u8): *OpenApiBuilder { _.root_doc.info.terms_of_service = tos; return _; }
    pub fn addVersion(*_, version: []const u8): *OpenApiBuilder { _.root_doc.info.version = version; return _; }
    pub fn addExternalDocs(*_, ext_docs: ExternalDocumentationObject): *OpenApiBuilder { _.root_doc.external_docs = ext_docs; return _; }

    pub fn addPath(*_, allocator: std.mem.Allocator, path: []const u8, path_item: PathItemObject): !*OpenApiBuilder {
        for (*entry of _.root_doc.paths.items) {
            if (strEq(entry.path, path)) {
                mergePathItem(*entry.item, path_item);
                return _;
            }
        }
        try _.root_doc.paths.append(allocator, PathEntry{ path: path, item: path_item });
        return _;
    }

    pub fn addWebhook(*_, allocator: std.mem.Allocator, name: []const u8, path_item: PathItemObject): !*OpenApiBuilder {
        for (*entry of _.root_doc.webhooks.items) {
            if (strEq(entry.path, name)) {
                mergePathItem(*entry.item, path_item);
                return _;
            }
        }
        try _.root_doc.webhooks.append(allocator, PathEntry{ path: name, item: path_item });
        return _;
    }

    pub fn addSchema(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.schemas, allocator, name, v); return _; }
    pub fn addResponse(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.responses, allocator, name, v); return _; }
    pub fn addParameter(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.parameters, allocator, name, v); return _; }
    pub fn addExample(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.examples, allocator, name, v); return _; }
    pub fn addRequestBody(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.request_bodies, allocator, name, v); return _; }
    pub fn addHeader(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.headers, allocator, name, v); return _; }
    pub fn addSecurityScheme(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.security_schemes, allocator, name, v); return _; }
    pub fn addLink(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.links, allocator, name, v); return _; }
    pub fn addCallback(*_, allocator: std.mem.Allocator, name: []const u8, v: []const u8): !*OpenApiBuilder { try upsertEntry(*_.root_doc.components.callbacks, allocator, name, v); return _; }
    pub fn addServer(*_, allocator: std.mem.Allocator, server: Server): !*OpenApiBuilder { try _.root_doc.servers.append(allocator, server); return _; }
    pub fn addTag(*_, allocator: std.mem.Allocator, tag: TagObject): !*OpenApiBuilder { try _.root_doc.tags.append(allocator, tag); return _; }

    pub fn getSpecAsJson(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "{\"openapi\":");
        try appendJsonEscaped(*out, allocator, _.root_doc.openapi);
        try out.appendSlice(allocator, ",\"info\":{\"title\":");
        try appendJsonEscaped(*out, allocator, _.root_doc.info.title);
        try out.appendSlice(allocator, ",\"version\":");
        try appendJsonEscaped(*out, allocator, _.root_doc.info.version);
        if (d := _.root_doc.info.description) { try out.appendSlice(allocator, ",\"description\":"); try appendJsonEscaped(*out, allocator, d); }
        if (t := _.root_doc.info.terms_of_service) { try out.appendSlice(allocator, ",\"termsOfService\":"); try appendJsonEscaped(*out, allocator, t); }
        if (c := _.root_doc.info.contact) {
            try out.appendSlice(allocator, ",\"contact\":{");
            let cf = true;
            try appendOptField(*out, allocator, *cf, "name", c.name, false);
            try appendOptField(*out, allocator, *cf, "url", c.url, false);
            try appendOptField(*out, allocator, *cf, "email", c.email, false);
            try out.append(allocator, '}');
        }
        if (lic := _.root_doc.info.license) {
            try out.appendSlice(allocator, ",\"license\":{\"name\":");
            try appendJsonEscaped(*out, allocator, lic.name);
            if (lu := lic.url) { try out.appendSlice(allocator, ",\"url\":"); try appendJsonEscaped(*out, allocator, lu); }
            try out.append(allocator, '}');
        }
        try out.appendSlice(allocator, "},\"paths\":{");
        let p_idx: usize = 0;
        for (p of _.root_doc.paths.items) {
            if (p_idx > 0) try out.append(allocator, ',');
            p_idx += 1;
            try appendJsonEscaped(*out, allocator, p.path);
            try out.append(allocator, ':');
            try appendPathItemJson(*out, allocator, p.item);
        }
        try out.appendSlice(allocator, "},\"components\":{\"schemas\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.schemas.items);
        try out.appendSlice(allocator, ",\"responses\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.responses.items);
        try out.appendSlice(allocator, ",\"parameters\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.parameters.items);
        try out.appendSlice(allocator, ",\"examples\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.examples.items);
        try out.appendSlice(allocator, ",\"requestBodies\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.request_bodies.items);
        try out.appendSlice(allocator, ",\"headers\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.headers.items);
        try out.appendSlice(allocator, ",\"securitySchemes\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.security_schemes.items);
        try out.appendSlice(allocator, ",\"links\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.links.items);
        try out.appendSlice(allocator, ",\"callbacks\":");
        try appendJsonEntryMap(*out, allocator, _.root_doc.components.callbacks.items);
        try out.appendSlice(allocator, "},\"tags\":[");
        let t_idx: usize = 0;
        for (tag of _.root_doc.tags.items) {
            if (t_idx > 0) try out.append(allocator, ',');
            t_idx += 1;
            try out.appendSlice(allocator, "{\"name\":");
            try appendJsonEscaped(*out, allocator, tag.name);
            if (td := tag.description) { try out.appendSlice(allocator, ",\"description\":"); try appendJsonEscaped(*out, allocator, td); }
            try out.append(allocator, '}');
        }
        try out.appendSlice(allocator, "],\"servers\":[");
        let s_idx: usize = 0;
        for (srv of _.root_doc.servers.items) {
            if (s_idx > 0) try out.append(allocator, ',');
            s_idx += 1;
            try out.appendSlice(allocator, "{\"url\":");
            try appendJsonEscaped(*out, allocator, srv.url);
            if (sd := srv.description) { try out.appendSlice(allocator, ",\"description\":"); try appendJsonEscaped(*out, allocator, sd); }
            try out.append(allocator, '}');
        }
        try out.append(allocator, ']');
        if (_.root_doc.webhooks.items.len > 0) {
            try out.appendSlice(allocator, ",\"webhooks\":{");
            let w_idx: usize = 0;
            for (w of _.root_doc.webhooks.items) {
                if (w_idx > 0) try out.append(allocator, ',');
                w_idx += 1;
                try appendJsonEscaped(*out, allocator, w.path);
                try out.append(allocator, ':');
                try appendPathItemJson(*out, allocator, w.item);
            }
            try out.append(allocator, '}');
        }
        if (ed := _.root_doc.external_docs) {
            try out.appendSlice(allocator, ",\"externalDocs\":{\"url\":");
            try appendJsonEscaped(*out, allocator, ed.url);
            if (edd := ed.description) { try out.appendSlice(allocator, ",\"description\":"); try appendJsonEscaped(*out, allocator, edd); }
            try out.append(allocator, '}');
        }
        try out.append(allocator, '}');
        return try out.toOwnedSlice(allocator);
    }

    pub fn getSpecAsYaml(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "openapi: ");
        try out.appendSlice(allocator, _.root_doc.openapi);
        try out.appendSlice(allocator, "\ninfo:\n  title: ");
        try out.appendSlice(allocator, _.root_doc.info.title);
        try out.appendSlice(allocator, "\n  version: ");
        try out.appendSlice(allocator, _.root_doc.info.version);
        if (d := _.root_doc.info.description) {
            try out.appendSlice(allocator, "\n  description: ");
            try out.appendSlice(allocator, d);
        }
        try out.appendSlice(allocator, "\npaths:");
        if (_.root_doc.paths.items.len == 0) {
            try out.appendSlice(allocator, " {}");
        } else {
            for (p of _.root_doc.paths.items) {
                try out.appendSlice(allocator, "\n  ");
                try out.appendSlice(allocator, p.path);
                try out.appendSlice(allocator, ":");
                if (s := p.item.summary) { try out.appendSlice(allocator, "\n    summary: "); try out.appendSlice(allocator, s); }
            }
        }
        if (_.root_doc.servers.items.len > 0) {
            try out.appendSlice(allocator, "\nservers:");
            for (srv of _.root_doc.servers.items) { try out.appendSlice(allocator, "\n  - url: "); try out.appendSlice(allocator, srv.url); }
        }
        try out.append(allocator, '\n');
        return try out.toOwnedSlice(allocator);
    }
}
