// cap/test/testPkgChromiumBidi.cp — Comprehensive tests for chromium-bidi@161.0.8208-0
import { test, expect_eq } from "cap:test";
import {
    VERSION,
    ErrorCode,
    errorCodeStr,
    parseErrorCode,
    BidiException,
    BidiCommand,
    BidiMessageType,
    extractBidiDomain,
    BoundedStringBuffer,
    cmToInches,
    parseBidiUrl,
    BidiEventEmitter,
    CdpConnection,
    CdpTargetManager,
    CdpTarget,
    CdpTargetKind,
    SubscriptionManager,
    EventManager,
    UserContextStorage,
    DEFAULT_USER_CONTEXT_ID,
    BrowsingContextStorage,
    BrowsingContextNode,
    BidiViewport,
    PrintOptions,
    NavigationTracker,
    RealmStorage,
    RealmInfo,
    RealmType,
    SharedId,
    parseSharedId,
    NetworkStorage,
    NetworkIntercept,
    InterceptPhase,
    BidiUrlPattern,
    CookieStorage,
    BidiCookie,
    CookieFilter,
    CookieSameSite,
    lookupUsKey,
    normalizeWebDriverPuaKey,
    InputActionDispatcher,
    InputActionStep,
    InputSourceKind,
    ActionStepKind,
    LogManager,
    EmulationProcessor,
    GeolocationOverride,
    PermissionsProcessor,
    PermissionState,
    BluetoothGattSimulator,
    GattCharProperties,
    AclManager,
    AclEffect,
    isKnownBidiMethod,
    isKnownBidiEvent,
    RemoteValue,
    RemoteHandleRegistry,
    NodeLocator,
    LocatorKind,
    DomNodeSnapshot,
    locateMatchingNodes,
    NetworkRequestFsm,
    RequestFsmPhase,
    HeaderBag,
    SessionHistoryStack,
    serializeBrowsingContextTree,
    interpolatePointerMove,
    validateViewportTarget,
    NetworkDataStore,
    NetworkBodyType,
    ChannelProxyManager,
    ResultOwnership,
    parseBidiCommandJson,
    classifyCdpEvent,
    CdpEventCategory,
    findKeyByCode,
    parseSetCookieHeader,
    encodeBasicAuthHeader,
    BidiCdpTranslator,
    mapCdpErrorToBidi,
    ExtraHeadersRegistry,
    NetworkHeader,
    ClientHintsMetadata,
    parsePageRanges,
    formatConsoleArgs,
    negotiateSessionCapabilities,
    CapabilityRequest,
    HostBrowserCapabilities,
    wildcardMatch,
    CompiledUrlPattern,
    FrameLifecycleRegistry,
    FrameLifecycleState,
    ReadinessState,
    ClickStreakTracker,
    BidiMapper,
    BidiProtocolParser,
    BidiParserMode,
    MockCdpBrowser,
    parseBidiWsPath,
    captureMapperSnapshot,
    isEventSubscribedInTree,
    WorkerRealmManager,
    parseAuthenticateHeader,
    ContextCommandScheduler,
    isSameOriginUrl,
    isPotentiallyTrustworthyUrl,
    isSchemefulSameSite,
} from "../../packages/chromium-bidi/src/index.cp";

test("chromium-bidi protocol errors, schema, ACL, and URL utilities", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(VERSION, "161.0.8208-0");
    expect_eq(errorCodeStr(ErrorCode.NoSuchFrame), "no such frame");
    expect_eq(parseErrorCode("invalid argument") == ErrorCode.InvalidArgument, true);
    expect_eq(extractBidiDomain("browsingContext.navigate"), "browsingContext");
    expect_eq(isKnownBidiMethod("browsingContext.navigate"), true);
    expect_eq(isKnownBidiMethod("unknown.foo"), false);
    expect_eq(isKnownBidiEvent("network"), true);
    expect_eq(isKnownBidiEvent("network.beforeRequestSent"), true);

    const parsed = parseBidiUrl("https://example.com:8443/api/v1?x=1#top");
    expect_eq(parsed.valid, true);
    expect_eq(parsed.hostname, "example.com");
    expect_eq(parsed.port, "8443");
    expect_eq(parsed.pathname, "/api/v1");

    expect_eq(isSameOriginUrl("https://a.example.com:443/x", "https://a.example.com/y"), true);
    expect_eq(isPotentiallyTrustworthyUrl("http://localhost:8080"), true);
    expect_eq(isSchemefulSameSite("https://api.example.com/a", "https://www.example.com/b"), true);

    let acl = AclManager.init(AclEffect.Allow);
    defer acl.deinit(alloc);
    try acl.addRule(alloc, "cdp.*", AclEffect.Deny, "restricted");
    expect_eq(try acl.checkAccess(alloc, "c1", "browsingContext.navigate"), true);
    expect_eq(try acl.checkAccess(alloc, "c1", "cdp.sendCommand"), false);
    expect_eq(acl.deniedCount, 1);

    const wsRoute = parseBidiWsPath("/session/abc-123");
    expect_eq(wsRoute.isSessionEndpoint, true);
    expect_eq(wsRoute.sessionId, "abc-123");
});

test("chromium-bidi browsingContext tree, navigation tracker, history, print, and locators", () => {
    const alloc = std.heap.page_allocator;
    let storage = BrowsingContextStorage.init();
    defer storage.deinit(alloc);
    try storage.addContext(alloc, BrowsingContextNode{ id: "top1", parentId: "", url: "https://example.com" });
    try storage.addContext(alloc, BrowsingContextNode{ id: "frame1", parentId: "top1", url: "https://example.com/sub" });
    expect_eq(storage.getTopLevelId("frame1"), "top1");

    const treeJson = try serializeBrowsingContextTree(alloc, storage, "", null);
    defer alloc.free(treeJson);
    expect_eq(std.mem.indexOf(u8, treeJson, "\"context\":\"frame1\"") != null, true);

    let subs = SubscriptionManager.init();
    defer subs.deinit(alloc);
    try subs.subscribe(alloc, "sub1", "network", "top1", "");
    let subs_ptr = *subs;
    let storage_ptr = *storage;
    expect_eq(isEventSubscribedInTree(subs_ptr, storage_ptr, "network.beforeRequestSent", "frame1"), true);

    let nav = NavigationTracker.init("top1", "about:blank");
    defer nav.deinit(alloc);
    try nav.onNavigationStarted(alloc, "nav-1", "loader-1", "https://example.com", 100);
    expect_eq(try nav.onNavigationCommitted(alloc, "loader-1", "https://example.com", 120), true);
    expect_eq(try nav.onDomContentLoaded(alloc, "loader-1", 150), true);
    expect_eq(try nav.onLoad(alloc, "loader-1", 200), true);
    expect_eq(nav.emittedEvents.items.len, 4);

    let hist = try SessionHistoryStack.init(alloc, "https://a.com");
    defer hist.deinit(alloc);
    * = try hist.push(alloc, "https://b.com", "B");
    expect_eq(hist.canGoBack(), true);
    expect_eq(hist.traverse(-1).?.url, "https://a.com");

    let ranges = (try parsePageRanges(alloc, "1-3, 5", 10)).?;
    defer ranges.deinit(alloc);
    expect_eq(ranges.items.len, 2);
    expect_eq(ranges.items[0].endPage, 3);

    let nodes: std.ArrayListUnmanaged(DomNodeSnapshot) = .empty;
    defer nodes.deinit(alloc);
    try nodes.append(alloc, DomNodeSnapshot{ sharedId: "f.1.d.1.e.10", tagName: "button", idAttr: "submit", innerText: "Save" });
    let found = try locateMatchingNodes(alloc, nodes.items, NodeLocator{ kind: LocatorKind.Css, value: "#submit" }, 5);
    defer found.deinit(alloc);
    expect_eq(found.items.len, 1);
    expect_eq(found.items[0], "f.1.d.1.e.10");
});

test("chromium-bidi script, network FSM, data store, cookies, input, and bluetooth GATT", () => {
    const alloc = std.heap.page_allocator;

    const sid = parseSharedId("f.ABC.d.DEF.e.42");
    expect_eq(sid.valid, true);
    expect_eq(sid.frameId, "ABC");
    expect_eq(sid.backendNodeId, 42);

    let cpm = ChannelProxyManager.init();
    defer cpm.deinit(alloc);
    try cpm.registerChannel(alloc, "ch1", "__bidi_ch1", "r1", "ctx1", ResultOwnership.None);
    expect_eq(try cpm.onCdpBindingCalled(alloc, "__bidi_ch1", "{\"type\":\"string\",\"value\":\"hi\"}"), true);
    expect_eq(cpm.totalMessagesSent(), 1);

    let fsm = NetworkRequestFsm.init("req1", "ctx1", "https://api.example.com/v1/items", "GET");
    defer fsm.deinit(alloc);
    try fsm.onRequestWillBeSent(alloc, false, "", 1000.0);
    try fsm.onResponseReceived(alloc, 200, "OK", "h2", "application/json", false);
    try fsm.onLoadingFinished(alloc, 512, 1050.0);
    expect_eq(fsm.phase == RequestFsmPhase.ResponseCompleted, true);
    expect_eq(fsm.emittedEvents.items.len, 3);

    const pat = CompiledUrlPattern.fromStringPattern("https://*.example.com/v1/*");
    expect_eq(pat.matchesUrl("https://api.example.com/v1/items"), true);
    expect_eq(pat.matchesUrl("https://other.org/v1/items"), false);

    let nds = NetworkDataStore.init();
    defer nds.deinit(alloc);
    try nds.registerCollector(alloc, "col1", 1024, false, true);
    expect_eq(try nds.storeBody(alloc, "col1", "req1", NetworkBodyType.Response, "{\"ok\":true}", false), true);
    expect_eq(nds.getData("req1", NetworkBodyType.Response, "col1", true).?, "{\"ok\":true}");

    let jar = CookieStorage.init();
    defer jar.deinit(alloc);
    const ck = parseSetCookieHeader("sid=xyz; Domain=.example.com; Path=/; Secure; HttpOnly; SameSite=Lax", "example.com").?;
    expect_eq((try jar.setCookie(alloc, ck)) == null, true);
    expect_eq(jar.count(), 1);

    const authCh = parseAuthenticateHeader("Basic realm=\"Protected\"", false, "https://example.com").?;
    expect_eq(authCh.scheme, "Basic");
    expect_eq(authCh.realm, "Protected");

    expect_eq(lookupUsKey("Enter").?.keyCode, 13);
    expect_eq(normalizeWebDriverPuaKey(0xE00C).?, "Escape");
    expect_eq(findKeyByCode("Numpad7").?.keyCode, 103);

    let disp = InputActionDispatcher.init("ctx1");
    defer disp.deinit(alloc);
    try disp.dispatchStep(alloc, InputActionStep{ sourceId: "k1", sourceKind: InputSourceKind.Key, stepKind: ActionStepKind.KeyDown, keyValue: "Shift" });
    try disp.dispatchStep(alloc, InputActionStep{ sourceId: "k1", sourceKind: InputSourceKind.Key, stepKind: ActionStepKind.KeyDown, keyValue: "a" });
    expect_eq(try disp.releaseAll(alloc), 2);

    let streak = ClickStreakTracker.init();
    expect_eq(streak.recordPress(0, 100.0, 100.0, 1000), 1);
    expect_eq(streak.recordPress(0, 101.0, 100.0, 1200), 2);

    let gatt = BluetoothGattSimulator.init();
    defer gatt.deinit(alloc);
    try gatt.addService(alloc, "AA:BB:CC:DD:EE:FF", "0000180d-0000-1000-8000-00805f9b34fb");
    expect_eq(gatt.activeServiceCount("AA:BB:CC:DD:EE:FF"), 1);
});

test("chromium-bidi BidiMapper end-to-end command dispatch, MockCdpBrowser, and capabilities", () => {
    const alloc = std.heap.page_allocator;
    let mapper = try BidiMapper.init(alloc, "sess-1", true);
    defer mapper.deinit(alloc);

    try mapper.attachPageTarget(alloc, "page-1", "cdp-sess-1", "", DEFAULT_USER_CONTEXT_ID, "about:blank", "realm-1", 1, 1000);
    const respJson = try mapper.handleRawJsonCommand(alloc, "{\"id\":7,\"method\":\"session.status\",\"params\":{}}", 1010);
    defer alloc.free(respJson);
    expect_eq(std.mem.indexOf(u8, respJson, "\"type\":\"success\"") != null, true);

    const navCdpId = (try mapper.navigateContext(alloc, "page-1", "https://chromium.org", "loader-1")).?;
    let mockBrowser = MockCdpBrowser.init();
    defer mockBrowser.deinit(alloc);
    const processed = try mockBrowser.processAllSent(alloc, *mapper.server.cdpConn);
    expect_eq(processed, 1);
    expect_eq(mapper.server.cdpConn.getPendingResult(navCdpId).?.completed, true);

    let parser = try BidiProtocolParser.init(alloc, BidiParserMode.Strict);
    defer parser.deinit(alloc);
    const chk = parser.validateCommand(BidiCommand{ id: 1, method: "browsingContext.navigate", paramsJson: "{\"context\":\"page-1\",\"url\":\"https://a.com\"}" });
    expect_eq(chk.valid, true);

    let emptyFirst: std.ArrayListUnmanaged(CapabilityRequest) = .empty;
    defer emptyFirst.deinit(alloc);
    const neg = negotiateSessionCapabilities(CapabilityRequest{ browserName: "chrome", acceptInsecureCerts: true }, emptyFirst.items, HostBrowserCapabilities{});
    expect_eq(neg.matched, true);
    expect_eq(neg.acceptInsecureCerts, true);

    const snap = captureMapperSnapshot(*mapper);
    expect_eq(snap.activeTargets, 1);
    expect_eq(snap.activeContexts, 1);

    let args: std.ArrayListUnmanaged(RemoteValue) = .empty;
    defer args.deinit(alloc);
    try args.append(alloc, RemoteValue.fromString("count=%d name=%s"));
    try args.append(alloc, RemoteValue.fromNumber(5.0));
    try args.append(alloc, RemoteValue.fromString("bidi"));
    const formatted = try formatConsoleArgs(alloc, args.items);
    defer alloc.free(formatted);
    expect_eq(formatted, "count=5 name=bidi");
});
