// cap/test/testPkgGoogleGax.cp — Comprehensive tests for google-gax@6.18.0
const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    VERSION,
    Status,
    statusName,
    parseStatus,
    statusFromHttpCode,
    httpCodeFromStatus,
    GoogleError,
    WarningRegistry,
    BackoffSettings,
    CallSettings,
    RetryExecutor,
    PathTemplate,
    PathBinding,
    lookupBinding,
    KeyValueParam,
    buildRoutingHeader,
    HttpMethod,
    HttpRule,
    transcodeRequest,
    PageDescriptor,
    ResourceCollector,
    PagedApiCaller,
    BundleOptions,
    BundleExecutor,
    ScheduleOutcome,
    LongRunningOperation,
    OperationPoller,
    OperationsClient,
    StreamArrayParser,
    GrpcClientOptions,
    resolveApiEndpoint,
    encodeProtoAny,
    decodeProtoAny,
    ResumableUploadConfig,
    ResumableUploadSession,
    formatContentRange,
    parseResumeRangeHeader,
    crc32c,
    parseTraceparent,
    TracerHelper,
    redactHeaderValue,
    IamPolicy,
    IamBinding,
    RpcStatusMessage,
    decodeStatusDetailsBin,
    parseRestErrorJson,
    MetadataMap,
    OAuth2Token,
    CredentialsProvider,
    parseGrpcDurationMs,
    ProtoMessage,
    ProtoDuration,
    ProtoFieldMask,
    UploadCheckpoint,
    encodeGrpcFrame,
    readGrpcFrame,
    formatGrpcTimeout,
    parseGrpcTimeoutMs,
    parseCloudTraceContext,
    RpcLatencyHistogram,
    parseOperationName,
    OperationScope,
    createStandardInterfaceConfig,
    MethodPolicySpec,
    IamPolicyManager,
    classifyLocationTier,
    LocationTier,
    Proto3JsonObject,
    Proto3JsonOptions,
    ApiCallPipeline,
    ApiCallRequest,
    AttemptResult,
    parseGcsUri,
    parseBigQueryTableRef,
    DynamicRoutingExtractor,
    RoutingParameterRule,
    encodePageCursor,
    decodePageCursor,
    FlowController,
    LimitExceededBehavior,
    GrpcChannelPool,
    LoadBalancePolicy,
    buildJwtSigningInput,
    SelfSignedJwtClaims,
    GapicClientBase,
    ComputeOperationsClient,
    ComputeOperation,
    ComputeOpStatus,
    RetryThrottleBucket,
    DeadlineBudget,
    ServiceConfigResolver,
    InterceptorChain,
    InterceptedCallContext,
    InterceptorAction,
    resolveEmulatorOrProd,
} from "../../packages/google-gax/src/index.cp";

test("google-gax status, GoogleError, RpcStatusMessage, and REST error parsing", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(VERSION, "6.18.0");
    expect_eq(statusFromHttpCode(429) == Status.RESOURCE_EXHAUSTED, true);
    expect_eq(httpCodeFromStatus(Status.NOT_FOUND), 404);
    expect_eq(statusName(parseStatus("UNAVAILABLE")), "UNAVAILABLE");

    let st = RpcStatusMessage.init(Status.RESOURCE_EXHAUSTED, "quota exceeded");
    defer st.deinit(alloc);
    st.errorInfoReason = "RATE_LIMIT_EXCEEDED";
    st.errorInfoDomain = "googleapis.com";
    st.retryDelaySeconds = 5;
    const b64 = try st.encodeDetailsBinBase64(alloc);
    defer alloc.free(b64);

    let decoded = try decodeStatusDetailsBin(alloc, b64);
    defer decoded.deinit(alloc);
    expect_eq(decoded.code == Status.RESOURCE_EXHAUSTED, true);
    expect_eq(decoded.errorInfoReason, "RATE_LIMIT_EXCEEDED");
    expect_eq(decoded.retryDelayMillis(), 5000);

    const restErr = parseRestErrorJson("{\"error\":{\"code\":404,\"message\":\"missing\",\"status\":\"NOT_FOUND\"}}");
    expect_eq(restErr.grpcStatus == Status.NOT_FOUND, true);
    expect_eq(restErr.message, "missing");

    let warns = WarningRegistry.init();
    defer warns.deinit(alloc);
    expect_eq(try warns.warnOnce(alloc, "DEPRECATION_1", "deprecated"), true);
    expect_eq(try warns.warnOnce(alloc, "DEPRECATION_1", "deprecated"), false);
    expect_eq(warns.count(), 1);
});

test("google-gax PathTemplate, transcoding, dynamic routing, and resource patterns", () => {
    const alloc = std.heap.page_allocator;
    let pt = try PathTemplate.parse(alloc, "projects/{project}/locations/{location}/topics/{topic}");
    defer pt.deinit(alloc);

    let m = (try pt.match(alloc, "projects/my-proj/locations/us-central1/topics/events")).?;
    defer m.deinit(alloc);
    expect_eq(lookupBinding(m.items, "project").?, "my-proj");
    expect_eq(lookupBinding(m.items, "topic").?, "events");

    const rendered = try pt.render(alloc, m.items);
    defer alloc.free(rendered);
    expect_eq(rendered, "projects/my-proj/locations/us-central1/topics/events");

    let fields: std.ArrayListUnmanaged(KeyValueParam) = .empty;
    defer fields.deinit(alloc);
    try fields.append(alloc, KeyValueParam{ key: "name", value: "projects/p1/topics/t1" });
    try fields.append(alloc, KeyValueParam{ key: "pageSize", value: "50" });

    const rule = HttpRule{ method: HttpMethod.GET, uriTemplate: "/v1/{name=projects/*/topics/*}", body: "" };
    let tr = (try transcodeRequest(alloc, rule, fields.items)).?;
    defer tr.deinit(alloc);
    expect_eq(tr.url, "/v1/projects/p1/topics/t1");
    expect_eq(tr.queryString, "pageSize=50");

    let dre = DynamicRoutingExtractor.init();
    defer dre.deinit(alloc);
    try dre.addRule(alloc, RoutingParameterRule{ field: "name", pathTemplate: "{project_id=projects/*}/**" });
    let rres = try dre.extract(alloc, fields.items);
    defer rres.deinit(alloc);
    expect_eq(rres.encodedHeader, "project_id=projects%2Fp1");

    const gcs = parseGcsUri("gs://my-bucket/dir/file.parquet");
    expect_eq(gcs.valid, true);
    expect_eq(gcs.bucket, "my-bucket");
    expect_eq(gcs.objectName, "dir/file.parquet");

    const bq = parseBigQueryTableRef("my-proj:analytics.events");
    expect_eq(bq.valid, true);
    expect_eq(bq.datasetId, "analytics");
    expect_eq(bq.tableId, "events");
});

test("google-gax pagination, bundling, LRO, streaming, protobuf, and resumable upload", () => {
    const alloc = std.heap.page_allocator;

    // Pagination + cursor
    let col = ResourceCollector.init(3);
    defer col.deinit(alloc);
    let p1: std.ArrayListUnmanaged(string) = .empty;
    defer p1.deinit(alloc);
    try p1.append(alloc, "a");
    try p1.append(alloc, "b");
    expect_eq(try col.pushPage(alloc, p1.items, "tok2"), true);
    let p2: std.ArrayListUnmanaged(string) = .empty;
    defer p2.deinit(alloc);
    try p2.append(alloc, "c");
    try p2.append(alloc, "d");
    expect_eq(try col.pushPage(alloc, p2.items, "tok3"), false);
    expect_eq(col.resources.items.len, 3);

    const curTok = try encodePageCursor(alloc, 100, 25);
    defer alloc.free(curTok);
    const decTok = try decodePageCursor(alloc, curTok);
    expect_eq(decTok.valid, true);
    expect_eq(decTok.offset, 100);

    // Bundling + FlowController
    let bex = BundleExecutor.init(BundleOptions{ elementCountThreshold: 2, elementCountLimit: 10 });
    defer bex.deinit(alloc);
    expect_eq(try bex.schedule(alloc, "topicA", 1, 100, "m1", 1000) == ScheduleOutcome.Buffered, true);
    expect_eq(try bex.schedule(alloc, "topicA", 1, 100, "m2", 1005) == ScheduleOutcome.ReadyToFlush, true);
    expect_eq(bex.flushedCount, 1);

    let fc = FlowController.init(10, 1024, LimitExceededBehavior.ThrowException);
    expect_eq(fc.tryAcquire(5, 512), true);
    expect_eq(fc.tryAcquire(6, 100), false);
    fc.release(5, 512);

    // LRO & Compute LRO
    let ops = OperationsClient.init();
    defer ops.deinit(alloc);
    try ops.upsertOperation(alloc, LongRunningOperation{ name: "projects/p/locations/us/operations/op1", done: false });
    expect_eq(ops.cancelOperation("projects/p/locations/us/operations/op1"), true);
    expect_eq(ops.getOperation("projects/p/locations/us/operations/op1").?.isFailed(), true);
    expect_eq(parseOperationName("projects/p/zones/us-central1-a/operations/op2").scope == OperationScope.Zonal, true);

    // Streaming JSON array parser & gRPC framing
    let sap = StreamArrayParser.init();
    defer sap.deinit(alloc);
    let objs = try sap.feed(alloc, "[{\"id\":1},{\"id\":2}]");
    defer {
        let i: usize = 0;
        while (i < objs.items.len) {
            alloc.free(objs.items[i]);
            i += 1;
        }
        objs.deinit(alloc);
    }
    expect_eq(objs.items.len, 2);

    const frame = try encodeGrpcFrame(alloc, "hello", false);
    defer alloc.free(frame);
    const fr = readGrpcFrame(frame).?;
    expect_eq(fr.payload, "hello");
    const toHdr = try formatGrpcTimeout(alloc, 2500);
    defer alloc.free(toHdr);
    expect_eq(parseGrpcTimeoutMs(toHdr).?, 2500);

    // Protobuf & Proto3-JSON
    let pm = ProtoMessage.init();
    defer pm.deinit(alloc);
    try pm.addVarint(alloc, 1, 42);
    try pm.addString(alloc, 2, "gax");
    const wire = try pm.encode(alloc);
    defer alloc.free(wire);
    let pm2 = try ProtoMessage.decode(alloc, wire);
    defer pm2.deinit(alloc);
    expect_eq(pm2.getFirstVarint(1).?, 42);
    expect_eq(pm2.getFirstBytes(2).?, "gax");

    let p3 = Proto3JsonObject.init();
    defer p3.deinit(alloc);
    try p3.setInt64(alloc, "item_count", 99);
    try p3.setString(alloc, "display_name", "demo");
    const jstr = try p3.stringify(alloc, Proto3JsonOptions{});
    defer alloc.free(jstr);
    expect_eq(jstr, "{\"itemCount\":\"99\",\"displayName\":\"demo\"}");

    // Resumable upload & checkpoint
    let ru = ResumableUploadSession.init(ResumableUploadConfig{ bucket: "b", objectName: "o", chunkSize: 262144 });
    ru.onSessionCreated("https://upload.example/session/1");
    expect_eq(ru.handleChunkResponse(308, "bytes=0-262143", 262144), true);
    expect_eq(ru.committedOffset, 262144);
    expect_eq(ru.handleChunkResponse(200, "", 100), false);
    expect_eq(crc32c("123456789"), 0xe3069283);
});

test("google-gax observability, pipeline, IAM, interceptors, channel pool, and emulators", () => {
    const alloc = std.heap.page_allocator;

    const tp = parseTraceparent("00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01");
    expect_eq(tp.valid, true);
    expect_eq(tp.isSampled(), true);
    expect_eq(redactHeaderValue("Authorization", "Bearer secret"), "[REDACTED]");

    let cfg = try createStandardInterfaceConfig(alloc, "google.pubsub.v1.Publisher");
    defer cfg.deinit(alloc);
    try cfg.addMethod(alloc, MethodPolicySpec{ methodName: "Publish", retryCodesName: "idempotent" });
    let settingsMap = try cfg.constructSettings(alloc);
    defer settingsMap.deinit(alloc);
    expect_eq(settingsMap.get("Publish").?.retryOnUnavailable, true);

    let pipe = ApiCallPipeline.init("pubsub.googleapis.com", 443, settingsMap.get("Publish").?);
    defer pipe.deinit(alloc);
    let creds = CredentialsProvider.withToken(OAuth2Token{ accessToken: "tok", expiresAtMs: 999999 }, "googleapis.com");
    let atts: std.ArrayListUnmanaged(AttemptResult) = .empty;
    defer atts.deinit(alloc);
    try atts.append(alloc, AttemptResult{ status: Status.UNAVAILABLE, errorMessage: "transient", latencyMs: 10 });
    try atts.append(alloc, AttemptResult{ status: Status.OK, responsePayload: "ok", latencyMs: 15 });

    let out = try pipe.executeWithAttempts(alloc, ApiCallRequest{
        serviceName: "google.pubsub.v1.Publisher",
        methodName: "Publish",
    }, &creds, atts.items, 1000);
    defer out.deinit(alloc);
    expect_eq(out.isOk(), true);
    expect_eq(out.attemptsMade, 2);

    // Retry throttle + deadline budget + ServiceConfigResolver
    let rtb = RetryThrottleBucket.init(10.0, 0.1);
    expect_eq(rtb.allowRetry(), true);
    const db = DeadlineBudget.fromTimeout(1000, 5000);
    expect_eq(db.deriveChildTimeoutMs(4000, 10000), 2000);

    let scr = ServiceConfigResolver.init();
    defer scr.deinit(alloc);
    try scr.addDurationRule(alloc, "google.pubsub.v1.Publisher", "", "30s", 3, true);
    expect_eq(scr.isStatusRetryableFor("google.pubsub.v1.Publisher", "Publish", Status.UNAVAILABLE), true);

    // Interceptors + ChannelPool + Emulator
    let ic = InterceptorChain.init();
    defer ic.deinit(alloc);
    try ic.addHeaderInjection(alloc, "h1", "x-custom", "1");
    try ic.addTimeoutClamp(alloc, "c1", 5000);
    let ictx = InterceptedCallContext{ serviceName: "svc", methodName: "m", timeoutMs: 20000 };
    defer ictx.deinit(alloc);
    expect_eq(try ic.runBeforeSend(alloc, &ictx) == InterceptorAction.Continue, true);
    expect_eq(ictx.timeoutMs, 5000);

    let pool = GrpcChannelPool.init(LoadBalancePolicy.RoundRobin);
    defer pool.deinit(alloc);
    * = try pool.addSubchannel(alloc, "h1:443", 10);
    * = try pool.addSubchannel(alloc, "h2:443", 10);
    expect_eq(pool.pickSubchannel().?, 0);
    expect_eq(pool.pickSubchannel().?, 1);

    const emu = resolveEmulatorOrProd("localhost:8085", "pubsub.googleapis.com", 443);
    expect_eq(emu.isEmulator, true);
    expect_eq(emu.port, 8085);
    expect_eq(emu.useTls, false);
});
