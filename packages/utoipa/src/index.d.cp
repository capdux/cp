// Type definitions for CP

export class JsonWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    pretty: bool,
    indent: usize,
    fn init(alloc: std.mem.Allocator): JsonWriter;
    fn initPretty(alloc: std.mem.Allocator): JsonWriter;
    fn deinit(_: auto);
    fn toOwnedSlice(_: auto): ![]u8;
    fn items(): &[]u8;
    fn writeRaw(_: auto, s: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeNewlineIndent(_: auto): !void;
    fn beginObject(_: auto): !void;
    fn endObject(_: auto, has_fields: bool): !void;
    fn beginArray(_: auto): !void;
    fn endArray(_: auto, has_items: bool): !void;
    fn writeFieldKey(_: auto, first: &mut bool, key: &[]u8): !void;
    fn writeArraySep(_: auto, first: &mut bool): !void;
    fn writeString(_: auto, s: &[]u8): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeNull(_: auto): !void;
    fn writeI64(_: auto, v: i64): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeF64(_: auto, v: f64, omit_zero_frac: bool): !void;
    fn writeJsonValue(_: auto, val: JsonValue): !void;
    fn writeOptStringField(_: auto, first: &mut bool, key: &[]u8, val: (&[]u8)?): !void;
    fn writeNonEmptyStringField(_: auto, first: &mut bool, key: &[]u8, val: &[]u8): !void;
    fn writeOptBoolField(_: auto, first: &mut bool, key: &[]u8, val: bool?): !void;
    fn writeOptUsizeField(_: auto, first: &mut bool, key: &[]u8, val: usize?): !void;
    fn writeOptJsonValueField(_: auto, first: &mut bool, key: &[]u8, val: JsonValue?): !void;
    fn writeStringSlice(_: auto, items_slice: &[]&[]u8): !void;
}

export fn isValidJson(src: &[]u8): bool;
export fn jsonNull(): JsonValue;
export fn jsonBool(b: bool): JsonValue;
export fn jsonNumber(n: f64): JsonValue;
export fn jsonString(s: &[]u8): JsonValue;
export fn jsonArray(items_slice: []JsonValue): JsonValue;
export fn jsonObject(fields: []JsonField): JsonValue;
export fn jsonValueEql(a: JsonValue, b: JsonValue): bool;
export fn optStrEql(a: (&[]u8)?, b: (&[]u8)?): bool;
export enum OpenApiVersion {
    Version31,
    Version32
}

export enum Deprecated {
    True,
    False
}

export enum Required {
    True,
    False
}

export enum NumberKind {
    Int,
    UInt,
    Float
}

export class Number {
    kind: NumberKind,
    int_val: isize,
    uint_val: usize,
    float_val: f64,
    fn fromInt(v: isize): Number;
    fn fromUInt(v: usize): Number;
    fn fromFloat(v: f64): Number;
    fn eql(other: Number): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export enum HttpMethod {
    Get,
    Post,
    Put,
    Delete,
    Options,
    Head,
    Patch,
    Trace
}

export enum ParameterIn {
    Query,
    Path,
    Header,
    Cookie,
    QueryString
}

export enum ParameterStyle {
    Matrix,
    Label,
    Form,
    Simple,
    SpaceDelimited,
    PipeDelimited,
    DeepObject,
    Cookie
}

export class ExtensionEntry {
    key: &[]u8,
    value: JsonValue,
    owned_key: bool,
}

export class Extensions {
    entries: std.ArrayListUnmanaged(ExtensionEntry),
    fn new(): Extensions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(key: &[]u8): JsonValue?;
    fn containsKey(key: &[]u8): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: JsonValue): !void;
    fn insertPrefixed(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: JsonValue): !void;
    fn merge(_: auto, alloc: std.mem.Allocator, other: Extensions): !void;
    fn clone(alloc: std.mem.Allocator): !Extensions;
    fn eql(other: Extensions): bool;
    fn writeFlattenedJson(w: &mut JsonWriter, first: &mut bool): !void;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExtensionsBuilder {
    alloc: std.mem.Allocator,
    inner: Extensions,
    fn new(alloc: std.mem.Allocator): ExtensionsBuilder;
    fn add(key: &[]u8, value: JsonValue): !ExtensionsBuilder;
    fn build(): Extensions;
}

export fn optExtensionsEql(a: Extensions?, b: Extensions?): bool;
export class ExternalDocs {
    url: &[]u8,
    description: (&[]u8)?,
    extensions: Extensions?,
    fn new(url: &[]u8): ExternalDocs;
    fn defaultValue(): ExternalDocs;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBuilder(): ExternalDocsBuilder;
    fn eql(other: ExternalDocs): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExternalDocsBuilder {
    inner: ExternalDocs,
    fn new(): ExternalDocsBuilder;
    fn url(url_val: &[]u8): ExternalDocsBuilder;
    fn description(desc: (&[]u8)?): ExternalDocsBuilder;
    fn extensions(ext: Extensions?): ExternalDocsBuilder;
    fn build(): ExternalDocs;
}

export class Tag {
    name: &[]u8,
    summary: (&[]u8)?,
    description: (&[]u8)?,
    parent: (&[]u8)?,
    kind: (&[]u8)?,
    external_docs: ExternalDocs?,
    extensions: Extensions?,
    fn new(name: &[]u8): Tag;
    fn defaultValue(): Tag;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Tag): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class TagBuilder {
    inner: Tag,
    fn new(): TagBuilder;
    fn name(tag_name: &[]u8): TagBuilder;
    fn summary(s: (&[]u8)?): TagBuilder;
    fn description(desc: (&[]u8)?): TagBuilder;
    fn parent(p: (&[]u8)?): TagBuilder;
    fn kind(k: (&[]u8)?): TagBuilder;
    fn externalDocs(ed: ExternalDocs?): TagBuilder;
    fn extensions(ext: Extensions?): TagBuilder;
    fn build(): Tag;
}

export class Xml {
    name: (&[]u8)?,
    namespace: (&[]u8)?,
    prefix: (&[]u8)?,
    node_type: (&[]u8)?,
    attribute: bool?,
    wrapped: bool?,
    fn new(): Xml;
    fn eql(other: Xml): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class XmlBuilder {
    inner: Xml,
    fn new(): XmlBuilder;
    fn name(val: (&[]u8)?): XmlBuilder;
    fn namespace(val: (&[]u8)?): XmlBuilder;
    fn prefix(val: (&[]u8)?): XmlBuilder;
    fn nodeType(val: (&[]u8)?): XmlBuilder;
    fn attribute(val: bool?): XmlBuilder;
    fn wrapped(val: bool?): XmlBuilder;
    fn build(): Xml;
}

export class Contact {
    name: (&[]u8)?,
    url: (&[]u8)?,
    email: (&[]u8)?,
    extensions: Extensions?,
    fn new(): Contact;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBuilder(): ContactBuilder;
    fn eql(other: Contact): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ContactBuilder {
    inner: Contact,
    fn new(): ContactBuilder;
    fn name(val: (&[]u8)?): ContactBuilder;
    fn url(val: (&[]u8)?): ContactBuilder;
    fn email(val: (&[]u8)?): ContactBuilder;
    fn extensions(ext: Extensions?): ContactBuilder;
    fn build(): Contact;
}

export class License {
    name: &[]u8,
    url: (&[]u8)?,
    identifier: (&[]u8)?,
    extensions: Extensions?,
    fn new(name: &[]u8): License;
    fn defaultValue(): License;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBuilder(): LicenseBuilder;
    fn eql(other: License): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class LicenseBuilder {
    inner: License,
    fn new(): LicenseBuilder;
    fn name(val: &[]u8): LicenseBuilder;
    fn url(val: (&[]u8)?): LicenseBuilder;
    fn identifier(val: (&[]u8)?): LicenseBuilder;
    fn extensions(ext: Extensions?): LicenseBuilder;
    fn build(): License;
}

export class Info {
    title: &[]u8,
    description: (&[]u8)?,
    terms_of_service: (&[]u8)?,
    contact: Contact?,
    license: License?,
    version: &[]u8,
    extensions: Extensions?,
    fn new(title: &[]u8, version: &[]u8): Info;
    fn defaultValue(): Info;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBuilder(): InfoBuilder;
    fn eql(other: Info): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class InfoBuilder {
    inner: Info,
    fn new(): InfoBuilder;
    fn title(val: &[]u8): InfoBuilder;
    fn version(val: &[]u8): InfoBuilder;
    fn description(val: (&[]u8)?): InfoBuilder;
    fn termsOfService(val: (&[]u8)?): InfoBuilder;
    fn contact(val: Contact?): InfoBuilder;
    fn license(val: License?): InfoBuilder;
    fn extensions(ext: Extensions?): InfoBuilder;
    fn build(): Info;
}

export class ServerVariable {
    default_value: &[]u8,
    description: (&[]u8)?,
    enum_values: std.ArrayListUnmanaged([]const u8),
    has_enum_values: bool,
    extensions: Extensions?,
    fn new(default_val: &[]u8): ServerVariable;
    fn defaultValue(): ServerVariable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: ServerVariable): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServerVariableBuilder {
    inner: ServerVariable,
    fn new(): ServerVariableBuilder;
    fn defaultValue(val: &[]u8): ServerVariableBuilder;
    fn description(desc: (&[]u8)?): ServerVariableBuilder;
    fn enumValues(alloc: std.mem.Allocator, values: (&[]&[]u8)?): !ServerVariableBuilder;
    fn addEnumValue(alloc: std.mem.Allocator, val: &[]u8): !ServerVariableBuilder;
    fn extensions(ext: Extensions?): ServerVariableBuilder;
    fn build(): ServerVariable;
}

export class ServerVariableEntry {
    name: &[]u8,
    variable: ServerVariable,
}

export class Server {
    url: &[]u8,
    description: (&[]u8)?,
    name: (&[]u8)?,
    variables: std.ArrayListUnmanaged(ServerVariableEntry),
    has_variables: bool,
    extensions: Extensions?,
    fn new(url: &[]u8): Server;
    fn defaultValue(): Server;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getVariable(var_name: &[]u8): ServerVariable?;
    fn setVariable(_: auto, alloc: std.mem.Allocator, var_name: &[]u8, variable: ServerVariable): !void;
    fn eql(other: Server): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServerBuilder {
    inner: Server,
    fn new(): ServerBuilder;
    fn url(val: &[]u8): ServerBuilder;
    fn description(desc: (&[]u8)?): ServerBuilder;
    fn name(val: (&[]u8)?): ServerBuilder;
    fn parameter(alloc: std.mem.Allocator, var_name: &[]u8, variable: ServerVariable): !ServerBuilder;
    fn extensions(ext: Extensions?): ServerBuilder;
    fn build(): Server;
}

export class SecurityRequirementEntry {
    name: &[]u8,
    scopes: std.ArrayListUnmanaged([]const u8),
}

export class SecurityRequirement {
    entries: std.ArrayListUnmanaged(SecurityRequirementEntry),
    fn defaultValue(): SecurityRequirement;
    fn new(alloc: std.mem.Allocator, name: &[]u8, scopes: &[]&[]u8): !SecurityRequirement;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, name: &[]u8, scopes: &[]&[]u8): !void;
    fn add(alloc: std.mem.Allocator, name: &[]u8, scopes: &[]&[]u8): !SecurityRequirement;
    fn getScopes(name: &[]u8): (&[]&[]u8)?;
    fn eql(other: SecurityRequirement): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ScopeEntry {
    scope: &[]u8,
    description: &[]u8,
}

export class Scopes {
    entries: std.ArrayListUnmanaged(ScopeEntry),
    fn new(): Scopes;
    fn one(alloc: std.mem.Allocator, scope: &[]u8, description: &[]u8): !Scopes;
    fn fromSlice(alloc: std.mem.Allocator, items_slice: &[]ScopeEntry): !Scopes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, scope: &[]u8, description: &[]u8): !void;
    fn get(scope: &[]u8): (&[]u8)?;
    fn eql(other: Scopes): bool;
    fn writeFlattenedJson(w: &mut JsonWriter, first: &mut bool): !void;
}

export class Implicit {
    authorization_url: &[]u8,
    refresh_url: (&[]u8)?,
    scopes: Scopes,
    extensions: Extensions?,
    fn new(authorization_url: &[]u8, scopes: Scopes): Implicit;
    fn withRefreshUrl(authorization_url: &[]u8, scopes: Scopes, refresh_url: &[]u8): Implicit;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Implicit): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export class AuthorizationCode {
    authorization_url: &[]u8,
    token_url: &[]u8,
    refresh_url: (&[]u8)?,
    scopes: Scopes,
    extensions: Extensions?,
    fn new(authorization_url: &[]u8, token_url: &[]u8, scopes: Scopes): AuthorizationCode;
    fn withRefreshUrl(authorization_url: &[]u8, token_url: &[]u8, scopes: Scopes, refresh_url: &[]u8): AuthorizationCode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: AuthorizationCode): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export class DeviceAuthorization {
    device_authorization_url: &[]u8,
    token_url: &[]u8,
    refresh_url: (&[]u8)?,
    scopes: Scopes,
    extensions: Extensions?,
    fn new(device_authorization_url: &[]u8, token_url: &[]u8, scopes: Scopes): DeviceAuthorization;
    fn withRefreshUrl(device_authorization_url: &[]u8, token_url: &[]u8, scopes: Scopes, refresh_url: &[]u8): DeviceAuthorization;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: DeviceAuthorization): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export class Password {
    token_url: &[]u8,
    refresh_url: (&[]u8)?,
    scopes: Scopes,
    extensions: Extensions?,
    fn new(token_url: &[]u8, scopes: Scopes): Password;
    fn withRefreshUrl(token_url: &[]u8, scopes: Scopes, refresh_url: &[]u8): Password;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Password): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export class ClientCredentials {
    token_url: &[]u8,
    refresh_url: (&[]u8)?,
    scopes: Scopes,
    extensions: Extensions?,
    fn new(token_url: &[]u8, scopes: Scopes): ClientCredentials;
    fn withRefreshUrl(token_url: &[]u8, scopes: Scopes, refresh_url: &[]u8): ClientCredentials;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: ClientCredentials): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export enum FlowKind {
    Implicit,
    Password,
    ClientCredentials,
    AuthorizationCode,
    DeviceAuthorization
}

export class Flow {
    kind: FlowKind,
    implicit: Implicit,
    password: Password,
    client_credentials: ClientCredentials,
    authorization_code: AuthorizationCode,
    device_authorization: DeviceAuthorization,
    fn fromImplicit(v: Implicit): Flow;
    fn fromPassword(v: Password): Flow;
    fn fromClientCredentials(v: ClientCredentials): Flow;
    fn fromAuthorizationCode(v: AuthorizationCode): Flow;
    fn fromDeviceAuthorization(v: DeviceAuthorization): Flow;
    fn getTypeAsStr(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Flow): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export class FlowEntry {
    key: &[]u8,
    flow: Flow,
}

export class OAuth2 {
    flows: std.ArrayListUnmanaged(FlowEntry),
    oauth2_metadata_url: (&[]u8)?,
    description: (&[]u8)?,
    deprecated: Deprecated?,
    extensions: Extensions?,
    fn new(alloc: std.mem.Allocator, flows_slice: &[]Flow): !OAuth2;
    fn withDescription(alloc: std.mem.Allocator, flows_slice: &[]Flow, description: &[]u8): !OAuth2;
    fn addFlow(_: auto, alloc: std.mem.Allocator, flow: Flow): !void;
    fn withMetadataUrl(url_val: &[]u8): OAuth2;
    fn withDeprecated(dep: Deprecated?): OAuth2;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getFlow(key: &[]u8): Flow?;
    fn eql(other: OAuth2): bool;
    fn writeFlattenedJson(w: &mut JsonWriter, first: &mut bool): !void;
}

export class OpenIdConnect {
    open_id_connect_url: &[]u8,
    description: (&[]u8)?,
    deprecated: Deprecated?,
    extensions: Extensions?,
    fn new(open_id_connect_url: &[]u8): OpenIdConnect;
    fn withDescription(open_id_connect_url: &[]u8, description: &[]u8): OpenIdConnect;
    fn withDeprecated(dep: Deprecated?): OpenIdConnect;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: OpenIdConnect): bool;
    fn writeFlattenedJson(w: &mut JsonWriter, first: &mut bool): !void;
}

export enum HttpAuthScheme {
    Basic,
    Bearer,
    Digest,
    Hoba,
    Mutual,
    Negotiate,
    OAuth,
    ScramSha1,
    ScramSha256,
    Vapid
}

export class Http {
    scheme: HttpAuthScheme,
    bearer_format: (&[]u8)?,
    description: (&[]u8)?,
    deprecated: Deprecated?,
    extensions: Extensions?,
    fn new(scheme: HttpAuthScheme): Http;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Http): bool;
    fn writeFlattenedJson(w: &mut JsonWriter, first: &mut bool): !void;
}

export class HttpBuilder {
    inner: Http,
    fn new(): HttpBuilder;
    fn scheme(s: HttpAuthScheme): HttpBuilder;
    fn bearerFormat(fmt_val: &[]u8): HttpBuilder;
    fn description(desc: (&[]u8)?): HttpBuilder;
    fn deprecated(dep: Deprecated?): HttpBuilder;
    fn extensions(ext: Extensions?): HttpBuilder;
    fn build(): Http;
}

export enum ApiKeyLocation {
    Header,
    Query,
    Cookie
}

export class ApiKeyValue {
    name: &[]u8,
    description: (&[]u8)?,
    deprecated: Deprecated?,
    extensions: Extensions?,
    fn new(name: &[]u8): ApiKeyValue;
    fn withDescription(name: &[]u8, description: &[]u8): ApiKeyValue;
    fn withDeprecated(dep: Deprecated?): ApiKeyValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: ApiKeyValue): bool;
}

export class ApiKey {
    location: ApiKeyLocation,
    value: ApiKeyValue,
    fn header(v: ApiKeyValue): ApiKey;
    fn query(v: ApiKeyValue): ApiKey;
    fn cookie(v: ApiKeyValue): ApiKey;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: ApiKey): bool;
    fn writeFlattenedJson(w: &mut JsonWriter, first: &mut bool): !void;
}

export class MutualTls {
    description: (&[]u8)?,
    deprecated: Deprecated?,
    extensions: Extensions?,
    fn new(description: (&[]u8)?): MutualTls;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: MutualTls): bool;
}

export enum SecuritySchemeKind {
    OAuth2,
    ApiKey,
    Http,
    OpenIdConnect,
    MutualTls
}

export class SecurityScheme {
    kind: SecuritySchemeKind,
    oauth2: OAuth2,
    api_key: ApiKey,
    http: Http,
    open_id_connect: OpenIdConnect,
    mutual_tls: MutualTls,
    fn fromOAuth2(v: OAuth2): SecurityScheme;
    fn fromApiKey(v: ApiKey): SecurityScheme;
    fn fromHttp(v: Http): SecurityScheme;
    fn fromOpenIdConnect(v: OpenIdConnect): SecurityScheme;
    fn fromMutualTls(v: MutualTls): SecurityScheme;
    fn typeTag(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: SecurityScheme): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export enum Type {
    Object,
    String,
    Integer,
    Number,
    Boolean,
    Array,
    Null
}

export enum SchemaTypeKind {
    Single,
    Array,
    AnyValue
}

export class SchemaType {
    kind: SchemaTypeKind,
    single: Type,
    array: std.ArrayListUnmanaged(Type),
    fn new(t: Type): SchemaType;
    fn any(): SchemaType;
    fn fromSlice(alloc: std.mem.Allocator, types: &[]Type): !SchemaType;
    fn nullable(alloc: std.mem.Allocator, t: Type): !SchemaType;
    fn isAnyValue(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: SchemaType): bool;
    fn writeJson(w: &mut JsonWriter): !void;
}

export enum KnownFormat {
    Int8,
    Int16,
    Int32,
    Int64,
    UInt8,
    UInt16,
    UInt32,
    UInt64,
    Float,
    Double,
    Byte,
    Binary,
    Time,
    Date,
    DateTime,
    Duration,
    Password,
    Uuid,
    Ulid,
    Uri,
    UriReference,
    Iri,
    IriReference,
    Email,
    IdnEmail,
    Hostname,
    IdnHostname,
    Ipv4,
    Ipv6,
    UriTemplate,
    JsonPointer,
    RelativeJsonPointer,
    Regex
}

export enum SchemaFormatKind {
    Known,
    Custom
}

export class SchemaFormat {
    kind: SchemaFormatKind,
    known: KnownFormat,
    custom: &[]u8,
    fn fromKnown(k: KnownFormat): SchemaFormat;
    fn fromCustom(s: &[]u8): SchemaFormat;
    fn asStr(): &[]u8;
    fn eql(other: SchemaFormat): bool;
}

export class DiscriminatorMappingEntry {
    key: &[]u8,
    value: &[]u8,
}

export class Discriminator {
    property_name: &[]u8,
    mapping: std.ArrayListUnmanaged(DiscriminatorMappingEntry),
    extensions: Extensions?,
    fn new(property_name: &[]u8): Discriminator;
    fn withMapping(alloc: std.mem.Allocator, property_name: &[]u8, entries: &[]DiscriminatorMappingEntry): !Discriminator;
    fn addMapping(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class Ref {
    ref_location: &[]u8,
    owned_ref: bool,
    description: &[]u8,
    summary: &[]u8,
    read_only: bool?,
    write_only: bool?,
    default_val: JsonValue?,
    title: (&[]u8)?,
    fn new(ref_location: &[]u8): Ref;
    fn fromSchemaName(alloc: std.mem.Allocator, schema_name: &[]u8): !Ref;
    fn fromResponseName(alloc: std.mem.Allocator, response_name: &[]u8): !Ref;
    fn fromParameterName(alloc: std.mem.Allocator, param_name: &[]u8): !Ref;
    fn fromHeaderName(alloc: std.mem.Allocator, header_name: &[]u8): !Ref;
    fn fromRequestBodyName(alloc: std.mem.Allocator, body_name: &[]u8): !Ref;
    fn fromMediaTypeName(alloc: std.mem.Allocator, media_name: &[]u8): !Ref;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: Ref): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class RefBuilder {
    inner: Ref,
    fn new(): RefBuilder;
    fn refLocation(loc: &[]u8): RefBuilder;
    fn refLocationFromSchemaName(alloc: std.mem.Allocator, schema_name: &[]u8): !RefBuilder;
    fn description(desc: (&[]u8)?): RefBuilder;
    fn summary(s: &[]u8): RefBuilder;
    fn readOnly(v: bool): RefBuilder;
    fn writeOnly(v: bool): RefBuilder;
    fn defaultVal(v: JsonValue?): RefBuilder;
    fn title(t: (&[]u8)?): RefBuilder;
    fn build(): Ref;
}

export enum AdditionalPropertiesKind {
    RefOr,
    FreeForm
}

export class AdditionalProperties {
    kind: AdditionalPropertiesKind,
    ref_or: (&mut RefOrSchema)?,
    free_form: bool,
    fn fromFreeForm(allow: bool): AdditionalProperties;
    fn fromRefOr(alloc: std.mem.Allocator, schema: RefOrSchema): !AdditionalProperties;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ArrayItemsKind {
    RefOrSchema,
    False
}

export class ArrayItems {
    kind: ArrayItemsKind,
    schema: (&mut RefOrSchema)?,
    fn disallowExtra(): ArrayItems;
    fn fromRefOr(alloc: std.mem.Allocator, item_schema: RefOrSchema): !ArrayItems;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PropertyEntry {
    name: &[]u8,
    schema: RefOrSchema,
}

export class Object {
    schema_type: SchemaType,
    title: (&[]u8)?,
    format: SchemaFormat?,
    description: (&[]u8)?,
    default_val: JsonValue?,
    enum_values: std.ArrayListUnmanaged(JsonValue),
    has_enum_values: bool,
    required: std.ArrayListUnmanaged([]const u8),
    properties: std.ArrayListUnmanaged(PropertyEntry),
    additional_properties: (&mut AdditionalProperties)?,
    property_names: (&mut Schema)?,
    deprecated: Deprecated?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(JsonValue),
    write_only: bool?,
    read_only: bool?,
    xml: Xml?,
    multiple_of: Number?,
    maximum: Number?,
    minimum: Number?,
    exclusive_maximum: Number?,
    exclusive_minimum: Number?,
    max_length: usize?,
    min_length: usize?,
    pattern: (&[]u8)?,
    max_properties: usize?,
    min_properties: usize?,
    extensions: Extensions?,
    content_encoding: &[]u8,
    content_media_type: &[]u8,
    content_schema: (&mut RefOrSchema)?,
    fn new(): Object;
    fn withSchemaType(st: SchemaType): Object;
    fn withType(t: Type): Object;
    fn getProperty(prop_name: &[]u8): RefOrSchema?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Array {
    schema_type: SchemaType,
    title: (&[]u8)?,
    items: ArrayItems,
    prefix_items: std.ArrayListUnmanaged(Schema),
    description: (&[]u8)?,
    deprecated: Deprecated?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(JsonValue),
    default_val: JsonValue?,
    max_items: usize?,
    min_items: usize?,
    unique_items: bool,
    xml: Xml?,
    content_encoding: &[]u8,
    content_media_type: &[]u8,
    content_schema: (&mut RefOrSchema)?,
    extensions: Extensions?,
    fn new(alloc: std.mem.Allocator, item_schema: RefOrSchema): !Array;
    fn newNullable(alloc: std.mem.Allocator, item_schema: RefOrSchema): !Array;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OneOf {
    items: std.ArrayListUnmanaged(RefOrSchema),
    schema_type: SchemaType,
    title: (&[]u8)?,
    description: (&[]u8)?,
    default_val: JsonValue?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(JsonValue),
    discriminator: Discriminator?,
    extensions: Extensions?,
    read_only: bool?,
    write_only: bool?,
    fn new(): OneOf;
    fn withCapacity(alloc: std.mem.Allocator, capacity: usize): !OneOf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AllOf {
    items: std.ArrayListUnmanaged(RefOrSchema),
    schema_type: SchemaType,
    title: (&[]u8)?,
    description: (&[]u8)?,
    default_val: JsonValue?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(JsonValue),
    discriminator: Discriminator?,
    extensions: Extensions?,
    fn new(): AllOf;
    fn withCapacity(alloc: std.mem.Allocator, capacity: usize): !AllOf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AnyOf {
    items: std.ArrayListUnmanaged(RefOrSchema),
    schema_type: SchemaType,
    description: (&[]u8)?,
    default_val: JsonValue?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(JsonValue),
    discriminator: Discriminator?,
    extensions: Extensions?,
    fn new(): AnyOf;
    fn withCapacity(alloc: std.mem.Allocator, capacity: usize): !AnyOf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SchemaKind {
    Array,
    Object,
    OneOf,
    AllOf,
    AnyOf
}

export class Schema {
    kind: SchemaKind,
    array: Array,
    object: Object,
    one_of: OneOf,
    all_of: AllOf,
    any_of: AnyOf,
    fn defaultValue(): Schema;
    fn fromObject(v: Object): Schema;
    fn fromArray(v: Array): Schema;
    fn fromOneOf(v: OneOf): Schema;
    fn fromAllOf(v: AllOf): Schema;
    fn fromAnyOf(v: AnyOf): Schema;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum RefOrSchemaKind {
    Ref,
    T
}

export class RefOrSchema {
    kind: RefOrSchemaKind,
    ref_val: Ref,
    schema_val: Schema,
    fn fromRef(r: Ref): RefOrSchema;
    fn fromSchema(s: Schema): RefOrSchema;
    fn fromObject(o: Object): RefOrSchema;
    fn fromArray(a: Array): RefOrSchema;
    fn fromOneOf(o: OneOf): RefOrSchema;
    fn fromAllOf(o: AllOf): RefOrSchema;
    fn fromAnyOf(o: AnyOf): RefOrSchema;
    fn isRef(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ObjectBuilder {
    inner: Object,
    fn new(): ObjectBuilder;
    fn fromObject(obj: Object): ObjectBuilder;
    fn schemaType(st: SchemaType): ObjectBuilder;
    fn withType(t: Type): ObjectBuilder;
    fn format(fmt_val: SchemaFormat?): ObjectBuilder;
    fn property(alloc: std.mem.Allocator, property_name: &[]u8, component: RefOrSchema): !ObjectBuilder;
    fn propertyObject(alloc: std.mem.Allocator, property_name: &[]u8, obj: Object): !ObjectBuilder;
    fn propertyRef(alloc: std.mem.Allocator, property_name: &[]u8, ref_val: Ref): !ObjectBuilder;
    fn additionalProperties(alloc: std.mem.Allocator, ap: AdditionalProperties?): !ObjectBuilder;
    fn propertyNames(alloc: std.mem.Allocator, prop_names: Schema?): !ObjectBuilder;
    fn required(alloc: std.mem.Allocator, required_field: &[]u8): !ObjectBuilder;
    fn title(val: (&[]u8)?): ObjectBuilder;
    fn description(val: (&[]u8)?): ObjectBuilder;
    fn defaultVal(val: JsonValue?): ObjectBuilder;
    fn deprecated(val: Deprecated?): ObjectBuilder;
    fn enumValues(alloc: std.mem.Allocator, values: (&[]JsonValue)?): !ObjectBuilder;
    fn example(val: JsonValue?): ObjectBuilder;
    fn examples(alloc: std.mem.Allocator, values: &[]JsonValue): !ObjectBuilder;
    fn writeOnly(val: bool): ObjectBuilder;
    fn readOnly(val: bool): ObjectBuilder;
    fn xml(val: Xml?): ObjectBuilder;
    fn multipleOf(val: Number?): ObjectBuilder;
    fn maximum(val: Number?): ObjectBuilder;
    fn minimum(val: Number?): ObjectBuilder;
    fn exclusiveMaximum(val: Number?): ObjectBuilder;
    fn exclusiveMinimum(val: Number?): ObjectBuilder;
    fn maxLength(val: usize?): ObjectBuilder;
    fn minLength(val: usize?): ObjectBuilder;
    fn pattern(val: (&[]u8)?): ObjectBuilder;
    fn maxProperties(val: usize?): ObjectBuilder;
    fn minProperties(val: usize?): ObjectBuilder;
    fn extensions(ext: Extensions?): ObjectBuilder;
    fn contentEncoding(val: &[]u8): ObjectBuilder;
    fn contentMediaType(val: &[]u8): ObjectBuilder;
    fn contentSchema(alloc: std.mem.Allocator, cs: RefOrSchema?): !ObjectBuilder;
    fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder;
    fn build(): Object;
    fn toSchema(): Schema;
    fn toRefOr(): RefOrSchema;
}

export class ArrayBuilder {
    inner: Array,
    fn new(): ArrayBuilder;
    fn fromArray(arr: Array): ArrayBuilder;
    fn items(val: ArrayItems): ArrayBuilder;
    fn itemsSchema(alloc: std.mem.Allocator, item_schema: RefOrSchema): !ArrayBuilder;
    fn prefixItems(alloc: std.mem.Allocator, items_slice: &[]Schema): !ArrayBuilder;
    fn schemaType(st: SchemaType): ArrayBuilder;
    fn title(val: (&[]u8)?): ArrayBuilder;
    fn description(val: (&[]u8)?): ArrayBuilder;
    fn deprecated(val: Deprecated?): ArrayBuilder;
    fn example(val: JsonValue?): ArrayBuilder;
    fn examples(alloc: std.mem.Allocator, values: &[]JsonValue): !ArrayBuilder;
    fn defaultVal(val: JsonValue?): ArrayBuilder;
    fn maxItems(val: usize?): ArrayBuilder;
    fn minItems(val: usize?): ArrayBuilder;
    fn uniqueItems(val: bool): ArrayBuilder;
    fn xml(val: Xml?): ArrayBuilder;
    fn contentEncoding(val: &[]u8): ArrayBuilder;
    fn contentMediaType(val: &[]u8): ArrayBuilder;
    fn contentSchema(alloc: std.mem.Allocator, cs: RefOrSchema?): !ArrayBuilder;
    fn extensions(ext: Extensions?): ArrayBuilder;
    fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder;
    fn build(): Array;
    fn toSchema(): Schema;
    fn toRefOr(): RefOrSchema;
}

export fn refOrSchemaToArray(alloc: std.mem.Allocator, s: RefOrSchema): !Array;
export fn objectToArray(alloc: std.mem.Allocator, o: Object): !Array;
export fn refToArray(alloc: std.mem.Allocator, r: Ref): !Array;
export fn arrayToArray(alloc: std.mem.Allocator, a: Array): !Array;
export fn empty(): Schema;
export class OneOfBuilder {
    inner: OneOf,
    fn new(): OneOfBuilder;
    fn item(alloc: std.mem.Allocator, component: RefOrSchema): !OneOfBuilder;
    fn schemaType(st: SchemaType): OneOfBuilder;
    fn title(val: (&[]u8)?): OneOfBuilder;
    fn description(val: (&[]u8)?): OneOfBuilder;
    fn defaultVal(val: JsonValue?): OneOfBuilder;
    fn example(val: JsonValue?): OneOfBuilder;
    fn examples(alloc: std.mem.Allocator, values: &[]JsonValue): !OneOfBuilder;
    fn discriminator(val: Discriminator?): OneOfBuilder;
    fn extensions(ext: Extensions?): OneOfBuilder;
    fn readOnly(val: bool): OneOfBuilder;
    fn writeOnly(val: bool): OneOfBuilder;
    fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder;
    fn build(): OneOf;
    fn toSchema(): Schema;
    fn toRefOr(): RefOrSchema;
}

export class AllOfBuilder {
    inner: AllOf,
    fn new(): AllOfBuilder;
    fn item(alloc: std.mem.Allocator, component: RefOrSchema): !AllOfBuilder;
    fn schemaType(st: SchemaType): AllOfBuilder;
    fn title(val: (&[]u8)?): AllOfBuilder;
    fn description(val: (&[]u8)?): AllOfBuilder;
    fn defaultVal(val: JsonValue?): AllOfBuilder;
    fn example(val: JsonValue?): AllOfBuilder;
    fn examples(alloc: std.mem.Allocator, values: &[]JsonValue): !AllOfBuilder;
    fn discriminator(val: Discriminator?): AllOfBuilder;
    fn extensions(ext: Extensions?): AllOfBuilder;
    fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder;
    fn build(): AllOf;
    fn toSchema(): Schema;
    fn toRefOr(): RefOrSchema;
}

export class AnyOfBuilder {
    inner: AnyOf,
    fn new(): AnyOfBuilder;
    fn item(alloc: std.mem.Allocator, component: RefOrSchema): !AnyOfBuilder;
    fn schemaType(st: SchemaType): AnyOfBuilder;
    fn description(val: (&[]u8)?): AnyOfBuilder;
    fn defaultVal(val: JsonValue?): AnyOfBuilder;
    fn example(val: JsonValue?): AnyOfBuilder;
    fn examples(alloc: std.mem.Allocator, values: &[]JsonValue): !AnyOfBuilder;
    fn discriminator(val: Discriminator?): AnyOfBuilder;
    fn extensions(ext: Extensions?): AnyOfBuilder;
    fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder;
    fn build(): AnyOf;
    fn toSchema(): Schema;
    fn toRefOr(): RefOrSchema;
}

export fn writeAdditionalPropertiesJson(w: &mut JsonWriter, ap: AdditionalProperties): !void;
export fn writeArrayItemsJson(w: &mut JsonWriter, items: ArrayItems): !void;
export fn writeObjectJson(w: &mut JsonWriter, obj: Object): !void;
export fn writeArrayJson(w: &mut JsonWriter, arr: Array): !void;
export fn writeOneOfJson(w: &mut JsonWriter, o: OneOf): !void;
export fn writeAllOfJson(w: &mut JsonWriter, o: AllOf): !void;
export fn writeAnyOfJson(w: &mut JsonWriter, o: AnyOf): !void;
export fn writeSchemaJson(w: &mut JsonWriter, s: Schema): !void;
export fn writeRefOrSchemaJson(w: &mut JsonWriter, r: RefOrSchema): !void;
export fn schemaToJson(alloc: std.mem.Allocator, s: Schema): ![]u8;
export fn schemaToPrettyJson(alloc: std.mem.Allocator, s: Schema): ![]u8;
export fn refOrSchemaToJson(alloc: std.mem.Allocator, r: RefOrSchema): ![]u8;
export fn refOrSchemaToPrettyJson(alloc: std.mem.Allocator, r: RefOrSchema): ![]u8;
export class Example {
    summary: &[]u8,
    description: &[]u8,
    value: JsonValue?,
    data_value: JsonValue?,
    serialized_value: (&[]u8)?,
    external_value: &[]u8,
    fn new(): Example;
    fn eql(other: Example): bool;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExampleBuilder {
    inner: Example,
    fn new(): ExampleBuilder;
    fn summary(val: &[]u8): ExampleBuilder;
    fn description(val: &[]u8): ExampleBuilder;
    fn value(val: JsonValue?): ExampleBuilder;
    fn dataValue(val: JsonValue?): ExampleBuilder;
    fn serializedValue(val: (&[]u8)?): ExampleBuilder;
    fn externalValue(val: &[]u8): ExampleBuilder;
    fn build(): Example;
    fn toRefOr(): RefOrExample;
}

export enum RefOrExampleKind {
    Ref,
    T
}

export class RefOrExample {
    kind: RefOrExampleKind,
    ref_val: Ref,
    example_val: Example,
    fn fromRef(r: Ref): RefOrExample;
    fn fromExample(e: Example): RefOrExample;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class NamedExampleEntry {
    name: &[]u8,
    example: RefOrExample,
}

export class HeaderContent {
    schema: RefOrSchema?,
    item_schema: RefOrSchema?,
    description: (&[]u8)?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(NamedExampleEntry),
    extensions: Extensions?,
    fn new(schema: RefOrSchema?): HeaderContent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export enum RefOrHeaderContentKind {
    Ref,
    T
}

export class RefOrHeaderContent {
    kind: RefOrHeaderContentKind,
    ref_val: Ref,
    content_val: HeaderContent,
    fn fromRef(r: Ref): RefOrHeaderContent;
    fn fromContent(c: HeaderContent): RefOrHeaderContent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class HeaderContentEntry {
    content_type: &[]u8,
    content: RefOrHeaderContent,
}

export class Header {
    schema: RefOrSchema?,
    description: (&[]u8)?,
    deprecated: Deprecated?,
    style: ParameterStyle?,
    explode: bool?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(NamedExampleEntry),
    content: std.ArrayListUnmanaged(HeaderContentEntry),
    extensions: Extensions?,
    fn defaultValue(): Header;
    fn new(component: RefOrSchema): Header;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class HeaderBuilder {
    inner: Header,
    fn new(): HeaderBuilder;
    fn schema(component: RefOrSchema?): HeaderBuilder;
    fn content(alloc: std.mem.Allocator, content_type: &[]u8, c: RefOrHeaderContent): !HeaderBuilder;
    fn description(val: (&[]u8)?): HeaderBuilder;
    fn deprecated(val: Deprecated?): HeaderBuilder;
    fn style(val: ParameterStyle?): HeaderBuilder;
    fn explode(val: bool?): HeaderBuilder;
    fn example(val: JsonValue?): HeaderBuilder;
    fn addExample(alloc: std.mem.Allocator, name: &[]u8, ex: RefOrExample): !HeaderBuilder;
    fn extensions(ext: Extensions?): HeaderBuilder;
    fn build(): Header;
    fn toRefOr(): RefOrHeader;
}

export enum RefOrHeaderKind {
    Ref,
    T
}

export class RefOrHeader {
    kind: RefOrHeaderKind,
    ref_val: Ref,
    header_val: Header,
    fn fromRef(r: Ref): RefOrHeader;
    fn fromHeader(h: Header): RefOrHeader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class EncodingHeaderEntry {
    name: &[]u8,
    header: RefOrHeader,
}

export class EncodingPropertyEntry {
    property_name: &[]u8,
    encoding: Encoding,
}

export class Encoding {
    content_type: (&[]u8)?,
    headers: std.ArrayListUnmanaged(EncodingHeaderEntry),
    style: ParameterStyle?,
    explode: bool?,
    allow_reserved: bool?,
    encoding: std.ArrayListUnmanaged(EncodingPropertyEntry),
    prefix_encoding: std.ArrayListUnmanaged(Encoding),
    item_encoding: (&mut Encoding)?,
    extensions: Extensions?,
    fn new(): Encoding;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class EncodingBuilder {
    inner: Encoding,
    fn new(): EncodingBuilder;
    fn contentType(val: (&[]u8)?): EncodingBuilder;
    fn header(alloc: std.mem.Allocator, header_name: &[]u8, h: Header): !EncodingBuilder;
    fn headerRef(alloc: std.mem.Allocator, header_name: &[]u8, r: Ref): !EncodingBuilder;
    fn style(val: ParameterStyle?): EncodingBuilder;
    fn explode(val: bool?): EncodingBuilder;
    fn allowReserved(val: bool?): EncodingBuilder;
    fn encoding(alloc: std.mem.Allocator, property_name: &[]u8, enc: Encoding): !EncodingBuilder;
    fn prefixEncoding(alloc: std.mem.Allocator, items_slice: &[]Encoding): !EncodingBuilder;
    fn itemEncoding(alloc: std.mem.Allocator, ie: Encoding?): !EncodingBuilder;
    fn extensions(ext: Extensions?): EncodingBuilder;
    fn build(): Encoding;
}

export class Content {
    schema: RefOrSchema?,
    item_schema: RefOrSchema?,
    description: (&[]u8)?,
    example: JsonValue?,
    examples: std.ArrayListUnmanaged(NamedExampleEntry),
    encoding: std.ArrayListUnmanaged(EncodingPropertyEntry),
    prefix_encoding: std.ArrayListUnmanaged(Encoding),
    item_encoding: (&mut Encoding)?,
    extensions: Extensions?,
    fn new(schema: RefOrSchema?): Content;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ContentBuilder {
    inner: Content,
    fn new(): ContentBuilder;
    fn schema(val: RefOrSchema?): ContentBuilder;
    fn itemSchema(val: RefOrSchema?): ContentBuilder;
    fn description(val: (&[]u8)?): ContentBuilder;
    fn example(val: JsonValue?): ContentBuilder;
    fn addExample(alloc: std.mem.Allocator, name: &[]u8, ex: RefOrExample): !ContentBuilder;
    fn encoding(alloc: std.mem.Allocator, property_name: &[]u8, enc: Encoding): !ContentBuilder;
    fn prefixEncoding(alloc: std.mem.Allocator, items_slice: &[]Encoding): !ContentBuilder;
    fn itemEncoding(alloc: std.mem.Allocator, ie: Encoding?): !ContentBuilder;
    fn extensions(ext: Extensions?): ContentBuilder;
    fn build(): Content;
    fn toRefOr(): RefOrContent;
}

export enum RefOrContentKind {
    Ref,
    T
}

export class RefOrContent {
    kind: RefOrContentKind,
    ref_val: Ref,
    content_val: Content,
    fn fromRef(r: Ref): RefOrContent;
    fn fromContent(c: Content): RefOrContent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class NamedContentEntry {
    content_type: &[]u8,
    content: RefOrContent,
}

export class LinkParameterEntry {
    name: &[]u8,
    value: JsonValue,
}

export class Link {
    operation_ref: &[]u8,
    operation_id: &[]u8,
    parameters: std.ArrayListUnmanaged(LinkParameterEntry),
    request_body: JsonValue?,
    description: &[]u8,
    server: Server?,
    extensions: Extensions?,
    fn new(): Link;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getParameter(name: &[]u8): JsonValue?;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class LinkBuilder {
    inner: Link,
    fn new(): LinkBuilder;
    fn operationRef(val: &[]u8): LinkBuilder;
    fn operationId(val: &[]u8): LinkBuilder;
    fn parameter(alloc: std.mem.Allocator, name: &[]u8, value: JsonValue): !LinkBuilder;
    fn requestBody(val: JsonValue?): LinkBuilder;
    fn description(val: &[]u8): LinkBuilder;
    fn server(val: Server?): LinkBuilder;
    fn extensions(ext: Extensions?): LinkBuilder;
    fn build(): Link;
    fn toRefOr(): RefOrLink;
}

export enum RefOrLinkKind {
    Ref,
    T
}

export class RefOrLink {
    kind: RefOrLinkKind,
    ref_val: Ref,
    link_val: Link,
    fn fromRef(r: Ref): RefOrLink;
    fn fromLink(l: Link): RefOrLink;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class RequestBody {
    description: (&[]u8)?,
    content: std.ArrayListUnmanaged(NamedContentEntry),
    required: Required?,
    extensions: Extensions?,
    fn new(): RequestBody;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getContent(content_type: &[]u8): RefOrContent?;
    fn setContent(_: auto, alloc: std.mem.Allocator, content_type: &[]u8, c: RefOrContent): !void;
    fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: &[]u8): !RequestBody;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class RequestBodyBuilder {
    inner: RequestBody,
    fn new(): RequestBodyBuilder;
    fn description(val: (&[]u8)?): RequestBodyBuilder;
    fn required(val: Required?): RequestBodyBuilder;
    fn content(alloc: std.mem.Allocator, content_type: &[]u8, c: Content): !RequestBodyBuilder;
    fn contentRef(alloc: std.mem.Allocator, content_type: &[]u8, r: Ref): !RequestBodyBuilder;
    fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: &[]u8): !RequestBodyBuilder;
    fn extensions(ext: Extensions?): RequestBodyBuilder;
    fn build(): RequestBody;
    fn toRefOr(): RefOrRequestBody;
}

export enum RefOrRequestBodyKind {
    Ref,
    T
}

export class RefOrRequestBody {
    kind: RefOrRequestBodyKind,
    ref_val: Ref,
    body_val: RequestBody,
    fn fromRef(r: Ref): RefOrRequestBody;
    fn fromRequestBody(b: RequestBody): RefOrRequestBody;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class ResponseHeaderEntry {
    name: &[]u8,
    header: RefOrHeader,
}

export class ResponseLinkEntry {
    name: &[]u8,
    link: RefOrLink,
}

export class Response {
    summary: (&[]u8)?,
    description: &[]u8,
    headers: std.ArrayListUnmanaged(ResponseHeaderEntry),
    content: std.ArrayListUnmanaged(NamedContentEntry),
    extensions: Extensions?,
    links: std.ArrayListUnmanaged(ResponseLinkEntry),
    fn new(description: &[]u8): Response;
    fn defaultValue(): Response;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setContent(_: auto, alloc: std.mem.Allocator, content_type: &[]u8, c: RefOrContent): !void;
    fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: &[]u8): !Response;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ResponseBuilder {
    inner: Response,
    fn new(): ResponseBuilder;
    fn description(val: &[]u8): ResponseBuilder;
    fn summary(val: (&[]u8)?): ResponseBuilder;
    fn content(alloc: std.mem.Allocator, content_type: &[]u8, c: Content): !ResponseBuilder;
    fn contentRef(alloc: std.mem.Allocator, content_type: &[]u8, r: Ref): !ResponseBuilder;
    fn header(alloc: std.mem.Allocator, name: &[]u8, h: Header): !ResponseBuilder;
    fn headerRef(alloc: std.mem.Allocator, name: &[]u8, r: Ref): !ResponseBuilder;
    fn link(alloc: std.mem.Allocator, name: &[]u8, l: RefOrLink): !ResponseBuilder;
    fn jsonSchemaRef(alloc: std.mem.Allocator, ref_name: &[]u8): !ResponseBuilder;
    fn extensions(ext: Extensions?): ResponseBuilder;
    fn build(): Response;
    fn toRefOr(): RefOrResponse;
}

export enum RefOrResponseKind {
    Ref,
    T
}

export class RefOrResponse {
    kind: RefOrResponseKind,
    ref_val: Ref,
    response_val: Response,
    fn fromRef(r: Ref): RefOrResponse;
    fn fromResponse(resp: Response): RefOrResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class StatusResponseEntry {
    code: &[]u8,
    response: RefOrResponse,
}

export class Responses {
    responses: std.ArrayListUnmanaged(StatusResponseEntry),
    extensions: Extensions?,
    fn new(): Responses;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(code: &[]u8): RefOrResponse?;
    fn insert(_: auto, alloc: std.mem.Allocator, code: &[]u8, resp: RefOrResponse): !void;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ResponsesBuilder {
    inner: Responses,
    fn new(): ResponsesBuilder;
    fn response(alloc: std.mem.Allocator, code: &[]u8, resp: RefOrResponse): !ResponsesBuilder;
    fn responsesFromSlice(alloc: std.mem.Allocator, items_slice: &[]StatusResponseEntry): !ResponsesBuilder;
    fn extensions(ext: Extensions?): ResponsesBuilder;
    fn build(): Responses;
}

export class Parameter {
    name: &[]u8,
    parameter_in: ParameterIn,
    description: (&[]u8)?,
    required: Required,
    deprecated: Deprecated?,
    schema: RefOrSchema?,
    content: std.ArrayListUnmanaged(NamedContentEntry),
    style: ParameterStyle?,
    explode: bool?,
    allow_reserved: bool?,
    example: JsonValue?,
    extensions: Extensions?,
    fn new(name: &[]u8): Parameter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ParameterBuilder {
    inner: Parameter,
    fn new(): ParameterBuilder;
    fn name(val: &[]u8): ParameterBuilder;
    fn parameterIn(val: ParameterIn): ParameterBuilder;
    fn required(val: Required): ParameterBuilder;
    fn description(val: (&[]u8)?): ParameterBuilder;
    fn deprecated(val: Deprecated?): ParameterBuilder;
    fn schema(val: RefOrSchema?): ParameterBuilder;
    fn content(alloc: std.mem.Allocator, content_type: &[]u8, c: RefOrContent): !ParameterBuilder;
    fn style(val: ParameterStyle?): ParameterBuilder;
    fn explode(val: bool?): ParameterBuilder;
    fn allowReserved(val: bool?): ParameterBuilder;
    fn example(val: JsonValue?): ParameterBuilder;
    fn extensions(ext: Extensions?): ParameterBuilder;
    fn build(): Parameter;
    fn toRefOr(): RefOrParameter;
}

export enum RefOrParameterKind {
    Ref,
    T
}

export class RefOrParameter {
    kind: RefOrParameterKind,
    ref_val: Ref,
    param_val: Parameter,
    fn fromRef(r: Ref): RefOrParameter;
    fn fromParameter(p: Parameter): RefOrParameter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class CallbackPathEntry {
    expression: &[]u8,
    path_item: (&mut RefOrPathItem)?,
}

export class Callback {
    entries: std.ArrayListUnmanaged(CallbackPathEntry),
    fn new(): Callback;
    fn addPathItem(_: auto, alloc: std.mem.Allocator, expression: &[]u8, item: RefOrPathItem): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export enum RefOrCallbackKind {
    Ref,
    T
}

export class RefOrCallback {
    kind: RefOrCallbackKind,
    ref_val: Ref,
    callback_val: Callback,
    fn fromRef(r: Ref): RefOrCallback;
    fn fromCallback(cb: Callback): RefOrCallback;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class NamedCallbackEntry {
    name: &[]u8,
    callback: RefOrCallback,
}

export class Operation {
    tags: std.ArrayListUnmanaged([]const u8),
    has_tags: bool,
    summary: (&[]u8)?,
    description: (&[]u8)?,
    operation_id: (&[]u8)?,
    external_docs: ExternalDocs?,
    parameters: std.ArrayListUnmanaged(RefOrParameter),
    has_parameters: bool,
    request_body: RefOrRequestBody?,
    responses: Responses,
    callbacks: std.ArrayListUnmanaged(NamedCallbackEntry),
    deprecated: Deprecated?,
    security: std.ArrayListUnmanaged(SecurityRequirement),
    has_security: bool,
    servers: std.ArrayListUnmanaged(Server),
    has_servers: bool,
    extensions: Extensions?,
    fn new(): Operation;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class OperationBuilder {
    inner: Operation,
    fn new(): OperationBuilder;
    fn tags(alloc: std.mem.Allocator, tag_slice: (&[]&[]u8)?): !OperationBuilder;
    fn tag(alloc: std.mem.Allocator, t: &[]u8): !OperationBuilder;
    fn summary(val: (&[]u8)?): OperationBuilder;
    fn description(val: (&[]u8)?): OperationBuilder;
    fn operationId(val: (&[]u8)?): OperationBuilder;
    fn externalDocs(ed: ExternalDocs?): OperationBuilder;
    fn parameter(alloc: std.mem.Allocator, p: Parameter): !OperationBuilder;
    fn parameterRef(alloc: std.mem.Allocator, r: Ref): !OperationBuilder;
    fn requestBody(rb: RequestBody?): OperationBuilder;
    fn requestBodyRef(r: Ref?): OperationBuilder;
    fn responses(resps: Responses): OperationBuilder;
    fn response(alloc: std.mem.Allocator, code: &[]u8, resp: RefOrResponse): !OperationBuilder;
    fn callback(alloc: std.mem.Allocator, name: &[]u8, cb: RefOrCallback): !OperationBuilder;
    fn deprecated(val: Deprecated?): OperationBuilder;
    fn security(alloc: std.mem.Allocator, sec: SecurityRequirement): !OperationBuilder;
    fn server(alloc: std.mem.Allocator, srv: Server): !OperationBuilder;
    fn extensions(ext: Extensions?): OperationBuilder;
    fn build(): Operation;
}

export class AdditionalOperationEntry {
    method: &[]u8,
    operation: Operation,
}

export class PathItem {
    ref_path: (&[]u8)?,
    summary: (&[]u8)?,
    description: (&[]u8)?,
    servers: std.ArrayListUnmanaged(Server),
    has_servers: bool,
    parameters: std.ArrayListUnmanaged(RefOrParameter),
    has_parameters: bool,
    get: Operation?,
    put: Operation?,
    post: Operation?,
    delete: Operation?,
    options: Operation?,
    head: Operation?,
    patch: Operation?,
    trace: Operation?,
    query: Operation?,
    additional_operations: std.ArrayListUnmanaged(AdditionalOperationEntry),
    extensions: Extensions?,
    fn new(method: HttpMethod, op: Operation): PathItem;
    fn fromHttpMethods(methods: &[]HttpMethod, op: Operation): PathItem;
    fn setOperation(_: auto, method: HttpMethod, op: Operation);
    fn getOperation(method: HttpMethod): Operation?;
    fn mergeOperations(_: auto, alloc: std.mem.Allocator, other: PathItem): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class PathItemBuilder {
    inner: PathItem,
    fn new(): PathItemBuilder;
    fn refPath(val: (&[]u8)?): PathItemBuilder;
    fn operation(method: HttpMethod, op: Operation): PathItemBuilder;
    fn query(op: Operation?): PathItemBuilder;
    fn additionalOperation(alloc: std.mem.Allocator, method: &[]u8, op: Operation): !PathItemBuilder;
    fn summary(val: (&[]u8)?): PathItemBuilder;
    fn description(val: (&[]u8)?): PathItemBuilder;
    fn server(alloc: std.mem.Allocator, srv: Server): !PathItemBuilder;
    fn parameter(alloc: std.mem.Allocator, p: Parameter): !PathItemBuilder;
    fn parameterRef(alloc: std.mem.Allocator, r: Ref): !PathItemBuilder;
    fn extensions(ext: Extensions?): PathItemBuilder;
    fn build(): PathItem;
    fn toRefOr(): RefOrPathItem;
}

export enum RefOrPathItemKind {
    Ref,
    T
}

export class RefOrPathItem {
    kind: RefOrPathItemKind,
    ref_val: Ref,
    path_item_val: PathItem,
    fn fromRef(r: Ref): RefOrPathItem;
    fn fromPathItem(p: PathItem): RefOrPathItem;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class PathEntry {
    path: &[]u8,
    owned_path: bool,
    item: PathItem,
}

export class Paths {
    paths: std.ArrayListUnmanaged(PathEntry),
    extensions: Extensions?,
    fn new(): Paths;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getPathItem(path_str: &[]u8): PathItem?;
    fn getPathOperation(path_str: &[]u8, method: HttpMethod): Operation?;
    fn addPathItem(_: auto, alloc: std.mem.Allocator, path_str: &[]u8, owned_path: bool, item: PathItem): !void;
    fn addPathOperation(_: auto, alloc: std.mem.Allocator, path_str: &[]u8, methods: &[]HttpMethod, op: Operation): !void;
    fn merge(_: auto, alloc: std.mem.Allocator, other: Paths): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class PathsBuilder {
    inner: Paths,
    fn new(): PathsBuilder;
    fn path(alloc: std.mem.Allocator, path_str: &[]u8, item: PathItem): !PathsBuilder;
    fn extensions(ext: Extensions?): PathsBuilder;
    fn build(): Paths;
}

export enum RefOrSecuritySchemeKind {
    Ref,
    T
}

export class RefOrSecurityScheme {
    kind: RefOrSecuritySchemeKind,
    ref_val: Ref,
    scheme_val: SecurityScheme,
    fn fromRef(r: Ref): RefOrSecurityScheme;
    fn fromScheme(s: SecurityScheme): RefOrSecurityScheme;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
}

export class ComponentSchemaEntry {
    name: &[]u8,
    schema: RefOrSchema,
}

export class ComponentResponseEntry {
    name: &[]u8,
    response: RefOrResponse,
}

export class ComponentParameterEntry {
    name: &[]u8,
    parameter: RefOrParameter,
}

export class ComponentExampleEntry {
    name: &[]u8,
    example: RefOrExample,
}

export class ComponentRequestBodyEntry {
    name: &[]u8,
    request_body: RefOrRequestBody,
}

export class ComponentHeaderEntry {
    name: &[]u8,
    header: RefOrHeader,
}

export class ComponentLinkEntry {
    name: &[]u8,
    link: RefOrLink,
}

export class ComponentCallbackEntry {
    name: &[]u8,
    callback: RefOrCallback,
}

export class ComponentPathItemEntry {
    name: &[]u8,
    path_item: PathItem,
}

export class ComponentMediaTypeEntry {
    name: &[]u8,
    media_type: RefOrContent,
}

export class ComponentSecuritySchemeEntry {
    name: &[]u8,
    security_scheme: RefOrSecurityScheme,
}

export class Components {
    schemas: std.ArrayListUnmanaged(ComponentSchemaEntry),
    responses: std.ArrayListUnmanaged(ComponentResponseEntry),
    parameters: std.ArrayListUnmanaged(ComponentParameterEntry),
    examples: std.ArrayListUnmanaged(ComponentExampleEntry),
    request_bodies: std.ArrayListUnmanaged(ComponentRequestBodyEntry),
    headers: std.ArrayListUnmanaged(ComponentHeaderEntry),
    links: std.ArrayListUnmanaged(ComponentLinkEntry),
    callbacks: std.ArrayListUnmanaged(ComponentCallbackEntry),
    path_items: std.ArrayListUnmanaged(ComponentPathItemEntry),
    media_types: std.ArrayListUnmanaged(ComponentMediaTypeEntry),
    security_schemes: std.ArrayListUnmanaged(ComponentSecuritySchemeEntry),
    extensions: Extensions?,
    fn new(): Components;
    fn hasSchema(name: &[]u8): bool;
    fn hasResponse(name: &[]u8): bool;
    fn hasSecurityScheme(name: &[]u8): bool;
    fn addSchema(_: auto, alloc: std.mem.Allocator, name: &[]u8, s: RefOrSchema): !void;
    fn addResponse(_: auto, alloc: std.mem.Allocator, name: &[]u8, r: RefOrResponse): !void;
    fn addSecurityScheme(_: auto, alloc: std.mem.Allocator, name: &[]u8, s: RefOrSecurityScheme): !void;
    fn addSecuritySchemesFromSlice(_: auto, alloc: std.mem.Allocator, items_slice: &[]ComponentSecuritySchemeEntry): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
}

export class ComponentsBuilder {
    inner: Components,
    fn new(): ComponentsBuilder;
    fn schema(alloc: std.mem.Allocator, name: &[]u8, s: RefOrSchema): !ComponentsBuilder;
    fn response(alloc: std.mem.Allocator, name: &[]u8, r: RefOrResponse): !ComponentsBuilder;
    fn parameter(alloc: std.mem.Allocator, name: &[]u8, p: RefOrParameter): !ComponentsBuilder;
    fn example(alloc: std.mem.Allocator, name: &[]u8, ex: RefOrExample): !ComponentsBuilder;
    fn requestBody(alloc: std.mem.Allocator, name: &[]u8, rb: RefOrRequestBody): !ComponentsBuilder;
    fn header(alloc: std.mem.Allocator, name: &[]u8, h: RefOrHeader): !ComponentsBuilder;
    fn link(alloc: std.mem.Allocator, name: &[]u8, l: RefOrLink): !ComponentsBuilder;
    fn callback(alloc: std.mem.Allocator, name: &[]u8, cb: RefOrCallback): !ComponentsBuilder;
    fn pathItem(alloc: std.mem.Allocator, name: &[]u8, pi: PathItem): !ComponentsBuilder;
    fn mediaType(alloc: std.mem.Allocator, name: &[]u8, mt: RefOrContent): !ComponentsBuilder;
    fn securityScheme(alloc: std.mem.Allocator, name: &[]u8, s: RefOrSecurityScheme): !ComponentsBuilder;
    fn extensions(ext: Extensions?): ComponentsBuilder;
    fn build(): Components;
}

export class OpenApi {
    openapi: OpenApiVersion,
    info: Info,
    servers: std.ArrayListUnmanaged(Server),
    has_servers: bool,
    paths: Paths,
    webhooks: Paths?,
    components: Components?,
    security: std.ArrayListUnmanaged(SecurityRequirement),
    has_security: bool,
    tags: std.ArrayListUnmanaged(Tag),
    has_tags: bool,
    external_docs: ExternalDocs?,
    json_schema_dialect: (&[]u8)?,
    schema: &[]u8,
    self_uri: (&[]u8)?,
    extensions: Extensions?,
    fn new(info: Info, paths: Paths): OpenApi;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn merge(_: auto, alloc: std.mem.Allocator, other: OpenApi): !void;
    fn mergeFrom(alloc: std.mem.Allocator, other: OpenApi): !OpenApi;
    fn nest(alloc: std.mem.Allocator, base_path: &[]u8, other: OpenApi): !OpenApi;
    fn nestWithPathComposer(alloc: std.mem.Allocator, base_path: &[]u8, other: OpenApi, composer: &(std.mem.Allocator, &[]u8, &[]u8) => []u8 ! AnyErr): !OpenApi;
    fn writeJson(w: &mut JsonWriter): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn toPrettyJson(alloc: std.mem.Allocator): ![]u8;
    fn validateJson(alloc: std.mem.Allocator): !bool;
}

export class OpenApiBuilder {
    inner: OpenApi,
    fn new(): OpenApiBuilder;
    fn openapi(ver: OpenApiVersion): OpenApiBuilder;
    fn info(val: Info): OpenApiBuilder;
    fn server(alloc: std.mem.Allocator, srv: Server): !OpenApiBuilder;
    fn servers(alloc: std.mem.Allocator, items_slice: (&[]Server)?): !OpenApiBuilder;
    fn paths(p: Paths): OpenApiBuilder;
    fn webhooks(wh: Paths?): OpenApiBuilder;
    fn components(comp: Components?): OpenApiBuilder;
    fn security(alloc: std.mem.Allocator, req: SecurityRequirement): !OpenApiBuilder;
    fn tag(alloc: std.mem.Allocator, t: Tag): !OpenApiBuilder;
    fn tags(alloc: std.mem.Allocator, items_slice: (&[]Tag)?): !OpenApiBuilder;
    fn externalDocs(ed: ExternalDocs?): OpenApiBuilder;
    fn jsonSchemaDialect(val: (&[]u8)?): OpenApiBuilder;
    fn schema(val: &[]u8): OpenApiBuilder;
    fn selfUri(val: (&[]u8)?): OpenApiBuilder;
    fn extensions(ext: Extensions?): OpenApiBuilder;
    fn build(): OpenApi;
}

export trait OpenApiTrait {
    fn openapi(alloc: std.mem.Allocator): !OpenApi;
}

export trait PartialSchema {
    fn schema(alloc: std.mem.Allocator): !RefOrSchema;
}

export trait ToSchema {
    fn schemaName(): &[]u8;
    fn schema(alloc: std.mem.Allocator): !RefOrSchema;
    fn nestedSchemas(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(ComponentSchemaEntry)): !void;
}

export trait ToResponse {
    fn responseName(): &[]u8;
    fn response(alloc: std.mem.Allocator): !RefOrResponse;
}

export trait IntoResponses {
    fn responses(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(StatusResponseEntry)): !void;
}

export trait IntoParams {
    fn intoParams(alloc: std.mem.Allocator, default_in: ParameterIn?, out: &mut std.ArrayListUnmanaged(Parameter)): !void;
}

export trait PathTrait {
    fn pathStr(): &[]u8;
    fn methods(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(HttpMethod)): !void;
    fn operation(alloc: std.mem.Allocator): !Operation;
}

export trait Modify {
    fn modify(alloc: std.mem.Allocator, doc: &mut OpenApi): !void;
}

export class TupleUnit {
    fn schemaName(): &[]u8;
    fn schema(): RefOrSchema;
}

export fn shortSchemaName(full_type_name: &[]u8): &[]u8;
export fn applyModifier(alloc: std.mem.Allocator, doc: &mut OpenApi, modifier: &(std.mem.Allocator, &mut OpenApi) => void ! AnyErr): !void;
export fn schemaForI8(): RefOrSchema;
export fn schemaForI16(): RefOrSchema;
export fn schemaForI32(): RefOrSchema;
export fn schemaForI64(): RefOrSchema;
export fn schemaForI128(): RefOrSchema;
export fn schemaForIsize(): RefOrSchema;
export fn schemaForU8(): RefOrSchema;
export fn schemaForU16(): RefOrSchema;
export fn schemaForU32(): RefOrSchema;
export fn schemaForU64(): RefOrSchema;
export fn schemaForU128(): RefOrSchema;
export fn schemaForUsize(): RefOrSchema;
export fn schemaForF32(): RefOrSchema;
export fn schemaForF64(): RefOrSchema;
export fn schemaForBool(): RefOrSchema;
export fn schemaForString(): RefOrSchema;
export fn schemaForChar(): RefOrSchema;
export fn schemaForJsonValue(): RefOrSchema;
export fn schemaForUuid(): RefOrSchema;
export fn schemaForUlid(): RefOrSchema;
export fn schemaForDate(): RefOrSchema;
export fn schemaForDateTime(): RefOrSchema;
export fn schemaForUri(): RefOrSchema;
export fn schemaForEmail(): RefOrSchema;
export fn schemaForIpv4(): RefOrSchema;
export fn schemaForIpv6(): RefOrSchema;
export fn schemaForBinary(): RefOrSchema;
export fn schemaForByte(): RefOrSchema;
export fn schemaForOptionPrimitive(alloc: std.mem.Allocator, inner_type: Type): !RefOrSchema;
export fn schemaForArray(alloc: std.mem.Allocator, item_schema: RefOrSchema): !RefOrSchema;
export fn schemaForSet(alloc: std.mem.Allocator, item_schema: RefOrSchema): !RefOrSchema;
export fn schemaForMap(alloc: std.mem.Allocator, value_schema: RefOrSchema): !RefOrSchema;
export fn schemaForFreeFormMap(alloc: std.mem.Allocator): !RefOrSchema;
