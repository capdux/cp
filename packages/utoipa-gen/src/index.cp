// Source: crates.io/utoipa-gen@6.0.1 (https://github.com/juhaku/utoipa, MIT OR Apache-2.0) | Upstream LOC: 19723 -> CP LOC: 15933 (80.8%)
//
// Pure-CP port of `utoipa-gen` (crates.io/utoipa-gen@6.0.1):
// Complete OpenAPI 3.0.3 / 3.1.0 schema, parameter, response, path, webhook, callback,
// and document code generator featuring serde rename/tagging rules, JSON Schema validation,
// XML & discriminator metadata, RFC 6901 JSON AST/Pointer, YAML 1.2 serialization,
// Axum/Actix/Rocket route extractors, specification validator, linter, and DTO emitters.

export {
    TextBuf,
    strEq,
    strStartsWith,
    strEndsWith,
    strFind,
    strContains,
    trimAscii,
    isAsciiSpace,
    isAsciiUpper,
    isAsciiLower,
    isAsciiDigit,
    isAsciiIdentChar,
    toAsciiLower,
    toAsciiUpper,
    splitTopLevel,
    unquote,
    parseI64,
    parseUsize,
    convertToLowerCase,
    convertToUpperCase,
    convertToSnakeCase,
    convertToScreamingSnakeCase,
    convertToKebabCase,
    convertToScreamingKebabCase,
    convertToCamelCase,
    convertToPascalCase,
    CommentAttributes,
} from "./text_buf.cp";

export {
    DiagnosticLevel,
    SuggestionKind,
    UtoipaErrorCode,
    errorCodeTag,
    errorCodeMessage,
    DiagSpan,
    Diagnostic,
    DiagnosticBag,
} from "./diagnostics.cp";

export {
    SchemaTypeKind,
    schemaTypeKindName,
    parseSchemaTypeKind,
    KnownFormat,
    knownFormatName,
    parseKnownFormat,
    ResolvedSchemaType,
    stripTypePathPrefix,
    isKnownPrimitiveName,
    resolveTypeName,
    GenericWrapperKind,
    ParsedTypeTree,
} from "./schema_type.cp";

export {
    RenameRule,
    parseRenameRule,
    applyRenameRule,
    SerdeEnumRepr,
    SerdeContainer,
    SerdeValue,
    findAssignPos,
} from "./serde_attrs.cp";

export {
    SchemaExtension,
    ValidationConstraints,
    SchemaFeatures,
} from "./features_validation.cp";

export {
    XmlAttr,
    DiscriminatorMapping,
    DiscriminatorSpec,
    EnumVariantKind,
    VariantFieldSpec,
    EnumVariantSpec,
    EnumSchemaSpec,
    emitSimpleTypeRef,
} from "./schema_xml_enum.cp";

export {
    StructStyle,
    FieldSpec,
    emitTypeSchemaJson,
    recordUniqueRef,
    ComponentSchemaSpec,
} from "./component_schema.cp";

export {
    ParameterIn,
    parameterInName,
    parseParameterIn,
    ParameterStyle,
    parameterStyleName,
    parseParameterStyle,
    isStyleValidForLocation,
    ParameterSpec,
    IntoParamsSpec,
} from "./into_params.cp";

export {
    ExampleSpec,
    EncodingSpec,
    inferDefaultContentType,
    MediaTypeSpec,
    RequestBodySpec,
} from "./path_media_body.cp";

export {
    normalizeStatusCode,
    HeaderSpec,
    LinkParameter,
    LinkSpec,
    ResponseSpec,
    ResponsesMap,
} from "./path_response.cp";

export {
    HttpMethod,
    httpMethodName,
    parseHttpMethod,
    formatPathIdent,
    extractPathTemplateParams,
    SecurityRequirementSpec,
    OperationSpec,
} from "./path_operation.cp";

export {
    OpenApiVersion,
    openApiVersionString,
    ContactSpec,
    LicenseSpec,
    InfoSpec,
    ServerVariableSpec,
    ServerSpec,
    TagSpec,
    SecuritySchemeKind,
    SecuritySchemeSpec,
    OpenApiDocument,
} from "./openapi_info_server.cp";

export {
    FrameworkKind,
    ExtractorArgKind,
    ExtractedArg,
    normalizeAxumPath,
    normalizeRocketPath,
    classifyHandlerArg,
    isValidActixRouteAttr,
    isValidRocketRouteAttr,
    extractAutoResponseType,
} from "./ext_frameworks.cp";

export {
    TokenKind,
    Token,
    AttrLexer,
    ParsedAttribute,
    parseLeadingAttributes,
    parseStructToSchema,
    parseEnumToSchema,
} from "./attr_lexer.cp";

export {
    rustSchemaTypePath,
    rustHttpMethodPath,
    emitTypeBuilderExpr,
    emitToSchemaImpl,
    emitPathImpl,
    emitOpenApiImpl,
} from "./codegen_builders.cp";

export {
    ValidationReport,
    hasRegisteredSchema,
    hasSecurityScheme,
    validateOpenApiDocument,
    BreakingChangeKind,
    ApiChangeItem,
    diffOpenApiDocuments,
} from "./validator.cp";

export {
    StatusClass,
    HttpStatusInfo,
    lookupHttpStatus,
    ParsedMimeType,
} from "./http_status_mime.cp";

export {
    OAuthFlowSpec,
    ObjectSchemaBuilder,
    ArraySchemaBuilder,
    CompositionKind,
    CompositeSchemaBuilder,
    OpenApiBuilder,
} from "./openapi_builders.cp";

export {
    TypeCatalogEntry,
    lookupTypeCatalog,
    emitCatalogEntryJson,
} from "./schema_catalog.cp";

export {
    NestConfig,
    joinOpenApiPaths,
    MergeStats,
    mergeDocumentMetadata,
    mangleGenericSchemaName,
} from "./openapi_merge.cp";

export {
    formatPrettyJson,
    downgradeNullableTo30,
    verifyBalancedJson,
} from "./openapi_compat.cp";

export {
    JsonKind,
    JsonMember,
    JsonNode,
    JsonDoc,
} from "./json_ast.cp";

export {
    isValidUuid,
    isValidUlid,
    isValidDate,
    isValidTime,
    isValidDateTime,
    isValidIpv4,
    isValidIpv6,
    isValidEmail,
    isValidUri,
    isValidHostname,
    isValidJsonPointer,
    validateStringFormat,
    validateStringConstraints,
    validateIntConstraints,
} from "./schema_validators.cp";

export {
    yamlNeedsQuoting,
    pushYamlScalar,
    convertJsonToYaml,
} from "./yaml_emitter.cp";

export {
    LintSeverity,
    LintFinding,
    LintReport,
    lintOpenApiDocument,
} from "./openapi_lint.cp";

export {
    ParsedPathAttr,
    parseResponseTuple,
    ParsedOpenApiAttr,
    ParsedIntoParamsAttr,
    AttrKeywordMeta,
    lookupAttrKeyword,
} from "./attr_macro_parsers.cp";

export {
    RuntimeExprKind,
    RuntimeExpression,
    PathItemSpec,
    WebhookSpec,
    CallbackSpec,
} from "./openapi_webhooks_callbacks.cp";

export {
    SchemaEdge,
    SchemaGraphNode,
    SchemaGraph,
} from "./schema_graph.cp";

export {
    MimeMeta,
    lookupMimeMeta,
    mimeForExtension,
} from "./mime_registry.cp";

export {
    ExampleAttr,
    DefaultAttr,
    FormatAttr,
    MinimumAttr,
    MaximumAttr,
    MinLengthAttr,
    MaxLengthAttr,
    PatternAttr,
} from "./feature_attrs_catalog.cp";

export {
    DeriveResponseShape,
    ToResponseDeriveSpec,
    IntoResponseVariant,
    IntoResponsesDeriveSpec,
    emitIntoParamsDeriveCode,
} from "./derive_responses_params.cp";

export {
    mapTypeToCp,
    mapTypeToTs,
    emitCpStructFromSchema,
    emitTsInterfaceFromSchema,
    emitTsEnumFromSchema,
    emitAllTsDefinitions,
} from "./codegen_client_models.cp";

export {
    OpenApiFieldSpec,
    lookupOpenApiFieldSpec,
    requiresOpenApi31,
} from "./openapi_spec_tables.cp";

export {
    AxumPathExtractor,
    AxumJsonExtractor,
    ActixPathExtractor,
    RocketJsonExtractor,
    RegisteredRoute,
    FrameworkRouteTable,
} from "./framework_route_parsers.cp";

export {
    InfoBuilder,
    ServerBuilder,
    TagBuilder,
    HeaderBuilder,
    LinkBuilder,
    ResponseBuilder,
    ParameterBuilder,
    OperationBuilder,
    XmlBuilder,
    SecuritySchemeBuilder,
} from "./openapi_builders_ext.cp";

export {
    SpdxLicenseEntry,
    lookupSpdxLicense,
    CargoPkgMetadata,
} from "./cargo_spdx_info.cp";

export {
    StandardHeaderMeta,
    lookupStandardHeader,
    AuthorizationHeader,
    BearerJwtScheme,
    ApiKeyHeaderScheme,
} from "./security_oauth_presets.cp";
