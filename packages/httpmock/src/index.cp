// Source: crates.io/httpmock@0.9.0 (https://github.com/httpmock/httpmock, MIT) | Upstream LOC: 17457 -> CP LOC: 14334 (82.1%)
// Pure-CP HTTP mocking library with fluent When/Then specification builders,
// regex & JSON exact/partial matchers, Myers/LCS mismatch diff reporting,
// forwarding/proxy/recording rules, YAML static mock playback, JSON admin REST
// protocol, TLS/SAN certificate resolver, stateful scenarios, and server pooling.

// Regex engine
export {
    RegexError,
    MatchSpan,
    CharRange,
    CharClass,
    NodeKind,
    AstNode,
    CompiledRegex,
    regexIsMatch,
    escapeRegex,
} from "./regex_engine.cp";

// Core HTTP types
export {
    HttpMockError,
    Method,
    HttpMockBytes,
    HttpMockRegex,
    KeyValuePair,
    KeyValuePatternPair,
    KeyValuePatternCountTriple,
    RequestUri,
    HttpMockRequest,
    HttpMockResponse,
    HttpMockResponseBuilder,
    ResponseCallbackFn,
    RequestPredicateFn,
    evalRequestPredicate,
    MockServerHttpResponse,
    ErrorResponse,
    percentDecodeComponent,
    parseFormUrlencodedInto,
    parseCookieHeaderInto,
    trimAsciiSpaces,
    statusReasonPhrase,
} from "./common_types.cp";

// JSON DOM, utilities, pool, HTTP/1.1 wire codec
export {
    JsonTag,
    JsonField,
    JsonValue,
    writeJsonEscapedString,
    titleCase,
    isNoneOrEmpty,
    getTestResourceFilePath,
    ServerSlotPool,
    serializeHttp1Request,
    parseHttp1Request,
    serializeHttp1Response,
    parseHttp1Response,
} from "./common_util.cp";

// Request requirements, mock/rule/recording definitions, diff & mismatch models
export {
    RequestRequirements,
    UpToNTimesConfig,
    MockDefinition,
    ActiveMock,
    ForwardingRuleConfig,
    ActiveForwardingRule,
    ProxyRuleConfig,
    ActiveProxyRule,
    RecordingRuleConfig,
    ActiveRecording,
    DiffKind,
    Diff,
    Tokenizer,
    DiffResult,
    KeyValueOperator,
    MatchingStrategy,
    KeyValueComparisonKeyValuePair,
    KeyValueComparisonAttribute,
    KeyValueComparison,
    FunctionComparison,
    SingleValueComparison,
    Mismatch,
    ClosestMatch,
} from "./common_model.cp";

// Static YAML/JSON mock schema & codec
export {
    NameValueStringPair,
    NameValuePatternPair,
    StaticKeyValuePatternCountTriple,
    StaticRequestRequirements,
    StaticHTTPResponse,
    StaticMockDefinition,
    parseStaticMocksYaml,
    encodeBase64Alloc,
    decodeBase64Alloc,
} from "./common_static_mock.cp";

export {
    serializeStaticMockFullYaml,
    staticMockToJson,
    staticMockFromJson,
} from "./common_yaml_extended.cp";

// Comparison, distance, and diff algorithms
export {
    stringHasPrefix,
    distanceForPrefix,
    stringHasSuffix,
    distanceForSuffix,
    stringIncludes,
    distanceForSubstring,
    longestCommonSubstring,
    stringEquals,
    hostnameEquals,
    stringDistance,
    levenshteinDistance,
    leadingWindow,
    u16Equals,
    u16Distance,
    bytesEquals,
    bytesIncludes,
    bytesHasPrefix,
    bytesHasSuffix,
    bytesDistance,
    bytesAffixDistance,
    regexUnmatchedLength,
    stringMatchesRegex,
    regexStringDistance,
    diffStr,
} from "./server_comparison.cp";

// Value comparators
export {
    ComparatorMeta,
    StringEqualsComparator,
    StringIncludesComparator,
    StringPrefixComparator,
    StringSuffixComparator,
    HostEqualsComparator,
    StringMatchesComparator,
    U16EqualsComparator,
    BytesEqualsComparator,
    BytesIncludesComparator,
    BytesPrefixComparator,
    BytesSuffixComparator,
    BytesMatchesComparator,
    JsonEqualsComparator,
    JsonIncludesComparator,
    AnyValueComparator,
    FunctionMatchesRequestComparator,
} from "./server_comparators.cp";

// Request readers
export {
    ExtractedKvList,
    readRequestScheme,
    readRequestHost,
    readRequestPort,
    readRequestMethod,
    readRequestPath,
    readRequestBody,
    readRequestJsonBody,
    readRequestHeaders,
    readRequestQueryParams,
    readRequestCookies,
    readRequestFormTuples,
    formatU16,
    formatOptStr,
    formatBytesForMismatch,
} from "./server_readers.cp";

// Generic & concrete matchers
export {
    StringOp,
    BytesOp,
    evalStringOp,
    distStringOp,
    matchSingleString,
    matchStringList,
    distStringList,
    matchRegexList,
    distRegexList,
    matchSingleU16,
    evalBytesOp,
    distBytesOp,
    matchBytesExpectation,
    matchKvPairs,
    distKvPairs,
    matchKvKeyPresence,
    distKvKeyPresence,
    matchKvPatternPairs,
    distKvPatternPairs,
    matchKvPatternCounts,
    distKvPatternCounts,
    matchJsonExpectation,
    matchPredicates,
} from "./server_matchers_generic.cp";

export {
    requestMatches,
    getRequestMismatches,
    getRequestDistance,
} from "./server_matchers.cp";

// Server state, handler, persistence, TLS & builder
export {
    MockMatchResult,
    ServerStats,
    HttpMockStateManager,
    validateRequestRequirements,
    validateUpToNTimes,
    buildRecordedMockDefinition,
    serializeMockDefsToYaml,
} from "./server_state.cp";

export {
    ADMIN_PREFIX,
    AdminRouteKind,
    ParsedAdminRoute,
    ForwardTransportFn,
    invokeForwardTransport,
    Handler,
    matchAdminRoute,
    loadStaticMocksFromYaml,
    deserializeMockDefsFromYaml,
    toOriginForm,
    toAbsoluteFormUri,
    buildForwardedTargetUrl,
} from "./server_handler.cp";

export {
    SanKind,
    SanEntry,
    CertCacheEntry,
    GeneratingCertificateResolver,
    parseExtraSans,
    pushUniqueSan,
    MockServerHttpsConfig,
    HttpsConfigBuilder,
    MockServerConfig,
    HttpMockServerBuilder,
    HttpMockServer,
} from "./server_builder_tls.cp";

// Standalone CLI, admin JSON REST protocol, history query, scenarios, server pool
export {
    HTTPMOCK_VERSION,
    CliErrorKind,
    StandaloneCliOptions,
    parseStandaloneCliArgs,
    formatStandaloneHelp,
    formatAccessLogLine,
    formatAccessLogJson,
    formatRequestDebug,
    formatResponseDebug,
} from "./server_cli_standalone.cp";

export {
    ADMIN_BASE_PATH,
    dispatchAdminJsonRequest,
    RemoteAdminRequestBuilder,
    parseCreatedIdFromResponse,
} from "./server_admin_protocol.cp";

export {
    queryHistoryIndices,
    countHistoryMatching,
    cloneHistoryMatching,
    MockCoverageEntry,
    CoverageReport,
    computeCoverageReport,
    formatCoverageReport,
    PlaybackVerificationReport,
    verifyRecordedYamlPlayback,
} from "./server_history_query.cp";

export {
    ScenarioStep,
    MockScenario,
    FaultKind,
    FaultInjector,
    MockServerPool,
} from "./server_scenario.cp";

// Fluent API: When, Then, shortcuts, output, JSON codec, adapters, Mock, MockServer
export {
    HeaderWhen,
    QueryParamWhen,
    CookieWhen,
    FormWhen,
} from "./api_spec_when_kv.cp";

export {
    When,
} from "./api_spec_when.cp";

export {
    Then,
} from "./api_spec_then.cp";

export {
    whenGet,
    whenPost,
    whenPut,
    whenPatch,
    whenDelete,
    whenHead,
    whenCorsPreflight,
    whenJsonContentType,
    whenFormContentType,
    whenAcceptsJson,
    whenBasicAuth,
    whenBearerAuth,
    whenApiKey,
    whenUserAgentIncludes,
    whenOrigin,
    whenRefererPrefix,
    whenIfNoneMatch,
    whenHasRequestId,
    whenHostAndPort,
    whenBodyEmpty,
    whenBodyNonEmpty,
    thenJsonOk,
    thenJsonCreated,
    thenProblemJson,
    thenCorsHeaders,
    thenCacheHeaders,
    thenRateLimitHeaders,
    thenRateLimited,
    thenSetCookieWithAttrs,
    thenSseEvent,
} from "./api_spec_shortcuts.cp";

export {
    formatAssertionFailure,
    createMismatchOutput,
    createDiffResultOutput,
    timesStr,
    quoteIfWhitespace,
    removeTrailingLinebreak,
} from "./api_output.cp";

export {
    mockDefinitionToJson,
    mockDefinitionFromJson,
    mockDefinitionFromJsonValue,
    activeMockToJson,
    writeRequestRequirementsJson,
    requestRequirementsFromJsonValue,
    writeMockResponseJson,
    mockResponseFromJsonValue,
    closestMatchToJson,
    forwardingRuleConfigToJson,
    proxyRuleConfigToJson,
    recordingRuleConfigToJson,
} from "./api_json_codec.cp";

export {
    LocalMockServerAdapter,
    RemoteMockServerAdapter,
    AdapterMode,
    ServerAdapter,
} from "./api_adapter.cp";

export {
    ForwardingRule,
    ForwardingRuleBuilder,
    ProxyRule,
    ProxyRuleBuilder,
    Recording,
    RecordingRuleBuilder,
} from "./api_proxy_record.cp";

export {
    MockVerificationResult,
    Mock,
    MockSet,
} from "./api_mock.cp";

export {
    MockSpecFn,
    invokeMockSpec,
    MockServer,
} from "./api_server.cp";
