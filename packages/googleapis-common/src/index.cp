// Source: npm/googleapis-common@9.4.0 (https://github.com/googleapis/google-cloud-node, Apache-2.0) | Upstream LOC: 1283 -> CP LOC: 1206 (94.0%)
export {
    GoogleApiError,
    isBrowser,
    HeaderEntry,
    ParamEntry,
    UserAgentDirective,
    SchemaParameter,
    SchemaMediaUpload,
    SchemaMethod,
    SchemaResource,
    Schema,
    MediaUploadInput,
    GlobalOptions,
    APIRequestParams,
    PreparedRequest,
    GaxiosResponse,
    GaxiosError,
} from "./schema.cp";

export {
    encodeWithSlashes,
    encodeWithoutSlashes,
    WildcardKind,
    TemplateWildcard,
    extractWildcards,
    expandUrlTemplate,
    serializeQueryParams,
    headersToClassicHeaders,
    formatUserAgent,
} from "./transcoding.cp";

export {
    PACKAGE_VERSION,
    getMissingParams,
    mergeGlobalOptions,
    generateBoundary,
    MultipartPayload,
    buildMultipartRelatedBody,
    createAPIRequest,
} from "./apirequest.cp";

export {
    DiscoveryOptions,
    Discovery,
    Endpoint,
    ApiVersionEntry,
    ApiIndex,
} from "./discovery.cp";

export {
    HTTP2_HEADER_METHOD,
    HTTP2_HEADER_PATH,
    HTTP2_HEADER_STATUS,
    HTTP2_HEADER_CONTENT_TYPE,
    HTTP2_HEADER_CONTENT_ENCODING,
    validateStatus,
    Http2Session,
    Http2SessionPool,
    buildHttp2Headers,
    AuthKind,
    AuthPlus,
} from "./http2.cp";
