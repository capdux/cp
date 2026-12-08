// Type definitions for CP

import { startsWith, strEq } from "cap:ascii";
export error OpenApiError { InvalidExtension, InvalidOpenApiVersion, OutOfMemory }

export enum OasVersion {
    v30,
    v31,
    v32
}

export class Entry {
    key: &[]u8,
    value: &[]u8,
}

export class SpecificationExtension {
    entries: std.ArrayList(Entry),
    fn init(): SpecificationExtension;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isValidExtension(name: &[]u8): bool;
    fn getExtension(name: &[]u8): !(&[]u8)?;
    fn addExtension(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn listExtensions(allocator: std.mem.Allocator): ![]&[]u8;
}

export fn getExtension(ext: SpecificationExtension, name: &[]u8): (&[]u8)?;
export fn addExtension(ext: &mut SpecificationExtension, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
export class ServerVariable {
    default_value: &[]u8,
    enum_values: &[]&[]u8,
    description: (&[]u8)?,
    fn init(default_value: &[]u8, enum_values: &[]&[]u8, description: (&[]u8)?): ServerVariable;
}

export class ServerVariableEntry {
    name: &[]u8,
    variable: ServerVariable,
}

export class Server {
    url: &[]u8,
    description: (&[]u8)?,
    variables: std.ArrayList(ServerVariableEntry),
    fn init(url: &[]u8, description: (&[]u8)?): Server;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addVariable(_: auto, allocator: std.mem.Allocator, name: &[]u8, variable: ServerVariable): !void;
}

export class ContactObject {
    name: (&[]u8)?,
    url: (&[]u8)?,
    email: (&[]u8)?,
}

export class LicenseObject {
    name: &[]u8,
    identifier: (&[]u8)?,
    url: (&[]u8)?,
}

export class InfoObject {
    title: &[]u8,
    summary: (&[]u8)?,
    description: (&[]u8)?,
    terms_of_service: (&[]u8)?,
    contact: ContactObject?,
    license: LicenseObject?,
    version: &[]u8,
}

export class ExternalDocumentationObject {
    description: (&[]u8)?,
    url: &[]u8,
}

export class TagObject {
    name: &[]u8,
    description: (&[]u8)?,
    external_docs: ExternalDocumentationObject?,
}

export class SchemaOrRef {
    ref: (&[]u8)?,
    schema_type: (&[]u8)?,
    format: (&[]u8)?,
    title: (&[]u8)?,
    description: (&[]u8)?,
    raw_json: (&[]u8)?,
}

export fn isReferenceObject(obj: SchemaOrRef): bool;
export fn isSchemaObject(obj: SchemaOrRef): bool;
export class PathItemObject {
    ref: (&[]u8)?,
    summary: (&[]u8)?,
    description: (&[]u8)?,
    get_json: (&[]u8)?,
    put_json: (&[]u8)?,
    post_json: (&[]u8)?,
    delete_json: (&[]u8)?,
    options_json: (&[]u8)?,
    head_json: (&[]u8)?,
    patch_json: (&[]u8)?,
    trace_json: (&[]u8)?,
    query_json: (&[]u8)?,
}

export class PathEntry {
    path: &[]u8,
    item: PathItemObject,
}

export class ComponentsObject {
    schemas: std.ArrayList(Entry),
    responses: std.ArrayList(Entry),
    parameters: std.ArrayList(Entry),
    examples: std.ArrayList(Entry),
    request_bodies: std.ArrayList(Entry),
    headers: std.ArrayList(Entry),
    security_schemes: std.ArrayList(Entry),
    links: std.ArrayList(Entry),
    callbacks: std.ArrayList(Entry),
    path_items: std.ArrayList(Entry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class OpenAPIObject {
    openapi: &[]u8,
    info: InfoObject,
    json_schema_dialect: (&[]u8)?,
    servers: std.ArrayList(Server),
    paths: std.ArrayList(PathEntry),
    webhooks: std.ArrayList(PathEntry),
    components: ComponentsObject,
    tags: std.ArrayList(TagObject),
    external_docs: ExternalDocumentationObject?,
    extensions: SpecificationExtension,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn getPath(paths: &[]PathEntry, path: &[]u8): PathItemObject?;
export fn upsertEntry(list: &mut std.ArrayList(Entry), allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
export fn mergePathItem(dst: &mut PathItemObject, src: PathItemObject);
export fn appendJsonEscaped(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, s: &[]u8): !void;
export fn appendJsonEntryMap(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, entries: &[]Entry): !void;
export fn appendOptField(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, first: &mut bool, key: &[]u8, val: (&[]u8)?, raw: bool): !void;
export fn appendPathItemJson(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, item: PathItemObject): !void;
export class OpenApiBuilder {
    root_doc: OpenAPIObject,
    fn create(version: OasVersion): OpenApiBuilder;
    fn create30(): OpenApiBuilder;
    fn create31(): OpenApiBuilder;
    fn create32(): OpenApiBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getSpec(): OpenAPIObject;
    fn isValidOpenApiVersion(v: &[]u8): bool;
    fn addOpenApiVersion(_: auto, open_api_version: &[]u8): !&mut OpenApiBuilder;
    fn addInfo(_: auto, info: InfoObject): &mut OpenApiBuilder;
    fn addContact(_: auto, contact: ContactObject): &mut OpenApiBuilder;
    fn addLicense(_: auto, license: LicenseObject): &mut OpenApiBuilder;
    fn addTitle(_: auto, title: &[]u8): &mut OpenApiBuilder;
    fn addDescription(_: auto, description: &[]u8): &mut OpenApiBuilder;
    fn addTermsOfService(_: auto, tos: &[]u8): &mut OpenApiBuilder;
    fn addVersion(_: auto, version: &[]u8): &mut OpenApiBuilder;
    fn addExternalDocs(_: auto, ext_docs: ExternalDocumentationObject): &mut OpenApiBuilder;
    fn addPath(_: auto, allocator: std.mem.Allocator, path: &[]u8, path_item: PathItemObject): !&mut OpenApiBuilder;
    fn addWebhook(_: auto, allocator: std.mem.Allocator, name: &[]u8, path_item: PathItemObject): !&mut OpenApiBuilder;
    fn addSchema(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addResponse(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addParameter(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addExample(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addRequestBody(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addSecurityScheme(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addLink(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addCallback(_: auto, allocator: std.mem.Allocator, name: &[]u8, v: &[]u8): !&mut OpenApiBuilder;
    fn addServer(_: auto, allocator: std.mem.Allocator, server: Server): !&mut OpenApiBuilder;
    fn addTag(_: auto, allocator: std.mem.Allocator, tag: TagObject): !&mut OpenApiBuilder;
    fn getSpecAsJson(allocator: std.mem.Allocator): ![]u8;
    fn getSpecAsYaml(allocator: std.mem.Allocator): ![]u8;
}

