// Type definitions for CP

export class TextBuf {
    bytes: []u8,
    fn new(): TextBuf;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): string;
    fn pushByte(_: auto, b: u8);
    fn pushStr(_: auto, s: string);
    fn pushLine(_: auto, s: string);
    fn pushIndent(_: auto, spaces: usize);
    fn pushUsize(_: auto, n: usize);
    fn pushI64(_: auto, n: i64);
    fn pushBool(_: auto, b: bool);
    fn pushJsonString(_: auto, s: string);
    fn pushJsonKvStr(_: auto, key: string, val: string, comma: bool);
    fn pushJsonKvBool(_: auto, key: string, val: bool, comma: bool);
    fn pushJsonKvI64(_: auto, key: string, val: i64, comma: bool);
    fn pushJsonKvUsize(_: auto, key: string, val: usize, comma: bool);
}

export fn strEq(a: string, b: string): bool;
export fn strStartsWith(haystack: string, prefix: string): bool;
export fn strEndsWith(haystack: string, suffix: string): bool;
export fn strFind(haystack: string, needle: string): usize?;
export fn strContains(haystack: string, needle: string): bool;
export fn trimAscii(s: string): string;
export fn isAsciiSpace(b: u8): bool;
export fn isAsciiUpper(b: u8): bool;
export fn isAsciiLower(b: u8): bool;
export fn isAsciiDigit(b: u8): bool;
export fn isAsciiIdentChar(b: u8): bool;
export fn toAsciiLower(b: u8): u8;
export fn toAsciiUpper(b: u8): u8;
export fn splitTopLevel(input: string, delim: u8): []string;
export fn unquote(s: string): string;
export fn parseI64(s: string): i64?;
export fn parseUsize(s: string): usize?;
export fn convertToLowerCase(input: string, out: &mut TextBuf);
export fn convertToUpperCase(input: string, out: &mut TextBuf);
export fn convertToSnakeCase(input: string, out: &mut TextBuf);
export fn convertToScreamingSnakeCase(input: string, out: &mut TextBuf);
export fn convertToKebabCase(input: string, out: &mut TextBuf);
export fn convertToScreamingKebabCase(input: string, out: &mut TextBuf);
export fn convertToCamelCase(input: string, out: &mut TextBuf);
export fn convertToPascalCase(input: string, out: &mut TextBuf);
export class CommentAttributes {
    lines: []string,
    fn new(): CommentAttributes;
    fn deinit(_: auto);
    fn pushLine(_: auto, line: string);
    fn fromDocBlock(raw_block: string): CommentAttributes;
    fn isEmpty(): bool;
    fn len(): usize;
    fn firstLine(): string;
    fn formatDescription(out: &mut TextBuf);
}

export enum DiagnosticLevel {
    Error,
    Warning,
    Help,
    Note
}

export enum SuggestionKind {
    None,
    HelpMessage,
    UseInstead,
    AddAttribute,
    RemoveAttribute
}

export enum UtoipaErrorCode {
    InvalidAttribute,
    UnknownAttributeKey,
    DuplicateAttribute,
    MissingRequiredField,
    InvalidHttpMethod,
    InvalidPathTemplate,
    UnmatchedPathParam,
    InvalidStatusCode,
    DuplicateStatusCode,
    InvalidMediaType,
    InvalidParameterIn,
    InvalidParameterStyle,
    PathParamNotRequired,
    InvalidSchemaType,
    UnknownFormat,
    InvalidValidationConstraint,
    MinGreaterThanMax,
    InvalidRegexPattern,
    InvalidSerdeRule,
    ConflictingSerdeTag,
    UnsupportedUnionSchema,
    EmptyEnumSchema,
    InvalidDiscriminator,
    InvalidXmlAttribute,
    InvalidServerUrl,
    UndefinedServerVariable,
    InvalidSecurityScheme,
    InvalidOpenApiVersion,
    DuplicateComponentName,
    CircularSchemaRef,
    InvalidRouteExtractor,
    InvalidLinkTarget,
    InvalidHeaderName,
    InvalidExampleValue,
    InternalCodegenError
}

export fn errorCodeTag(code: UtoipaErrorCode): string;
export fn errorCodeMessage(code: UtoipaErrorCode): string;
export class DiagSpan {
    line: usize,
    col: usize,
    item_name: string,
    fn unknown(): DiagSpan;
    fn forItem(item_name: string, line: usize, col: usize): DiagSpan;
}

export class Diagnostic {
    code: UtoipaErrorCode,
    level: DiagnosticLevel,
    message: string,
    help: string,
    note: string,
    suggestion_kind: SuggestionKind,
    span: DiagSpan,
    fn err(code: UtoipaErrorCode, detail: string): Diagnostic;
    fn errWithHelp(code: UtoipaErrorCode, detail: string, help: string): Diagnostic;
    fn warn(code: UtoipaErrorCode, detail: string): Diagnostic;
    fn formatInto(out: &mut TextBuf);
}

export class DiagnosticBag {
    items: []Diagnostic,
    error_count: usize,
    warning_count: usize,
    fn new(): DiagnosticBag;
    fn deinit(_: auto);
    fn push(_: auto, d: Diagnostic);
    fn pushError(_: auto, code: UtoipaErrorCode, detail: string);
    fn pushErrorWithHelp(_: auto, code: UtoipaErrorCode, detail: string, help: string);
    fn pushWarning(_: auto, code: UtoipaErrorCode, detail: string);
    fn hasErrors(): bool;
    fn isClean(): bool;
    fn len(): usize;
    fn clear(_: auto);
    fn hasCode(code: UtoipaErrorCode): bool;
    fn formatAll(out: &mut TextBuf);
}

export enum SchemaTypeKind {
    Object,
    String,
    Integer,
    Number,
    Boolean,
    Array,
    Null
}

export fn schemaTypeKindName(kind: SchemaTypeKind): string;
export fn parseSchemaTypeKind(name: string): SchemaTypeKind?;
export enum KnownFormat {
    None,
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
    Regex,
    Decimal,
    DecimalFloat
}

export fn knownFormatName(fmt: KnownFormat): string;
export fn parseKnownFormat(name: string): KnownFormat?;
export class ResolvedSchemaType {
    kind: SchemaTypeKind,
    format: KnownFormat,
    is_primitive: bool,
    is_unsigned: bool,
    is_nullable: bool,
    ref_name: string,
    fn primitive(kind: SchemaTypeKind, format: KnownFormat, is_unsigned: bool): ResolvedSchemaType;
    fn componentRef(name: string): ResolvedSchemaType;
}

export fn stripTypePathPrefix(raw_type: string): string;
export fn isKnownPrimitiveName(base_name: string): bool;
export fn resolveTypeName(raw_type: string): ResolvedSchemaType;
export enum GenericWrapperKind {
    None,
    Option,
    Vec,
    LinkedList,
    Set,
    Map,
    Box,
    Cow,
    RefCell,
    Arc,
    Rc,
    Result
}

export class ParsedTypeTree {
    raw: string,
    base_name: string,
    wrapper: GenericWrapperKind,
    inner_type: string,
    map_key_type: string,
    map_val_type: string,
    is_option: bool,
    is_array: bool,
    is_map: bool,
    is_binary_vec: bool,
    fn parse(raw_type: string): ParsedTypeTree;
    fn unwrapTransparent(): ParsedTypeTree;
}

export enum RenameRule {
    None,
    LowerCase,
    UpperCase,
    PascalCase,
    CamelCase,
    SnakeCase,
    ScreamingSnakeCase,
    KebabCase,
    ScreamingKebabCase
}

export fn parseRenameRule(raw: string): RenameRule?;
export fn applyRenameRule(rule: RenameRule, ident: string, out: &mut TextBuf);
export enum SerdeEnumRepr {
    ExternallyTagged,
    InternallyTagged,
    AdjacentlyTagged,
    Untagged
}

export class SerdeContainer {
    rename_all: RenameRule,
    enum_repr: SerdeEnumRepr,
    tag_name: string,
    content_name: string,
    deny_unknown_fields: bool,
    transparent: bool,
    is_default: bool,
    fn defaults(): SerdeContainer;
    fn parseInto(_: auto, attr_body: string, diags: &mut DiagnosticBag);
}

export class SerdeValue {
    skip: bool,
    skip_serializing: bool,
    skip_deserializing: bool,
    rename: string,
    rename_all: RenameRule,
    is_default: bool,
    flatten: bool,
    skip_serializing_if: string,
    fn defaults(): SerdeValue;
    fn parseInto(_: auto, attr_body: string, diags: &mut DiagnosticBag);
    fn isSkipped(): bool;
    fn isReadOnly(): bool;
    fn isWriteOnly(): bool;
    fn effectiveName(orig_name: string, container_rule: RenameRule, out: &mut TextBuf);
}

export fn findAssignPos(item: string): usize?;
export class SchemaExtension {
    key: string,
    json_value: string,
    fn new(key: string, json_value: string): SchemaExtension;
}

export class ValidationConstraints {
    multiple_of: i64?,
    maximum: i64?,
    minimum: i64?,
    exclusive_maximum: i64?,
    exclusive_minimum: i64?,
    max_length: usize?,
    min_length: usize?,
    pattern: string,
    max_items: usize?,
    min_items: usize?,
    unique_items: bool,
    max_properties: usize?,
    min_properties: usize?,
    fn empty(): ValidationConstraints;
    fn validate(diags: &mut DiagnosticBag): bool;
    fn emitJsonProperties(out: &mut TextBuf, has_prev: &mut bool);
}

export class SchemaFeatures {
    title: string,
    description: string,
    example: string,
    default_value: string,
    format_override: KnownFormat,
    value_type_override: string,
    content_encoding: string,
    content_media_type: string,
    inline_schema: bool,
    nullable: bool,
    read_only: bool,
    write_only: bool,
    deprecated: bool,
    required_override: bool?,
    ignore: bool,
    additional_properties: bool?,
    validation: ValidationConstraints,
    extensions: []SchemaExtension,
    fn empty(): SchemaFeatures;
    fn deinit(_: auto);
    fn addExtension(_: auto, key: string, json_val: string);
    fn parseAttr(_: auto, attr_body: string, diags: &mut DiagnosticBag);
    fn emitJsonProperties(out: &mut TextBuf, has_prev: &mut bool);
}

export class XmlAttr {
    name: string,
    namespace: string,
    prefix: string,
    is_attribute: bool,
    is_wrapped: bool,
    fn empty(): XmlAttr;
    fn isEmpty(): bool;
    fn parseAttr(_: auto, attr_body: string, diags: &mut DiagnosticBag);
    fn emitJson(out: &mut TextBuf);
}

export class DiscriminatorMapping {
    key: string,
    schema_ref: string,
}

export class DiscriminatorSpec {
    property_name: string,
    mappings: []DiscriminatorMapping,
    fn new(property_name: string): DiscriminatorSpec;
    fn deinit(_: auto);
    fn addMapping(_: auto, key: string, schema_ref: string);
    fn emitJson(out: &mut TextBuf);
}

export enum EnumVariantKind {
    Unit,
    UnnamedSingle,
    NamedFields
}

export class VariantFieldSpec {
    name: string,
    type_name: string,
    required: bool,
}

export class EnumVariantSpec {
    name: string,
    kind: EnumVariantKind,
    payload_type: string,
    fields: []VariantFieldSpec,
    serde: SerdeValue,
    title: string,
    description: string,
    fn unit(name: string): EnumVariantSpec;
    fn unnamed(name: string, payload_type: string): EnumVariantSpec;
    fn named(name: string): EnumVariantSpec;
    fn deinit(_: auto);
    fn addField(_: auto, name: string, type_name: string, required: bool);
}

export class EnumSchemaSpec {
    name: string,
    description: string,
    serde: SerdeContainer,
    variants: []EnumVariantSpec,
    discriminator: DiscriminatorSpec?,
    fn new(name: string): EnumSchemaSpec;
    fn deinit(_: auto);
    fn addVariant(_: auto, v: EnumVariantSpec);
    fn isPlainEnum(): bool;
    fn emitJson(out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export fn emitSimpleTypeRef(type_name: string, out: &mut TextBuf);
export enum StructStyle {
    Named,
    UnnamedNewtype,
    UnnamedTuple,
    Unit
}

export class FieldSpec {
    name: string,
    type_name: string,
    description: string,
    serde: SerdeValue,
    features: SchemaFeatures,
    xml: XmlAttr,
    fn new(name: string, type_name: string): FieldSpec;
    fn deinit(_: auto);
    fn isRequired(container_default: bool): bool;
}

export fn emitTypeSchemaJson(raw_type: string, features: SchemaFeatures, refs_out: &mut []string, out: &mut TextBuf);
export fn recordUniqueRef(refs: &mut []string, name: string);
export class ComponentSchemaSpec {
    name: string,
    alias: string,
    style: StructStyle,
    description: string,
    serde: SerdeContainer,
    features: SchemaFeatures,
    xml: XmlAttr,
    fields: []FieldSpec,
    fn namedStruct(name: string): ComponentSchemaSpec;
    fn newtype(name: string, inner_type: string): ComponentSchemaSpec;
    fn deinit(_: auto);
    fn schemaName(): string;
    fn addField(_: auto, field: FieldSpec);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export enum ParameterIn {
    Query,
    Header,
    Path,
    Cookie
}

export fn parameterInName(loc: ParameterIn): string;
export fn parseParameterIn(raw: string): ParameterIn?;
export enum ParameterStyle {
    Default,
    Matrix,
    Label,
    Form,
    Simple,
    SpaceDelimited,
    PipeDelimited,
    DeepObject
}

export fn parameterStyleName(style: ParameterStyle): string;
export fn parseParameterStyle(raw: string): ParameterStyle?;
export fn isStyleValidForLocation(style: ParameterStyle, loc: ParameterIn): bool;
export class ParameterSpec {
    name: string,
    location: ParameterIn,
    type_name: string,
    description: string,
    required: bool,
    deprecated: bool,
    style: ParameterStyle,
    explode: bool?,
    allow_reserved: bool,
    features: SchemaFeatures,
    serde: SerdeValue,
    fn new(name: string, location: ParameterIn, type_name: string, required: bool): ParameterSpec;
    fn deinit(_: auto);
    fn validate(diags: &mut DiagnosticBag): bool;
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class IntoParamsSpec {
    struct_name: string,
    default_location: ParameterIn,
    serde: SerdeContainer,
    params: []ParameterSpec,
    fn new(struct_name: string, default_location: ParameterIn): IntoParamsSpec;
    fn deinit(_: auto);
    fn addParam(_: auto, p: ParameterSpec);
    fn emitJsonArray(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class ExampleSpec {
    name: string,
    summary: string,
    description: string,
    value_json: string,
    external_value: string,
    fn inlineValue(name: string, summary: string, value_json: string): ExampleSpec;
    fn external(name: string, summary: string, url: string): ExampleSpec;
    fn validate(diags: &mut DiagnosticBag): bool;
    fn emitJson(out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class EncodingSpec {
    property_name: string,
    content_type: string,
    style: string,
    explode: bool?,
    allow_reserved: bool,
    fn new(property_name: string, content_type: string): EncodingSpec;
    fn emitJson(out: &mut TextBuf);
}

export fn inferDefaultContentType(type_name: string): string;
export class MediaTypeSpec {
    content_type: string,
    type_name: string,
    example_json: string,
    examples: []ExampleSpec,
    encodings: []EncodingSpec,
    fn new(content_type: string, type_name: string): MediaTypeSpec;
    fn deinit(_: auto);
    fn addExample(_: auto, ex: ExampleSpec);
    fn addEncoding(_: auto, enc: EncodingSpec);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class RequestBodySpec {
    description: string,
    required: bool,
    contents: []MediaTypeSpec,
    fn json(type_name: string, description: string, required: bool): RequestBodySpec;
    fn empty(description: string, required: bool): RequestBodySpec;
    fn deinit(_: auto);
    fn addContent(_: auto, mt: MediaTypeSpec);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export fn normalizeStatusCode(raw: string): string?;
export class HeaderSpec {
    name: string,
    type_name: string,
    description: string,
    required: bool,
    deprecated: bool,
    fn new(name: string, type_name: string, description: string): HeaderSpec;
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class LinkParameter {
    name: string,
    expression: string,
}

export class LinkSpec {
    name: string,
    operation_ref: string,
    operation_id: string,
    description: string,
    request_body_expr: string,
    parameters: []LinkParameter,
    fn toOperationId(name: string, operation_id: string, description: string): LinkSpec;
    fn deinit(_: auto);
    fn addParameter(_: auto, name: string, expr: string);
    fn emitJson(out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class ResponseSpec {
    status: string,
    description: string,
    response_ref: string,
    contents: []MediaTypeSpec,
    headers: []HeaderSpec,
    links: []LinkSpec,
    fn new(status: string, description: string): ResponseSpec;
    fn withJsonBody(status: string, description: string, body_type: string): ResponseSpec;
    fn componentRef(status: string, ref_name: string): ResponseSpec;
    fn deinit(_: auto);
    fn addContent(_: auto, mt: MediaTypeSpec);
    fn addHeader(_: auto, hdr: HeaderSpec);
    fn addLink(_: auto, link: LinkSpec);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class ResponsesMap {
    items: []ResponseSpec,
    fn new(): ResponsesMap;
    fn deinit(_: auto);
    fn add(_: auto, resp: ResponseSpec, diags: &mut DiagnosticBag);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export enum HttpMethod {
    Get,
    Post,
    Put,
    Delete,
    Options,
    Head,
    Patch,
    Trace,
    Connect
}

export fn httpMethodName(m: HttpMethod): string;
export fn parseHttpMethod(raw: string): HttpMethod?;
export fn formatPathIdent(fn_name: string, out: &mut TextBuf);
export fn extractPathTemplateParams(template: string): []string;
export class SecurityRequirementSpec {
    scheme_name: string,
    scopes: []string,
    fn new(scheme_name: string): SecurityRequirementSpec;
    fn deinit(_: auto);
    fn addScope(_: auto, scope: string);
    fn emitJson(out: &mut TextBuf);
}

export class OperationSpec {
    method: HttpMethod,
    path_template: string,
    context_path: string,
    operation_id: string,
    summary: string,
    description: string,
    deprecated: bool,
    tags: []string,
    parameters: []ParameterSpec,
    request_body: RequestBodySpec?,
    responses: ResponsesMap,
    security: []SecurityRequirementSpec,
    fn new(method: HttpMethod, path_template: string, operation_id: string): OperationSpec;
    fn deinit(_: auto);
    fn addTag(_: auto, tag: string);
    fn addParameter(_: auto, p: ParameterSpec);
    fn addResponse(_: auto, resp: ResponseSpec, diags: &mut DiagnosticBag);
    fn addSecurity(_: auto, sec: SecurityRequirementSpec);
    fn fullPath(out: &mut TextBuf);
    fn validate(diags: &mut DiagnosticBag): bool;
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export enum OpenApiVersion {
    V3_0_3,
    V3_1_0
}

export fn openApiVersionString(v: OpenApiVersion): string;
export class ContactSpec {
    name: string,
    email: string,
    url: string,
    fn new(name: string, email: string, url: string): ContactSpec;
    fn empty(): ContactSpec;
    fn parseAuthor(author: string): ContactSpec;
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
}

export class LicenseSpec {
    name: string,
    identifier: string,
    url: string,
    fn spdx(name: string, identifier: string): LicenseSpec;
    fn empty(): LicenseSpec;
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
}

export class InfoSpec {
    title: string,
    version: string,
    description: string,
    terms_of_service: string,
    contact: ContactSpec,
    license: LicenseSpec,
    fn new(title: string, version: string): InfoSpec;
    fn emitJson(out: &mut TextBuf);
}

export class ServerVariableSpec {
    name: string,
    default_value: string,
    description: string,
    enum_values: []string,
    fn new(name: string, default_value: string, description: string): ServerVariableSpec;
    fn deinit(_: auto);
    fn addEnumValue(_: auto, val: string);
    fn emitJson(out: &mut TextBuf);
}

export class ServerSpec {
    url: string,
    description: string,
    variables: []ServerVariableSpec,
    fn new(url: string, description: string): ServerSpec;
    fn deinit(_: auto);
    fn addVariable(_: auto, v: ServerVariableSpec);
    fn emitJson(out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class TagSpec {
    name: string,
    description: string,
    external_docs_url: string,
    external_docs_desc: string,
    fn new(name: string, description: string): TagSpec;
    fn emitJson(out: &mut TextBuf);
}

export enum SecuritySchemeKind {
    ApiKeyHeader,
    ApiKeyQuery,
    ApiKeyCookie,
    HttpBearer,
    HttpBasic,
    OpenIdConnect
}

export class SecuritySchemeSpec {
    key: string,
    kind: SecuritySchemeKind,
    param_name: string,
    bearer_format: string,
    openid_connect_url: string,
    description: string,
    fn bearerJwt(key: string): SecuritySchemeSpec;
    fn apiKeyHeader(key: string, header_name: string): SecuritySchemeSpec;
    fn emitJson(out: &mut TextBuf);
}

export class OpenApiDocument {
    version: OpenApiVersion,
    info: InfoSpec,
    servers: []ServerSpec,
    tags: []TagSpec,
    operations: []OperationSpec,
    struct_schemas: []ComponentSchemaSpec,
    enum_schemas: []EnumSchemaSpec,
    component_responses: []ResponseSpec,
    security_schemes: []SecuritySchemeSpec,
    global_security: []SecurityRequirementSpec,
    fn new(title: string, version: string): OpenApiDocument;
    fn deinit(_: auto);
    fn addServer(_: auto, srv: ServerSpec);
    fn addTag(_: auto, tag: TagSpec);
    fn addOperation(_: auto, op: OperationSpec);
    fn addStructSchema(_: auto, sc: ComponentSchemaSpec);
    fn addEnumSchema(_: auto, ec: EnumSchemaSpec);
    fn addComponentResponse(_: auto, r: ResponseSpec);
    fn addSecurityScheme(_: auto, ss: SecuritySchemeSpec);
    fn addGlobalSecurity(_: auto, sec: SecurityRequirementSpec);
    fn emitJson(out: &mut TextBuf, diags: &mut DiagnosticBag): []string;
}

export enum FrameworkKind {
    Generic,
    Axum,
    ActixWeb,
    Rocket
}

export enum ExtractorArgKind {
    PathParam,
    QueryParam,
    HeaderParam,
    CookieParam,
    JsonBody,
    FormBody,
    MultipartBody,
    BytesBody,
    TextBody,
    IgnoredState
}

export class ExtractedArg {
    name: string,
    inner_type: string,
    kind: ExtractorArgKind,
    required: bool,
    fn new(name: string, inner_type: string, kind: ExtractorArgKind, required: bool): ExtractedArg;
    fn toParameterIn(): ParameterIn?;
}

export fn normalizeAxumPath(axum_path: string, out: &mut TextBuf);
export fn normalizeRocketPath(rocket_path: string, path_out: &mut TextBuf, query_params_out: &mut []string);
export fn classifyHandlerArg(framework: FrameworkKind, arg_name: string, raw_type: string): ExtractedArg;
export fn isValidActixRouteAttr(attr_name: string): bool;
export fn isValidRocketRouteAttr(attr_name: string): bool;
export fn extractAutoResponseType(return_type: string): string;
export enum TokenKind {
    Ident,
    StringLit,
    IntLit,
    LParen,
    RParen,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    LAngle,
    RAngle,
    Comma,
    Colon,
    ColonColon,
    Semi,
    Eq,
    Hash,
    Bang,
    Arrow,
    Dot,
    Question,
    Slash,
    Other,
    Eof
}

export class Token {
    kind: TokenKind,
    text: string,
    start: usize,
    end: usize,
    line: usize,
    col: usize,
    fn eof(pos: usize, line: usize, col: usize): Token;
}

export class AttrLexer {
    src: string,
    pos: usize,
    line: usize,
    col: usize,
    fn new(src: string): AttrLexer;
    fn isAtEnd(): bool;
    fn peek(): u8;
    fn peekAt(offset: usize): u8;
    fn advance(_: auto): u8;
    fn skipWhitespaceAndComments(_: auto);
    fn nextToken(_: auto): Token;
    fn tokenizeAll(_: auto): []Token;
}

export class ParsedAttribute {
    name: string,
    body: string,
    fn new(name: string, body: string): ParsedAttribute;
}

export fn parseLeadingAttributes(src: string, toks: &[]Token, idx: &mut usize): []ParsedAttribute;
export fn parseStructToSchema(src: string, diags: &mut DiagnosticBag): ComponentSchemaSpec?;
export fn parseEnumToSchema(src: string, diags: &mut DiagnosticBag): EnumSchemaSpec?;
export fn rustSchemaTypePath(kind: SchemaTypeKind): string;
export fn rustHttpMethodPath(method_lower: string): string;
export fn emitTypeBuilderExpr(raw_type: string, out: &mut TextBuf);
export fn emitToSchemaImpl(spec: ComponentSchemaSpec, out: &mut TextBuf);
export fn emitPathImpl(op: OperationSpec, out: &mut TextBuf);
export fn emitOpenApiImpl(doc_struct_name: string, doc: OpenApiDocument, out: &mut TextBuf);
export class ValidationReport {
    schema_count: usize,
    operation_count: usize,
    unresolved_ref_count: usize,
    duplicate_operation_id_count: usize,
    missing_security_scheme_count: usize,
    missing_server_var_count: usize,
    is_valid: bool,
    fn empty(): ValidationReport;
}

export fn hasRegisteredSchema(doc: OpenApiDocument, name: string): bool;
export fn hasSecurityScheme(doc: OpenApiDocument, key: string): bool;
export fn validateOpenApiDocument(doc: OpenApiDocument, diags: &mut DiagnosticBag): ValidationReport;
export enum BreakingChangeKind {
    EndpointRemoved,
    SchemaRemoved,
    RequiredFieldAdded,
    FieldRemoved,
    FieldTypeChanged
}

export class ApiChangeItem {
    kind: BreakingChangeKind,
    subject: string,
    detail: string,
}

export fn diffOpenApiDocuments(old_doc: OpenApiDocument, new_doc: OpenApiDocument): []ApiChangeItem;
export enum StatusClass {
    Informational,
    Success,
    Redirection,
    ClientError,
    ServerError
}

export class HttpStatusInfo {
    code: u16,
    code_str: string,
    const_name: string,
    reason: string,
    class: StatusClass,
    allows_body: bool,
}

export fn lookupHttpStatus(code: u16): HttpStatusInfo?;
export class ParsedMimeType {
    top_type: string,
    subtype: string,
    suffix: string,
    valid: bool,
    fn parse(raw: string): ParsedMimeType;
    fn isJson(): bool;
    fn isXml(): bool;
    fn isMultipart(): bool;
}

export class OAuthFlowSpec {
    flow_kind: string,
    authorization_url: string,
    token_url: string,
    refresh_url: string,
    scope_names: []string,
    scope_descs: []string,
    fn authorizationCode(auth_url: string, token_url: string): OAuthFlowSpec;
    fn clientCredentials(token_url: string): OAuthFlowSpec;
    fn implicitFlow(auth_url: string): OAuthFlowSpec;
    fn passwordFlow(token_url: string): OAuthFlowSpec;
    fn deinit(_: auto);
    fn addScope(_: auto, name: string, desc: string);
    fn setRefreshUrl(_: auto, url: string);
    fn emitJson(out: &mut TextBuf);
}

export class ObjectSchemaBuilder {
    schema_type: SchemaTypeKind,
    format: KnownFormat,
    title: string,
    description: string,
    default_val: string,
    example_val: string,
    nullable: bool,
    read_only: bool,
    write_only: bool,
    deprecated: bool,
    prop_names: []string,
    prop_schemas: []string,
    required_fields: []string,
    validation: ValidationConstraints,
    xml: XmlAttr,
    extensions: []SchemaExtension,
    fn new(): ObjectSchemaBuilder;
    fn deinit(_: auto);
    fn schemaType(_: auto, kind: SchemaTypeKind);
    fn formatKind(_: auto, fmt: KnownFormat);
    fn withTitle(_: auto, t: string);
    fn withDescription(_: auto, d: string);
    fn withDefault(_: auto, v: string);
    fn withExample(_: auto, v: string);
    fn setNullable(_: auto, b: bool);
    fn setReadOnly(_: auto, b: bool);
    fn setWriteOnly(_: auto, b: bool);
    fn setDeprecated(_: auto, b: bool);
    fn setMinimum(_: auto, v: i64);
    fn setMaximum(_: auto, v: i64);
    fn setMinLength(_: auto, v: usize);
    fn setMaxLength(_: auto, v: usize);
    fn setPattern(_: auto, p: string);
    fn setXml(_: auto, x: XmlAttr);
    fn addProperty(_: auto, name: string, schema_json: string);
    fn addRequired(_: auto, name: string);
    fn addExtension(_: auto, key: string, val_json: string);
    fn emitJson(out: &mut TextBuf);
}

export class ArraySchemaBuilder {
    item_schema_json: string,
    title: string,
    description: string,
    min_items: usize?,
    max_items: usize?,
    unique_items: bool,
    nullable: bool,
    fn new(item_schema_json: string): ArraySchemaBuilder;
    fn withTitle(_: auto, t: string);
    fn withDescription(_: auto, d: string);
    fn setMinItems(_: auto, n: usize);
    fn setMaxItems(_: auto, n: usize);
    fn setUniqueItems(_: auto, b: bool);
    fn setNullable(_: auto, b: bool);
    fn emitJson(out: &mut TextBuf);
}

export enum CompositionKind {
    OneOf,
    AllOf,
    AnyOf
}

export class CompositeSchemaBuilder {
    kind: CompositionKind,
    title: string,
    description: string,
    items_json: []string,
    discriminator: DiscriminatorSpec?,
    fn oneOf(): CompositeSchemaBuilder;
    fn allOf(): CompositeSchemaBuilder;
    fn anyOf(): CompositeSchemaBuilder;
    fn deinit(_: auto);
    fn addItem(_: auto, schema_json: string);
    fn setTitle(_: auto, t: string);
    fn setDescription(_: auto, d: string);
    fn setDiscriminator(_: auto, disc: DiscriminatorSpec);
    fn keyword(): string;
    fn emitJson(out: &mut TextBuf);
}

export class OpenApiBuilder {
    doc: OpenApiDocument,
    fn new(title: string, api_version: string): OpenApiBuilder;
    fn deinit(_: auto);
    fn version(_: auto, v: OpenApiVersion);
    fn description(_: auto, desc: string);
    fn termsOfService(_: auto, tos: string);
    fn contact(_: auto, c: ContactSpec);
    fn license(_: auto, l: LicenseSpec);
    fn server(_: auto, srv: ServerSpec);
    fn tag(_: auto, t: TagSpec);
    fn operation(_: auto, op: OperationSpec);
    fn schema(_: auto, sc: ComponentSchemaSpec);
    fn securityScheme(_: auto, ss: SecuritySchemeSpec);
    fn security(_: auto, sec: SecurityRequirementSpec);
    fn buildJson(out: &mut TextBuf, diags: &mut DiagnosticBag): []string;
}

export class TypeCatalogEntry {
    rust_name: string,
    schema_type: SchemaTypeKind,
    format: KnownFormat,
    has_min: bool,
    min_val: i64,
    has_max: bool,
    max_val: i64,
    example: string,
    description: string,
}

export fn lookupTypeCatalog(type_name: string): TypeCatalogEntry?;
export fn emitCatalogEntryJson(entry: TypeCatalogEntry, out: &mut TextBuf);
export class NestConfig {
    path_prefix: string,
    tag_override: string,
    override_existing_schemas: bool,
    fn new(path_prefix: string): NestConfig;
}

export fn joinOpenApiPaths(prefix: string, child_path: string, out: &mut TextBuf);
export class MergeStats {
    paths_merged: usize,
    tags_merged: usize,
    servers_merged: usize,
    security_schemes_merged: usize,
    conflicts: usize,
    fn zero(): MergeStats;
}

export fn mergeDocumentMetadata(parent: &mut OpenApiDocument, child: OpenApiDocument, diags: &mut DiagnosticBag): MergeStats;
export fn mangleGenericSchemaName(base_name: string, type_args: &[]string, out: &mut TextBuf);
export fn formatPrettyJson(compact_json: string, indent_step: usize, out: &mut TextBuf);
export fn downgradeNullableTo30(json_31: string, out: &mut TextBuf);
export fn verifyBalancedJson(json_str: string): bool;
export enum JsonKind {
    Null,
    Bool,
    Int,
    String,
    Array,
    Object
}

export class JsonMember {
    key: string,
    value_idx: usize,
}

export class JsonNode {
    kind: JsonKind,
    bool_val: bool,
    int_val: i64,
    str_val: string,
    array_items: []usize,
    object_members: []JsonMember,
    fn nullNode(): JsonNode;
    fn boolNode(v: bool): JsonNode;
    fn intNode(v: i64): JsonNode;
    fn strNode(v: string): JsonNode;
    fn arrayNode(): JsonNode;
    fn objectNode(): JsonNode;
    fn deinit(_: auto);
}

export class JsonDoc {
    nodes: []JsonNode,
    root: usize,
    valid: bool,
    error_pos: usize,
    fn new(): JsonDoc;
    fn deinit(_: auto);
    fn allocNode(_: auto, node: JsonNode): usize;
    fn objectGet(obj_idx: usize, key: string): usize?;
    fn objectSet(_: auto, obj_idx: usize, key: string, val_idx: usize);
    fn arrayPush(_: auto, arr_idx: usize, val_idx: usize);
    fn resolvePointer(pointer: string): usize?;
    fn serializeNode(idx: usize, out: &mut TextBuf);
    fn parse(src: string): JsonDoc;
}

export fn isValidUuid(s: string): bool;
export fn isValidUlid(s: string): bool;
export fn isValidDate(s: string): bool;
export fn isValidTime(s: string): bool;
export fn isValidDateTime(s: string): bool;
export fn isValidIpv4(s: string): bool;
export fn isValidIpv6(s: string): bool;
export fn isValidEmail(s: string): bool;
export fn isValidUri(s: string): bool;
export fn isValidHostname(s: string): bool;
export fn isValidJsonPointer(s: string): bool;
export fn validateStringFormat(val: string, fmt: KnownFormat): bool;
export fn validateStringConstraints(val: string, vc: ValidationConstraints): bool;
export fn validateIntConstraints(val: i64, vc: ValidationConstraints): bool;
export fn yamlNeedsQuoting(s: string): bool;
export fn pushYamlScalar(s: string, out: &mut TextBuf);
export fn convertJsonToYaml(json_str: string, out: &mut TextBuf): bool;
export enum LintSeverity {
    Error,
    Warning,
    Info
}

export class LintFinding {
    rule_id: string,
    severity: LintSeverity,
    path: string,
    message: string,
}

export class LintReport {
    findings: []LintFinding,
    error_count: usize,
    warning_count: usize,
    info_count: usize,
    fn empty(): LintReport;
    fn deinit(_: auto);
    fn add(_: auto, rule_id: string, sev: LintSeverity, path: string, message: string);
    fn len(): usize;
    fn isClean(): bool;
}

export fn lintOpenApiDocument(doc: OpenApiDocument): LintReport;
export class ParsedPathAttr {
    method: HttpMethod,
    has_method: bool,
    path: string,
    context_path: string,
    operation_id: string,
    tag: string,
    summary: string,
    description: string,
    deprecated: bool,
    request_body_type: string,
    request_body_content_type: string,
    request_body_desc: string,
    param_specs: []string,
    response_specs: []string,
    security_specs: []string,
    fn empty(): ParsedPathAttr;
    fn deinit(_: auto);
    fn parse(body: string, diags: &mut DiagnosticBag): ParsedPathAttr;
    fn toOperationSpec(fn_name: string, diags: &mut DiagnosticBag): OperationSpec;
}

export fn parseResponseTuple(raw: string): ResponseSpec;
export class ParsedOpenApiAttr {
    version: OpenApiVersion,
    paths: []string,
    component_schemas: []string,
    component_responses: []string,
    modifiers: []string,
    tags: []string,
    servers: []string,
    nest_paths: []string,
    nest_apis: []string,
    title: string,
    api_version: string,
    description: string,
    fn empty(): ParsedOpenApiAttr;
    fn deinit(_: auto);
    fn parse(body: string, diags: &mut DiagnosticBag): ParsedOpenApiAttr;
}

export class ParsedIntoParamsAttr {
    names: []string,
    style: ParameterStyle,
    parameter_in: ParameterIn,
    rename_all: RenameRule,
    fn empty(): ParsedIntoParamsAttr;
    fn deinit(_: auto);
    fn parse(body: string, diags: &mut DiagnosticBag): ParsedIntoParamsAttr;
}

export class AttrKeywordMeta {
    keyword: string,
    macro_scope: string,
    doc: string,
    required: bool,
}

export fn lookupAttrKeyword(macro_scope: string, keyword: string): AttrKeywordMeta?;
export enum RuntimeExprKind {
    Url,
    Method,
    StatusCode,
    RequestHeader,
    RequestQuery,
    RequestPath,
    RequestBody,
    ResponseHeader,
    ResponseBody,
    Invalid
}

export class RuntimeExpression {
    raw: string,
    kind: RuntimeExprKind,
    target_name: string,
    json_pointer: string,
    fn parse(raw: string): RuntimeExpression;
    fn isValid(): bool;
}

export class PathItemSpec {
    path_template: string,
    summary: string,
    description: string,
    operations: []OperationSpec,
    shared_parameters: []ParameterSpec,
    fn new(path_template: string): PathItemSpec;
    fn deinit(_: auto);
    fn addOperation(_: auto, op: OperationSpec);
    fn addSharedParameter(_: auto, p: ParameterSpec);
    fn hasMethod(m: HttpMethod): bool;
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class WebhookSpec {
    event_name: string,
    item: PathItemSpec,
    fn new(event_name: string): WebhookSpec;
    fn deinit(_: auto);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class CallbackSpec {
    name: string,
    url_expression: string,
    item: PathItemSpec,
    fn new(name: string, url_expression: string): CallbackSpec;
    fn deinit(_: auto);
    fn emitJson(refs_out: &mut []string, out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export class SchemaEdge {
    from_idx: usize,
    to_idx: usize,
    via_field: string,
    is_optional: bool,
}

export class SchemaGraphNode {
    name: string,
    is_enum: bool,
    in_degree: usize,
    out_degree: usize,
}

export class SchemaGraph {
    nodes: []SchemaGraphNode,
    edges: []SchemaEdge,
    fn new(): SchemaGraph;
    fn deinit(_: auto);
    fn findNode(name: string): usize?;
    fn addNode(_: auto, name: string, is_enum: bool): usize;
    fn addDependency(_: auto, from_name: string, to_name: string, via_field: string, is_optional: bool);
    fn collectTransitiveDeps(root_name: string): []string;
    fn hasCycle(): bool;
    fn nodeCount(): usize;
    fn edgeCount(): usize;
}

export class MimeMeta {
    essence: string,
    extension: string,
    description: string,
    is_textual: bool,
    is_binary: bool,
}

export fn lookupMimeMeta(essence: string): MimeMeta?;
export fn mimeForExtension(ext: string): string;
export class ExampleAttr {
    value: string,
    present: bool,
    fn empty(): ExampleAttr;
    fn of(val: string): ExampleAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class DefaultAttr {
    value: string,
    present: bool,
    fn empty(): DefaultAttr;
    fn of(val: string): DefaultAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class FormatAttr {
    value: string,
    present: bool,
    fn empty(): FormatAttr;
    fn of(val: string): FormatAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class MinimumAttr {
    value: i64,
    present: bool,
    fn empty(): MinimumAttr;
    fn of(val: i64): MinimumAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class MaximumAttr {
    value: i64,
    present: bool,
    fn empty(): MaximumAttr;
    fn of(val: i64): MaximumAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class MinLengthAttr {
    value: usize,
    present: bool,
    fn empty(): MinLengthAttr;
    fn of(val: usize): MinLengthAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class MaxLengthAttr {
    value: usize,
    present: bool,
    fn empty(): MaxLengthAttr;
    fn of(val: usize): MaxLengthAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export class PatternAttr {
    value: string,
    present: bool,
    fn empty(): PatternAttr;
    fn of(val: string): PatternAttr;
    fn keyword(): string;
    fn jsonKey(): string;
    fn isPresent(): bool;
    fn emitBuilderCall(out: &mut TextBuf);
    fn emitJsonField(out: &mut TextBuf, has_prev: &mut bool);
}

export enum DeriveResponseShape {
    NamedStruct,
    UnnamedStruct,
    UnitStruct,
    Enum
}

export class ToResponseDeriveSpec {
    ident: string,
    shape: DeriveResponseShape,
    description: string,
    content_type: string,
    body_type: string,
    example_json: string,
    headers: []HeaderSpec,
    examples: []ExampleSpec,
    fn namedStruct(ident: string, description: string): ToResponseDeriveSpec;
    fn unnamedStruct(ident: string, inner_type: string, description: string): ToResponseDeriveSpec;
    fn unitStruct(ident: string, description: string): ToResponseDeriveSpec;
    fn deinit(_: auto);
    fn addHeader(_: auto, hdr: HeaderSpec);
    fn addExample(_: auto, ex: ExampleSpec);
    fn toResponseSpec(status: string): ResponseSpec;
    fn emitDeriveCode(out: &mut TextBuf);
}

export class IntoResponseVariant {
    variant_name: string,
    status: string,
    description: string,
    content_type: string,
    body_type: string,
    headers: []HeaderSpec,
    fn new(variant_name: string, status: string, description: string, body_type: string): IntoResponseVariant;
    fn deinit(_: auto);
}

export class IntoResponsesDeriveSpec {
    ident: string,
    variants: []IntoResponseVariant,
    fn new(ident: string): IntoResponsesDeriveSpec;
    fn deinit(_: auto);
    fn addVariant(_: auto, v: IntoResponseVariant);
    fn emitDeriveCode(out: &mut TextBuf, diags: &mut DiagnosticBag);
}

export fn emitIntoParamsDeriveCode(spec: IntoParamsSpec, out: &mut TextBuf);
export fn mapTypeToCp(raw_type: string, out: &mut TextBuf);
export fn mapTypeToTs(raw_type: string, out: &mut TextBuf);
export fn emitCpStructFromSchema(spec: ComponentSchemaSpec, out: &mut TextBuf);
export fn emitTsInterfaceFromSchema(spec: ComponentSchemaSpec, out: &mut TextBuf);
export fn emitTsEnumFromSchema(spec: EnumSchemaSpec, out: &mut TextBuf);
export fn emitAllTsDefinitions(doc: OpenApiDocument, out: &mut TextBuf);
export class OpenApiFieldSpec {
    field_name: string,
    object_scope: string,
    value_type: string,
    required: bool,
    min_version: string,
    description: string,
}

export fn lookupOpenApiFieldSpec(object_scope: string, field_name: string): OpenApiFieldSpec?;
export fn requiresOpenApi31(object_scope: string, field_name: string): bool;
export class AxumPathExtractor {
    arg_name: string,
    inner_type: string,
    required: bool,
    fn new(arg_name: string, inner_type: string): AxumPathExtractor;
    fn frameworkName(): string;
    fn rustExtractorPath(): string;
    fn openApiLocation(): string;
    fn defaultContentType(): string;
    fn isRequestBody(): bool;
    fn isIgnored(): bool;
    fn summaryDoc(): string;
    fn toParameterIn(): ParameterIn?;
    fn emitSummary(out: &mut TextBuf);
}

export class AxumJsonExtractor {
    arg_name: string,
    inner_type: string,
    required: bool,
    fn new(arg_name: string, inner_type: string): AxumJsonExtractor;
    fn frameworkName(): string;
    fn rustExtractorPath(): string;
    fn openApiLocation(): string;
    fn defaultContentType(): string;
    fn isRequestBody(): bool;
    fn isIgnored(): bool;
    fn summaryDoc(): string;
    fn toParameterIn(): ParameterIn?;
    fn emitSummary(out: &mut TextBuf);
}

export class ActixPathExtractor {
    arg_name: string,
    inner_type: string,
    required: bool,
    fn new(arg_name: string, inner_type: string): ActixPathExtractor;
    fn frameworkName(): string;
    fn rustExtractorPath(): string;
    fn openApiLocation(): string;
    fn defaultContentType(): string;
    fn isRequestBody(): bool;
    fn isIgnored(): bool;
    fn summaryDoc(): string;
    fn toParameterIn(): ParameterIn?;
    fn emitSummary(out: &mut TextBuf);
}

export class RocketJsonExtractor {
    arg_name: string,
    inner_type: string,
    required: bool,
    fn new(arg_name: string, inner_type: string): RocketJsonExtractor;
    fn frameworkName(): string;
    fn rustExtractorPath(): string;
    fn openApiLocation(): string;
    fn defaultContentType(): string;
    fn isRequestBody(): bool;
    fn isIgnored(): bool;
    fn summaryDoc(): string;
    fn toParameterIn(): ParameterIn?;
    fn emitSummary(out: &mut TextBuf);
}

export class RegisteredRoute {
    framework: FrameworkKind,
    method: HttpMethod,
    raw_path: string,
    openapi_path: string,
    handler_name: string,
}

export class FrameworkRouteTable {
    routes: []RegisteredRoute,
    fn new(): FrameworkRouteTable;
    fn deinit(_: auto);
    fn register(_: auto, fw: FrameworkKind, method: HttpMethod, raw_path: string, handler_name: string): bool;
    fn len(): usize;
}

export class InfoBuilder {
    title: string,
    version: string,
    description: string,
    terms_of_service: string,
    summary: string,
    fn new(): InfoBuilder;
    fn withTitle(_: auto, val: string);
    fn withVersion(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn withTermsOfService(_: auto, val: string);
    fn withSummary(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class ServerBuilder {
    url: string,
    description: string,
    fn new(): ServerBuilder;
    fn withUrl(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class TagBuilder {
    name: string,
    description: string,
    fn new(): TagBuilder;
    fn withName(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class HeaderBuilder {
    description: string,
    schema_ref: string,
    fn new(): HeaderBuilder;
    fn withDescription(_: auto, val: string);
    fn withSchemaRef(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class LinkBuilder {
    operation_ref: string,
    operation_id: string,
    description: string,
    request_body: string,
    fn new(): LinkBuilder;
    fn withOperationRef(_: auto, val: string);
    fn withOperationId(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn withRequestBody(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class ResponseBuilder {
    status: string,
    description: string,
    content_type: string,
    schema_ref: string,
    fn new(): ResponseBuilder;
    fn withStatus(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn withContentType(_: auto, val: string);
    fn withSchemaRef(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class ParameterBuilder {
    name: string,
    param_in: string,
    description: string,
    style: string,
    fn new(): ParameterBuilder;
    fn withName(_: auto, val: string);
    fn withParamIn(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn withStyle(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class OperationBuilder {
    operation_id: string,
    summary: string,
    description: string,
    tag: string,
    fn new(): OperationBuilder;
    fn withOperationId(_: auto, val: string);
    fn withSummary(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn withTag(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class XmlBuilder {
    name: string,
    namespace: string,
    prefix: string,
    fn new(): XmlBuilder;
    fn withName(_: auto, val: string);
    fn withNamespace(_: auto, val: string);
    fn withPrefix(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class SecuritySchemeBuilder {
    scheme_type: string,
    scheme: string,
    bearer_format: string,
    param_in: string,
    param_name: string,
    description: string,
    fn new(): SecuritySchemeBuilder;
    fn withSchemeType(_: auto, val: string);
    fn withScheme(_: auto, val: string);
    fn withBearerFormat(_: auto, val: string);
    fn withParamIn(_: auto, val: string);
    fn withParamName(_: auto, val: string);
    fn withDescription(_: auto, val: string);
    fn isEmpty(): bool;
    fn emitJson(out: &mut TextBuf);
    fn emitRustCode(out: &mut TextBuf);
}

export class SpdxLicenseEntry {
    id: string,
    full_name: string,
    url: string,
    osi_approved: bool,
    permissive: bool,
}

export fn lookupSpdxLicense(id: string): SpdxLicenseEntry?;
export class CargoPkgMetadata {
    pkg_name: string,
    pkg_version: string,
    pkg_description: string,
    pkg_authors: string,
    pkg_license: string,
    pkg_repository: string,
    pkg_homepage: string,
    fn new(name: string, version: string): CargoPkgMetadata;
    fn toInfoSpec(): InfoSpec;
}

export class StandardHeaderMeta {
    name: string,
    value_type: string,
    description: string,
    is_request_header: bool,
    is_response_header: bool,
    fn toHeaderSpec(): HeaderSpec;
    fn emitJson(out: &mut TextBuf);
}

export fn lookupStandardHeader(name: string): StandardHeaderMeta?;
export class AuthorizationHeader {
    required: bool,
    deprecated: bool,
    custom_desc: string,
    fn new(): AuthorizationHeader;
    fn setRequired(_: auto, r: bool);
    fn setDeprecated(_: auto, d: bool);
    fn setDescription(_: auto, desc: string);
    fn headerName(): string;
    fn valueType(): string;
    fn toHeaderSpec(): HeaderSpec;
    fn emitJson(out: &mut TextBuf);
}

export class BearerJwtScheme {
    key: string,
    description: string,
    openid_url: string,
    fn new(key: string): BearerJwtScheme;
    fn setDescription(_: auto, d: string);
    fn setOpenIdUrl(_: auto, u: string);
    fn schemeType(): string;
    fn emitJson(out: &mut TextBuf);
}

export class ApiKeyHeaderScheme {
    key: string,
    description: string,
    openid_url: string,
    fn new(key: string): ApiKeyHeaderScheme;
    fn setDescription(_: auto, d: string);
    fn setOpenIdUrl(_: auto, u: string);
    fn schemeType(): string;
    fn emitJson(out: &mut TextBuf);
}

