// Source: crates.io/mockito@1.7.2 (https://github.com/lipanski/mockito, MIT) | Upstream LOC: 3027 -> CP LOC: 2458 (81.2%)
//
// HTTP mocking library for generating and delivering HTTP mocks in pure CP.
// Supports exact/regex/JSON/partial-JSON/URL-encoded/binary/AnyOf/AllOf/Missing matchers,
// dynamic status/header/body callbacks, chunked responses, hit-count assertions with diffs,
// HTTP/1.1 wire parsing/serialization, and pooled mock servers.

export {
    MockitoError,
    ErrorKind,
    Error,
    isValidHeaderName,
    isValidStatusCode,
} from "./error.cp";

export {
    DiffTag,
    DiffLine,
    normalizeLineEndings,
    computeLineDiff,
    compare,
    compareWithOptions,
} from "./diff.cp";

export {
    HeaderEntry,
    Request,
} from "./request.cp";

export {
    BinaryBody,
    UrlEncodedPair,
    Matcher,
    PathAndQueryMatcher,
    RequestMatcherFn,
    urlDecodeComponent,
    jsonValuesEqual,
    jsonPartialMatch,
    regexIsMatch,
} from "./matcher.cp";

export {
    StatusCodeFn,
    HeaderValueFn,
    BodyWithRequestFn,
    ResponseStatusCode,
    ResponseHeaderValue,
    ResponseHeaderEntry,
    ResponseBody,
    ResolvedResponse,
    Response,
    statusReasonPhrase,
} from "./response.cp";

export {
    HeaderMatcherEntry,
    InnerMock,
    RemoteMock,
    AssertionReport,
    buildAssertionReport,
} from "./mock.cp";

export {
    ServerOpts,
    ServerState,
    Mock,
    Server,
} from "./server.cp";

export {
    DEFAULT_POOL_SIZE,
    ServerGuard,
    ServerPool,
} from "./server_pool.cp";
