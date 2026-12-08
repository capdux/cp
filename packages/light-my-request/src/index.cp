// Source: npm/light-my-request@7.0.0 (https://github.com/fastify/light-my-request, BSD-3-Clause) | Upstream LOC: 2096 -> CP LOC: 1855 (88.5%)
export {
    BASE_URL,
    QueryParam,
    ParsedUrl,
    appendPercentEncoded,
    percentDecode,
    parseQueryStringInto,
    parseURL,
} from "./parse_url.cp";
export {
    RequestCookie,
    ResponseCookie,
    cookiePathMatches,
    encodeCookiesHeader,
    encodeCookies,
    parseSetCookieHeader,
    parseSetCookieHeaders,
} from "./cookies.cp";
export {
    FormDataEntry,
    FormData,
    SerializedFormData,
    normalizeLinefeeds,
    escapeMultipartAttr,
    serializeFormData,
} from "./form_data.cp";
export {
    VALID_HTTP_METHODS,
    ValidationError,
    ValidationResult,
    isValidHttpMethod,
    isValidHeaderName,
    isValidHeaderValue,
    validateInjectFields,
} from "./validator.cp";
export {
    SINGLE_VALUE_HEADERS,
    isSingleValueHeader,
    toLowerAsciiAlloc,
    toUpperAsciiAlloc,
    joinHeaderValues,
    HeaderPair,
    HeaderMap,
    SimulateOptions,
    MockSocket,
    InjectOptions,
    InjectRequest,
} from "./request.cp";
export {
    defaultStatusMessage,
    InjectResponse,
    CompletedResponse,
} from "./response.cp";
export {
    InjectError,
    DispatchFn,
    isInjectionRequest,
    isInjectionResponse,
    validateOptions,
    doInject,
    InjectChain,
    inject,
    BoundInject,
    bindInject,
} from "./inject.cp";
