// ============================================================================
// cap/test/test_bidi_production_deep.cp — Deep Production Test Suite for `cap:bidi`
// Covers:
//   1. BidiFrameScanner 16-lane SIMD byte/delimiter scan & zero-heap JSON-RPC codec
//   2. BidiConnection command correlation, error responses, wildcard/prefix/once events & pipes
//   3. BidiSession, BidiBrowser & BidiUserContext lifecycle, cookies, permissions & download policy
//   4. BidiBrowsingContext tree, BidiNavigation state machine, BidiFrame, BidiRealm & BidiDialog
//   5. BidiNetworkIntercept rules, BidiRequest fulfillment/abort/auth & BidiResponse overrides
//   6. BidiInput, BidiKeyboard PUA key mapping, BidiMouse pointer/wheel & input.setFiles
//   7. DebugAllocator zero-leak verification across all heap-backed BiDi structs
// ============================================================================

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    BidiError,
    BidiMessageType,
    BidiMessage,
    BidiCommand,
    BidiEvent,
    BidiFrameScanner,
    BidiConnection,
    BidiConnectionState,
    BidiSession,
    BidiUserContext,
    BidiBrowser,
    BidiNavigationState,
    BidiNavigation,
    BidiDialog,
    BidiRealm,
    BidiBrowsingContext,
    BidiFrame,
    BidiNetworkIntercept,
    BidiRequest,
    BidiResponse,
    BidiKeyboard,
    BidiMouse,
    BidiInput,
    getBidiKeyJsonValue,
    SessionCapabilitiesRequest,
    CreateUserContextParams,
    ProxyConfiguration,
    ProxyType,
    DownloadBehaviorParams,
    DownloadBehaviorPolicy,
    CreateContextType,
    ReadinessState,
    CaptureScreenshotParams,
    CaptureScreenshotOrigin,
    CaptureScreenshotClip,
    PrintParams,
    PrintOrientation,
    SetViewportParams,
    BidiLocator,
    LocatorType,
    UserPromptType,
    parseUserPromptType,
    RealmType,
    parseRealmType,
    EvaluateResultKind,
    ResultOwnership,
    InterceptPhase,
    UrlPattern,
    UrlPatternType,
    BidiHeader,
    ContinueRequestParams,
    ProvideResponseParams,
    ContinueResponseParams,
    AuthAction,
    ContinueWithAuthParams,
    BidiMouseButton,
    bidiMouseButtonCode,
    LogLevel,
    parseLogLevel,
    bidiWriteJsonEscaped,
    bidiWriteStr,
} from "cap:bidi";

struct MockBidiEndpoint {
    conn: *BidiConnection = undefined,
    has_conn: bool = false,
    send_count: usize = 0,
    force_error: bool = false,
    last_method_buf: [128]u8 = undefined,
    last_method_len: usize = 0,
    last_payload_buf: [4096]u8 = undefined,
    last_payload_len: usize = 0,

    fn lastMethod(): []const u8 {
        return _.last_method_buf[0.._.last_method_len];
    }

    fn lastPayload(): []const u8 {
        return _.last_payload_buf[0.._.last_payload_len];
    }

    fn onSend(*_, payload: []const u8): bool {
        _.send_count += 1;
        const plen = if (payload.len <= 4096) payload.len else 4096;
        @memcpy(_.last_payload_buf[0..plen], payload[0..plen]);
        _.last_payload_len = plen;

        const id_str = BidiFrameScanner.extractField(payload, "id", false) orelse "1";
        const method = BidiFrameScanner.extractField(payload, "method", true) orelse "";
        const mlen = if (method.len <= 128) method.len else 128;
        if (mlen > 0) @memcpy(_.last_method_buf[0..mlen], method[0..mlen]);
        _.last_method_len = mlen;

        if (!_.has_conn) return true;

        let resp_buf: [4096]u8 = undefined;
        if (_.force_error) {
            const err_frame = std.fmt.bufPrint(
                &resp_buf,
                "{{\"type\":\"error\",\"id\":{s},\"error\":\"invalid argument\",\"message\":\"mock error\",\"stacktrace\":\"at test\"}}",
                .{id_str},
            ) catch return false;
            const err_msg = _.conn.onMessage(err_frame) catch return false;
            return err_msg.isError();
        }

        let result_json: []const u8 = "{}";
        if (std.mem.eql(u8, method, "session.new")) {
            result_json = "{\"sessionId\":\"cap-bidi-001\",\"capabilities\":{\"acceptInsecureCerts\":true,\"browserName\":\"chromium\",\"browserVersion\":\"132.0.0\",\"userAgent\":\"CP-BiDi/1.0\"}}";
        } else if (std.mem.eql(u8, method, "session.status")) {
            result_json = "{\"ready\":true,\"message\":\"cap:bidi ready\"}";
        } else if (std.mem.eql(u8, method, "browser.getUserContexts")) {
            result_json = "{\"userContexts\":[{\"userContext\":\"default\"},{\"userContext\":\"uc-tenant-a\"}]}";
        } else if (std.mem.eql(u8, method, "browser.createUserContext")) {
            result_json = "{\"userContext\":\"uc-isolated-9\"}";
        } else if (std.mem.eql(u8, method, "browsingContext.create")) {
            result_json = "{\"context\":\"ctx-root-1\"}";
        } else if (std.mem.eql(u8, method, "browsingContext.navigate")) {
            result_json = "{\"navigation\":\"nav-101\",\"url\":\"https://cap.dev/bidi\"}";
        } else if (std.mem.eql(u8, method, "browsingContext.reload")) {
            result_json = "{\"navigation\":\"nav-102\",\"url\":\"https://cap.dev/bidi\"}";
        } else if (std.mem.eql(u8, method, "browsingContext.captureScreenshot")) {
            result_json = "{\"data\":\"iVBORw0KGgoCapBidiPng==\"}";
        } else if (std.mem.eql(u8, method, "browsingContext.print")) {
            result_json = "{\"data\":\"JVBERi0xLjQCapBidiPdf==\"}";
        } else if (std.mem.eql(u8, method, "browsingContext.locateNodes")) {
            result_json = "{\"nodes\":[{\"type\":\"node\",\"sharedId\":\"shared-el-7\"}]}";
        } else if (std.mem.eql(u8, method, "script.evaluate")) {
            if (std.mem.indexOf(u8, payload, "throw") != null) {
                result_json = "{\"type\":\"exception\",\"realm\":\"realm-main\",\"exceptionDetails\":{\"text\":\"TypeError: fail\",\"lineNumber\":2,\"columnNumber\":8}}";
            } else {
                result_json = "{\"type\":\"success\",\"realm\":\"realm-main\",\"result\":{\"type\":\"string\",\"value\":\"cap-ok\",\"handle\":\"h-01\"}}";
            }
        } else if (std.mem.eql(u8, method, "script.callFunction")) {
            result_json = "{\"type\":\"success\",\"realm\":\"realm-main\",\"result\":{\"type\":\"number\",\"value\":\"99\"}}";
        } else if (std.mem.eql(u8, method, "script.addPreloadScript")) {
            result_json = "{\"script\":\"preload-77\"}";
        } else if (std.mem.eql(u8, method, "storage.getCookies")) {
            result_json = "{\"cookies\":[{\"name\":\"sid\",\"value\":{\"type\":\"string\",\"value\":\"xyz\"}}]}";
        } else if (std.mem.eql(u8, method, "network.addIntercept")) {
            result_json = "{\"intercept\":\"ic-rule-55\"}";
        }

        const frame = std.fmt.bufPrint(
            &resp_buf,
            "{{\"type\":\"success\",\"id\":{s},\"result\":{s}}}",
            .{ id_str, result_json },
        ) catch return false;
        const msg = _.conn.onMessage(frame) catch return false;
        return !msg.isError();
    }
}

fn mockEndpointTransport(ctx: usize, payload: []const u8): bool {
    const ep = unsafe { ctx as *MockBidiEndpoint! };
    return ep.onSend(payload);
}

struct EventCounter {
    exact_hits: usize = 0,
    prefix_hits: usize = 0,
    once_hits: usize = 0,
    pipe_hits: usize = 0,
}

fn onExactEvent(ctx: usize, ev: BidiEvent) {
    if (ev.method.len == 0) return;
    const c = unsafe { ctx as *EventCounter! };
    c.exact_hits += 1;
}

fn onPrefixEvent(ctx: usize, ev: BidiEvent) {
    if (ev.method.len == 0) return;
    const c = unsafe { ctx as *EventCounter! };
    c.prefix_hits += 1;
}

fn onOnceEvent(ctx: usize, ev: BidiEvent) {
    if (ev.method.len == 0) return;
    const c = unsafe { ctx as *EventCounter! };
    c.once_hits += 1;
}

fn onPipeEvent(ctx: usize, ev: BidiEvent) {
    if (ev.method.len == 0) return;
    const c = unsafe { ctx as *EventCounter! };
    c.pipe_hits += 1;
}

fn testSimdScannerAndCodec(): !void {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    // 1a. 16-lane SIMD indexOfByte & indexOfBidiDelimiter across >32 byte buffers
    const sample = "                {\"type\":\"event\",\"method\":\"browsingContext.load\",\"params\":{}}";
    const brace_pos = BidiFrameScanner.indexOfByte(sample, '{') orelse 999;
    expect_eq(brace_pos, 16);
    const delim_pos = BidiFrameScanner.indexOfBidiDelimiter(sample) orelse 999;
    expect_eq(delim_pos, 16);
    expect_eq(BidiFrameScanner.indexOfByte("abcdefgh", 'z') == null, true);

    // 1b. Encode command to stack buffer & heap buffer, then round-trip decode
    let stack_buf: [256]u8 = undefined;
    const cmd = BidiCommand{
        id: 42,
        method: "browsingContext.getTree",
        params_json: "{\"maxDepth\":2}",
    };
    const n = BidiFrameScanner.encodeCommand(cmd, &stack_buf)?;
    const decoded_cmd = BidiFrameScanner.decodeMessage(stack_buf[0..n])?;
    expect_eq(decoded_cmd.msg_type, BidiMessageType.Command);
    expect_eq(decoded_cmd.id, 42);
    expect_eq(std.mem.eql(u8, decoded_cmd.method, "browsingContext.getTree"), true);

    const heap_cmd = BidiFrameScanner.encodeCommandAlloc(alloc, cmd)?;
    expect_eq(std.mem.eql(u8, heap_cmd, stack_buf[0..n]), true);
    alloc.free(heap_cmd);

    // 1c. Decode success, error (with & without id), event & CDP bridge event
    const ok_msg = BidiFrameScanner.decodeMessage("{\"type\":\"success\",\"id\":7,\"result\":{\"ready\":true}}")?;
    expect_eq(ok_msg.isSuccess(), true);
    expect_eq(ok_msg.isResponse(), true);
    expect_eq(ok_msg.toSuccessResponse().id, 7);

    const err_msg = BidiFrameScanner.decodeMessage("{\"type\":\"error\",\"id\":null,\"error\":\"invalid session id\",\"message\":\"gone\",\"stacktrace\":\"trace\"}")?;
    expect_eq(err_msg.isError(), true);
    expect_eq(err_msg.has_id, false);
    expect_eq(std.mem.eql(u8, err_msg.toErrorResponse().error_code, "invalid session id"), true);

    const cdp_ev = BidiFrameScanner.decodeMessage("{\"type\":\"event\",\"method\":\"goog:cdp.Runtime.consoleAPICalled\",\"params\":{}}")?;
    expect_eq(cdp_ev.isEvent(), true);
    expect_eq(cdp_ev.isCdpEvent(), true);

    // 1d. Invalid frames & JSON escaping helpers
    let bad_frame = false;
    * = BidiFrameScanner.decodeMessage("not-json") catch {
        bad_frame = true;
    };
    expect_eq(bad_frame, true);

    let esc_buf: [64]u8 = undefined;
    const esc_len = bidiWriteJsonEscaped(&esc_buf, 0, "a\"b\\c\n\t")?;
    expect_eq(std.mem.eql(u8, esc_buf[0..esc_len], "a\\\"b\\\\c\\n\\t"), true);

    let str_buf: [8]u8 = undefined;
    const str_len = bidiWriteStr(&str_buf, 0, "bidi")?;
    expect_eq(std.mem.eql(u8, str_buf[0..str_len], "bidi"), true);

    // 1e. Enum parsers & helpers
    expect_eq(parseUserPromptType("confirm"), UserPromptType.Confirm);
    expect_eq(parseUserPromptType("beforeunload"), UserPromptType.BeforeUnload);
    expect_eq(parseRealmType("service-worker"), RealmType.ServiceWorker);
    expect_eq(parseLogLevel("error"), LogLevel.Error);
    expect_eq(bidiMouseButtonCode(BidiMouseButton.Right), 2);

    expect_eq(dba.deinit() == .ok, true);
}

fn testConnectionRoutingAndCorrelation(): !void {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    let conn = BidiConnection.init(alloc, "ws://127.0.0.1:9222/session");
    conn.markConnected();
    expect_eq(conn.state, BidiConnectionState.Connected);

    let counter = EventCounter{};
    const c_ptr = unsafe { @intFromPtr(&counter) };
    conn.on("browsingContext.load", onExactEvent, c_ptr)?;
    conn.on("browsingContext.*", onPrefixEvent, c_ptr)?;
    conn.once("*", onOnceEvent, c_ptr)?;
    conn.pipeTo(onPipeEvent, c_ptr)?;

    // Dispatch two browsingContext events
    const ev1 = conn.onMessage("{\"type\":\"event\",\"method\":\"browsingContext.load\",\"params\":{\"context\":\"c1\"}}")?;
    const ev2 = conn.onMessage("{\"type\":\"event\",\"method\":\"browsingContext.domContentLoaded\",\"params\":{\"context\":\"c1\"}}")?;
    expect_eq(ev1.isEvent(), true);
    expect_eq(ev2.isEvent(), true);
    expect_eq(counter.exact_hits, 1);
    expect_eq(counter.prefix_hits, 2);
    expect_eq(counter.once_hits, 1);
    expect_eq(counter.pipe_hits, 2);
    expect_eq(conn.total_events, 2);

    // Async sendCommand + pending correlation + error response
    let out_buf: [256]u8 = undefined;
    const req1 = conn.sendCommand("session.status", "{}", &out_buf)?;
    const req2 = conn.sendCommand("session.bad", "{}", &out_buf)?;
    expect_eq(conn.pendingCount(), 2);

    const r1 = conn.onMessage("{\"type\":\"success\",\"id\":1,\"result\":{\"ready\":true}}")?;
    const r2 = conn.onMessage("{\"type\":\"error\",\"id\":2,\"error\":\"unknown command\",\"message\":\"bad method\"}")?;
    expect_eq(r1.isSuccess(), true);
    expect_eq(r2.isError(), true);
    expect_eq(conn.pendingCount(), 0);

    const p1 = conn.takePending(req1).?;
    expect_eq(p1.completed, true);
    expect_eq(p1.is_error, false);

    const p2 = conn.takePending(req2).?;
    expect_eq(p2.completed, true);
    expect_eq(p2.is_error, true);
    expect_eq(std.mem.eql(u8, p2.error_code, "unknown command"), true);

    // Closing connection emits closed event and rejects further commands
    conn.close();
    expect_eq(conn.closed(), true);
    let closed_err = false;
    * = conn.sendCommand("session.status", "{}", &out_buf) catch |e| {
        closed_err = (e == BidiError.ConnectionClosed);
    };
    expect_eq(closed_err, true);

    conn.deinit();
    expect_eq(dba.deinit() == .ok, true);
}

fn testSessionBrowserAndUserContext(): !void {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    let conn = BidiConnection.init(alloc, "ws://127.0.0.1:9222/session");
    let ep = MockBidiEndpoint{};
    ep.conn = *conn;
    ep.has_conn = true;
    conn.setTransport(mockEndpointTransport, unsafe { @intFromPtr(&ep) });

    let session = BidiSession.init(*conn);
    const st = session.status()?;
    expect_eq(st.ready, true);
    expect_eq(std.mem.eql(u8, st.message, "cap:bidi ready"), true);

    session.start(SessionCapabilitiesRequest{
        accept_insecure_certs: true,
        browser_name: "chromium",
    })?;
    expect_eq(std.mem.eql(u8, session.id(), "cap-bidi-001"), true);
    expect_eq(std.mem.eql(u8, session.browserName(), "chromium"), true);
    expect_eq(session.accept_insecure_certs, true);

    const evs: [2][]const u8 = .{ "browsingContext.load", "network.beforeRequestSent" };
    session.subscribe(&evs, &.{})?;
    session.unsubscribe(&evs)?;

    let browser = BidiBrowser.init(alloc, *session);
    const initial_count = browser.getUserContexts()?;
    expect_eq(initial_count, 2);
    expect_eq(browser.hasUserContext("uc-tenant-a"), true);

    let uc = browser.createUserContext(CreateUserContextParams{
        accept_insecure_certs: true,
        has_proxy: true,
        proxy: ProxyConfiguration{
            proxy_type: ProxyType.Manual,
            http_proxy: "127.0.0.1:8080",
        },
    })?;
    expect_eq(std.mem.eql(u8, uc.id(), "uc-isolated-9"), true);
    expect_eq(uc.isDefault(), false);
    expect_eq(browser.userContextCount(), 3);

    let tab_id_buf: [64]u8 = undefined;
    const tab_id = uc.createBrowsingContext(CreateContextType.Tab, false, &tab_id_buf)?;
    expect_eq(std.mem.eql(u8, tab_id, "ctx-root-1"), true);

    const cookies_raw = uc.getCookiesRaw()?;
    expect_eq(std.mem.indexOf(u8, cookies_raw, "sid") != null, true);
    uc.setPermission("notifications", "granted", "https://cap.dev")?;

    browser.setDownloadBehavior(DownloadBehaviorParams{
        policy: DownloadBehaviorPolicy.Allowed,
        destination_folder: "/tmp/cap-dl",
    })?;

    browser.removeUserContext(uc.id())?;
    expect_eq(browser.hasUserContext("uc-isolated-9"), false);

    browser.close()?;
    expect_eq(browser.closed, true);
    session.end()?;
    expect_eq(session.ended, true);

    browser.deinit();
    conn.deinit();
    expect_eq(dba.deinit() == .ok, true);
}

fn testBrowsingContextRealmAndDialog(): !void {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    let conn = BidiConnection.init(alloc, "ws://127.0.0.1:9222/session");
    let ep = MockBidiEndpoint{};
    ep.conn = *conn;
    ep.has_conn = true;
    conn.setTransport(mockEndpointTransport, unsafe { @intFromPtr(&ep) });

    let session = BidiSession.init(*conn);
    session.start(SessionCapabilitiesRequest{})?;

    let ctx = BidiBrowsingContext.create(*session, CreateContextType.Tab, "default", false)?;
    expect_eq(std.mem.eql(u8, ctx.id(), "ctx-root-1"), true);

    let nav = ctx.navigate("https://cap.dev/bidi", ReadinessState.Complete)?;
    expect_eq(nav.state, BidiNavigationState.Loaded);
    expect_eq(std.mem.eql(u8, nav.id(), "nav-101"), true);
    expect_eq(std.mem.eql(u8, ctx.url(), "https://cap.dev/bidi"), true);

    // Navigation state transitions via events
    nav.applyEvent("browsingContext.fragmentNavigated", "{\"navigation\":\"nav-101\",\"url\":\"https://cap.dev/bidi#top\",\"timestamp\":1700001}");
    expect_eq(nav.state, BidiNavigationState.FragmentNavigated);
    expect_eq(nav.timestamp, 1700001);
    expect_eq(std.mem.eql(u8, nav.url(), "https://cap.dev/bidi#top"), true);

    const reload_res = ctx.reload(true, ReadinessState.Interactive)?;
    expect_eq(std.mem.eql(u8, reload_res.navigation, "nav-102"), true);
    ctx.activate()?;
    ctx.traverseHistory(-1)?;

    // Viewport, screenshot (with clip) & print
    ctx.setViewport(SetViewportParams{
        width: 1440,
        height: 900,
        device_pixel_ratio: 2.0,
    })?;
    const png_b64 = ctx.captureScreenshot(CaptureScreenshotParams{
        origin: CaptureScreenshotOrigin.Document,
        clip: CaptureScreenshotClip{ enabled: true, x: 0.0, y: 0.0, width: 400.0, height: 300.0 },
    })?;
    expect_eq(std.mem.eql(u8, png_b64, "iVBORw0KGgoCapBidiPng=="), true);

    const pdf_b64 = ctx.print(PrintParams{
        background: true,
        orientation: PrintOrientation.Landscape,
    })?;
    expect_eq(std.mem.eql(u8, pdf_b64, "JVBERi0xLjQCapBidiPdf=="), true);

    // Frame facade & CSS locator
    let frame = BidiFrame.init(*ctx, "main-frame");
    expect_eq(std.mem.eql(u8, frame.name(), "main-frame"), true);
    expect_eq(frame.detached(), false);
    const nodes = frame.locateCss("button.submit", 5)?;
    expect_eq(std.mem.indexOf(u8, nodes, "shared-el-7") != null, true);

    // Script evaluate (success + exception), callFunction, preload & disown
    const ok_eval = ctx.evaluate("document.title", true)?;
    expect_eq(ok_eval.kind, EvaluateResultKind.Success);
    expect_eq(std.mem.eql(u8, ok_eval.result.value_raw, "cap-ok"), true);

    const err_eval = ctx.evaluate("throw new Error()", true)?;
    expect_eq(err_eval.kind, EvaluateResultKind.Exception);
    expect_eq(err_eval.exception.line_number, 2);
    expect_eq(err_eval.exception.column_number, 8);

    const fn_res = ctx.callFunction("() => 99", "[]", true)?;
    expect_eq(std.mem.eql(u8, fn_res.result.value_raw, "99"), true);

    const preload_id = ctx.addPreloadScript("() => {}", "isolated-sandbox")?;
    expect_eq(std.mem.eql(u8, preload_id, "preload-77"), true);

    const handles: [1][]const u8 = .{"h-01"};
    ctx.disown(&handles)?;

    // Dialog accept
    let dlg = BidiDialog.init(*session, ctx.id(), UserPromptType.Prompt, "Enter name");
    expect_eq(std.mem.eql(u8, dlg.message(), "Enter name"), true);
    dlg.accept("alice")?;
    expect_eq(dlg.handled, true);

    ctx.close(false)?;
    expect_eq(ctx.closed, true);
    expect_eq(frame.detached(), true);

    conn.deinit();
    expect_eq(dba.deinit() == .ok, true);
}

fn testNetworkInterception(): !void {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    let conn = BidiConnection.init(alloc, "ws://127.0.0.1:9222/session");
    let ep = MockBidiEndpoint{};
    ep.conn = *conn;
    ep.has_conn = true;
    conn.setTransport(mockEndpointTransport, unsafe { @intFromPtr(&ep) });

    let session = BidiSession.init(*conn);
    session.start(SessionCapabilitiesRequest{})?;

    let net = BidiNetworkIntercept.init(alloc, *session);
    const phases: [3]InterceptPhase = .{
        InterceptPhase.BeforeRequestSent,
        InterceptPhase.ResponseStarted,
        InterceptPhase.AuthRequired,
    };
    const ctxs: [1][]const u8 = .{"ctx-root-1"};
    const patterns: [2]UrlPattern = .{
        UrlPattern{ pattern_type: UrlPatternType.String, pattern: "https://api.cap.dev/*" },
        UrlPattern{ pattern_type: UrlPatternType.Pattern, protocol: "https", hostname: "cdn.cap.dev", pathname: "/assets/*" },
    };

    const rule_id = net.addIntercept(&phases, &ctxs, &patterns)?;
    expect_eq(std.mem.eql(u8, rule_id, "ic-rule-55"), true);
    expect_eq(net.activeCount(), 1);
    expect_eq(net.hasIntercept("ic-rule-55"), true);

    // Parse beforeRequestSent event JSON into BidiRequest
    const req_ev_json = "{\"context\":\"ctx-root-1\",\"isBlocked\":true,\"navigation\":\"nav-101\",\"redirectCount\":1,\"request\":{\"request\":\"req-88\",\"url\":\"https://api.cap.dev/data\",\"method\":\"POST\"}}";
    let req = BidiRequest.fromEventJson(*session, req_ev_json)?;
    expect_eq(std.mem.eql(u8, req.id(), "req-88"), true);
    expect_eq(std.mem.eql(u8, req.method(), "POST"), true);
    expect_eq(req.is_blocked, true);
    expect_eq(req.redirect_count, 1);

    const hdrs: [1]BidiHeader = .{
        BidiHeader{ name: "X-Cap-Bidi", value: "1" },
    };
    req.continueRequest(ContinueRequestParams{
        method: "PUT",
        body: "{\"v\":1}",
        headers: &hdrs,
    })?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "network.continueRequest"), true);
    expect_eq(req.handled, true);

    req.provideResponse(ProvideResponseParams{
        status_code: 201,
        reason_phrase: "Created",
        body: "{\"ok\":true}",
        headers: &hdrs,
    })?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "network.provideResponse"), true);

    req.continueWithAuth(ContinueWithAuthParams{
        action: AuthAction.ProvideCredentials,
        username: "admin",
        password: "secret",
    })?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "network.continueWithAuth"), true);

    req.failRequest()?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "network.failRequest"), true);

    // Parse responseStarted event JSON into BidiResponse & override
    const resp_ev_json = "{\"request\":{\"request\":\"req-88\"},\"response\":{\"url\":\"https://api.cap.dev/data\",\"status\":200,\"statusText\":\"OK\",\"fromCache\":true,\"bytesReceived\":512,\"protocol\":\"h2\",\"mimeType\":\"application/json\"}}";
    let resp = BidiResponse.fromEventJson(*session, resp_ev_json)?;
    expect_eq(resp.status, 200);
    expect_eq(resp.ok(), true);
    expect_eq(resp.from_cache, true);
    expect_eq(resp.bytes_received, 512);
    resp.continueResponse(ContinueResponseParams{
        status_code: 200,
        reason_phrase: "OK",
        headers: &hdrs,
    })?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "network.continueResponse"), true);

    net.removeIntercept(rule_id)?;
    expect_eq(net.activeCount(), 0);

    net.deinit();
    conn.deinit();
    expect_eq(dba.deinit() == .ok, true);
}

fn testInputActions(): !void {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    let conn = BidiConnection.init(alloc, "ws://127.0.0.1:9222/session");
    let ep = MockBidiEndpoint{};
    ep.conn = *conn;
    ep.has_conn = true;
    conn.setTransport(mockEndpointTransport, unsafe { @intFromPtr(&ep) });

    let session = BidiSession.init(*conn);
    session.start(SessionCapabilitiesRequest{})?;

    // W3C Unicode PUA key value mapping
    expect_eq(std.mem.eql(u8, getBidiKeyJsonValue("Enter"), "\\uE006"), true);
    expect_eq(std.mem.eql(u8, getBidiKeyJsonValue("Backspace"), "\\uE003"), true);
    expect_eq(std.mem.eql(u8, getBidiKeyJsonValue("Escape"), "\\uE00C"), true);
    expect_eq(std.mem.eql(u8, getBidiKeyJsonValue("ArrowDown"), "\\uE015"), true);
    expect_eq(std.mem.eql(u8, getBidiKeyJsonValue("F12"), "\\uE03C"), true);
    expect_eq(std.mem.eql(u8, getBidiKeyJsonValue("Space"), " "), true);

    let input = BidiInput.init(*session, "ctx-root-1");
    expect_eq(std.mem.eql(u8, input.contextId(), "ctx-root-1"), true);

    input.keyboard.down("Shift")?;
    input.keyboard.press("Enter", 10)?;
    input.keyboard.up("Shift")?;
    input.keyboard.typeText("CP!", 5)?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "input.performActions"), true);
    expect_eq(std.mem.indexOf(u8, ep.lastPayload(), "\"keyDown\"") != null, true);

    input.mouse.move(100.0, 200.0, 20)?;
    expect_eq(input.mouse.x, 100.0);
    expect_eq(input.mouse.y, 200.0);

    input.mouse.down(BidiMouseButton.Left)?;
    expect_eq(input.mouse.pressed_buttons, 1);
    input.mouse.up(BidiMouseButton.Left)?;
    expect_eq(input.mouse.pressed_buttons, 0);

    input.mouse.click(320.0, 240.0, BidiMouseButton.Right, 2)?;
    expect_eq(input.mouse.x, 320.0);
    expect_eq(input.mouse.y, 240.0);

    input.mouse.wheel(0, 120)?;
    expect_eq(std.mem.indexOf(u8, ep.lastPayload(), "\"deltaY\":120") != null, true);

    input.performActionsRaw("[{\"type\":\"none\",\"id\":\"pause\",\"actions\":[{\"type\":\"pause\",\"duration\":15}]}]")?;
    input.releaseActions()?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "input.releaseActions"), true);

    const files: [2][]const u8 = .{ "/tmp/a.txt", "/tmp/b.png" };
    input.setFiles("shared-el-7", &files)?;
    expect_eq(std.mem.eql(u8, ep.lastMethod(), "input.setFiles"), true);
    expect_eq(std.mem.indexOf(u8, ep.lastPayload(), "shared-el-7") != null, true);

    conn.deinit();
    expect_eq(dba.deinit() == .ok, true);
}

pub fn main() {
    test("1. cap:bidi SIMD frame scanner, JSON-RPC codec & protocol helpers", () => {
        testSimdScannerAndCodec() catch unreachable;
    });
    test("2. cap:bidi BidiConnection correlation, error handling & event routing", () => {
        testConnectionRoutingAndCorrelation() catch unreachable;
    });
    test("3. cap:bidi BidiSession, BidiBrowser & BidiUserContext lifecycle", () => {
        testSessionBrowserAndUserContext() catch unreachable;
    });
    test("4. cap:bidi BidiBrowsingContext, Navigation, Frame, Realm & Dialog", () => {
        testBrowsingContextRealmAndDialog() catch unreachable;
    });
    test("5. cap:bidi BidiNetworkIntercept, BidiRequest & BidiResponse", () => {
        testNetworkInterception() catch unreachable;
    });
    test("6. cap:bidi BidiInput, BidiKeyboard PUA keys, BidiMouse & setFiles", () => {
        testInputActions() catch unreachable;
    });
}
