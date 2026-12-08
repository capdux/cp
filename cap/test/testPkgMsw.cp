// Comprehensive tests for packages/msw (npm/msw@3.0.10 pure-CP port)
const std = @import("std");
import {
    MswError,
    HttpMethods,
    ResponseType,
    DelayMode,
    UnhandledRequestStrategy,
    NetworkReadyState,
    MswHeaders,
    MswCookie,
    CookieStore,
    MswRequest,
    HttpResponseInit,
    MswResponse,
    MultipartField,
    parseMultipartData,
    LifeCycleEventKind,
    LifeCycleEventPayload,
    getHttpStatusMessage,
    getStatusCodeColor,
    parseUrl,
    isAbsoluteUrl,
    getAbsoluteUrl,
    normalizePath,
    getCleanUrlString,
    QueryParams,
    matchRequestUrl,
    isCommonAssetRequest,
    HttpResponse,
    HttpResponseBuilder,
    JsonObjectBuilder,
    delay,
    passthrough,
    isPassthroughResponse,
    bypass,
    isBypassRequest,
    serializeHttp1Response,
    parseHttp1Response,
    RequestHandlerOptions,
    ResponseResolutionContext,
    HttpResolverInfo,
    http,
    httpGetOnce,
    GraphQLOperationType,
    parseGraphQLQuery,
    parseGraphQLRequest,
    GraphQLErrorItem,
    graphqlData,
    graphqlErrors,
    GraphQLResolverInfo,
    graphql,
    GraphQLSubscriptionMessageType,
    GraphQLSubscriptionSession,
    WebSocketData,
    WebSocketConnection,
    WebSocketClientHandle,
    WebSocketRoomManager,
    truncateMessage,
    isWebSocketUpgradeRequest,
    ws,
    SseEventMessage,
    formatSseMessage,
    parseSseStream,
    SseStreamParser,
    SseClient,
    SseResolverInfo,
    sse,
    createSseRequest,
    SseReconnectTracker,
    AnyHandler,
    SetupServerOptions,
    SetupServer,
    setupServer,
    getResponse,
    SetupWorker,
    validateWorkerScope,
    shouldInvalidateWorker,
    HttpNetworkFrame,
    NetworkApi,
} from "../../packages/msw/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED:\n  actual:   '{s}'\n  expected: '{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn userDetailResolver(alloc: std.mem.Allocator, info: *const HttpResolverInfo): anyerror!(MswResponse?) {
    const uid = info.params.get("id") ?? "unknown";
    let jb = try JsonObjectBuilder.init(alloc);
    defer jb.deinit(alloc);
    * = try jb.addString(alloc, "id", uid);
    * = try jb.addString(alloc, "role", "admin");
    * = try jb.addBool(alloc, "active", true);
    let res = try jb.intoResponse(alloc, HttpResponseInit { status: 200 });
    try res.setHeader(alloc, "set-cookie", "session=abc123; Path=/; HttpOnly");
    return res;
}

fn overrideOnceResolver(alloc: std.mem.Allocator, info: *const HttpResolverInfo): anyerror!(MswResponse?) {
    * = info;
    return try HttpResponse.text(alloc, "once-override", HttpResponseInit { status: 201 });
}

fn passthroughResolver(alloc: std.mem.Allocator, info: *const HttpResolverInfo): anyerror!(MswResponse?) {
    * = info;
    return try passthrough(alloc);
}

fn gqlGetUserResolver(alloc: std.mem.Allocator, info: *const GraphQLResolverInfo): anyerror!(MswResponse?) {
    if (!std.mem.eql(u8, info.operation_name, "GetUser")) return null;
    return try graphqlData(alloc, "{\"user\":{\"id\":\"42\",\"name\":\"Ada\"}}", null);
}

fn gqlUpdateUserResolver(alloc: std.mem.Allocator, info: *const GraphQLResolverInfo): anyerror!(MswResponse?) {
    * = info;
    const errs: [1]GraphQLErrorItem = [
        GraphQLErrorItem { message: "Forbidden", code: "FORBIDDEN", path: "updateUser" },
    ];
    return try graphqlErrors(alloc, &errs, HttpResponseInit { status: 403 });
}

fn wsOnConnectEcho(alloc: std.mem.Allocator, conn: *WebSocketConnection): anyerror!void {
    const room = conn.params.get("room") ?? "lobby";
    const greeting = try std.fmt.allocPrint(alloc, "welcome:{s}", .{ room });
    defer alloc.free(greeting);
    try conn.client.send(alloc, greeting);
}

fn wsOnMessageEcho(alloc: std.mem.Allocator, client: *WebSocketClientHandle, data: *const WebSocketData): anyerror!void {
    const reply = try std.fmt.allocPrint(alloc, "echo:{s}", .{ data.asText() });
    defer alloc.free(reply);
    try client.send(alloc, reply);
}

fn sseStreamResolver(alloc: std.mem.Allocator, info: *const SseResolverInfo): anyerror!void {
    try info.client.send(alloc, SseEventMessage {
        id: "evt-1",
        event: "greeting",
        data: "hello\nworld",
        retry: 1500,
    });
    try info.client.sendData(alloc, "second-message");
    info.client.close();
}

let g_lifecycle_start_count: usize = 0;
let g_lifecycle_mocked_count: usize = 0;

fn onRequestStart(payload: *const LifeCycleEventPayload) {
    * = payload;
    g_lifecycle_start_count += 1;
}

fn onResponseMocked(payload: *const LifeCycleEventPayload) {
    * = payload;
    g_lifecycle_mocked_count += 1;
}

fn testUrlMatchingAndHelpers(alloc: std.mem.Allocator): !void {
    try assertTrue(isAbsoluteUrl("https://api.example.com/v1/users"));
    try assertTrue(isAbsoluteUrl("ws://localhost:8080/chat"));
    try assertTrue(!isAbsoluteUrl("/api/users"));

    const abs = try getAbsoluteUrl(alloc, "/users/42", "https://api.example.com/v1");
    defer alloc.free(abs);
    try assertEqStr(abs, "https://api.example.com/users/42");

    const clean = try getCleanUrlString(alloc, "https://api.example.com/users?page=2#top");
    defer alloc.free(clean);
    try assertEqStr(clean, "https://api.example.com/users");

    let m1 = try matchRequestUrl(alloc, "https://api.example.com/orgs/acme/repos/cp?sort=asc", "https://api.example.com/orgs/:org/repos/:repo", null);
    defer m1.deinit(alloc);
    try assertTrue(m1.matches);
    try assertEqStr(m1.params.get("org").?, "acme");
    try assertEqStr(m1.params.get("repo").?, "cp");

    let m2 = try matchRequestUrl(alloc, "https://cdn.example.com/assets/app.js", "https://*.example.com/assets/*", null);
    defer m2.deinit(alloc);
    try assertTrue(m2.matches);

    let qp = try QueryParams.parse(alloc, "?q=hello+world&tag=cp");
    defer qp.deinit(alloc);
    try assertEqStr(qp.get("q").?, "hello world");
    try assertEqStr(qp.get("tag").?, "cp");

    let asset_req = try MswRequest.init(alloc, "GET", "https://example.com/static/logo.png");
    defer asset_req.deinit(alloc);
    try assertTrue(isCommonAssetRequest(alloc, &asset_req));

    let api_req = try MswRequest.init(alloc, "GET", "https://example.com/api/users");
    defer api_req.deinit(alloc);
    try assertTrue(!isCommonAssetRequest(alloc, &api_req));
}

fn testHttpResponseBuildersAndCodec(alloc: std.mem.Allocator): !void {
    let text_res = try HttpResponse.text(alloc, "hello msw", null);
    defer text_res.deinit(alloc);
    try assertTrue(text_res.status == 200);
    try assertEqStr(text_res.getHeader("content-type").?, "text/plain");
    try assertEqStr(text_res.getHeader("content-length").?, "9");
    try assertEqStr(text_res.text(), "hello msw");

    let json_res = try HttpResponse.json(alloc, "{\"ok\":true}", HttpResponseInit { status: 201 });
    defer json_res.deinit(alloc);
    try assertTrue(json_res.status == 201);
    try assertEqStr(json_res.getHeader("content-type").?, "application/json");
    try assertEqStr(getHttpStatusMessage(201), "Created");
    try assertEqStr(getStatusCodeColor(201), "#69AB32");
    try assertEqStr(getStatusCodeColor(404), "#E95F5D");

    let xml_res = try HttpResponse.xml(alloc, "<user/>", null);
    defer xml_res.deinit(alloc);
    try assertEqStr(xml_res.getHeader("content-type").?, "text/xml");

    let html_res = try HttpResponse.html(alloc, "<p>hi</p>", null);
    defer html_res.deinit(alloc);
    try assertEqStr(html_res.getHeader("content-type").?, "text/html");

    let bin_res = try HttpResponse.arrayBuffer(alloc, "ABC", null);
    defer bin_res.deinit(alloc);
    try assertEqStr(bin_res.getHeader("content-type").?, "application/octet-stream");
    try assertEqStr(bin_res.getHeader("content-length").?, "3");

    let err_res = try HttpResponse.errorResponse(alloc);
    defer err_res.deinit(alloc);
    try assertTrue(err_res.is_network_error);
    try assertTrue(err_res.response_type == ResponseType.Error);

    let redir = try HttpResponse.redirect(alloc, "/login", 302);
    defer redir.deinit(alloc);
    try assertTrue(redir.redirected());
    try assertEqStr(redir.getHeader("location").?, "/login");

    // Multipart formData round-trip
    let mf = MultipartField {
        name: try alloc.dupe(u8, "avatar"),
        filename: try alloc.dupe(u8, "pic.png"),
        content_type: try alloc.dupe(u8, "image/png"),
        data: try alloc.dupe(u8, "PNGDATA"),
    };
    defer mf.deinit(alloc);
    const fields: [1]MultipartField = [mf];
    let fd_res = try HttpResponse.formData(alloc, &fields, null);
    defer fd_res.deinit(alloc);
    try assertTrue(fd_res.body.len > 0);

    // Delay modes
    try assertTrue(delay(DelayMode.exact(250), 1).? == 250);
    const real_ms = delay(DelayMode.real(), 42).?;
    try assertTrue(real_ms >= 100 && real_ms <= 400);
    try assertTrue(delay(DelayMode.infinite(), 1) == null);

    // HTTP/1.1 wire serialize + parse round-trip
    const wire = try serializeHttp1Response(alloc, &json_res);
    defer alloc.free(wire);
    let parsed_res = try parseHttp1Response(alloc, wire);
    defer parsed_res.deinit(alloc);
    try assertTrue(parsed_res.status == 201);
    try assertEqStr(parsed_res.text(), "{\"ok\":true}");

    // Passthrough & bypass markers
    let pt = try passthrough(alloc);
    defer pt.deinit(alloc);
    try assertTrue(isPassthroughResponse(&pt));

    let orig_req = try MswRequest.init(alloc, "GET", "https://example.com/data");
    defer orig_req.deinit(alloc);
    let bp_req = try bypass(alloc, &orig_req);
    defer bp_req.deinit(alloc);
    try assertTrue(isBypassRequest(&bp_req));
}

fn testGraphQLParsingAndHandling(alloc: std.mem.Allocator): !void {
    let q_doc = try parseGraphQLQuery(alloc, "query GetUser($id: ID!) { user(id: $id) { id name } }", null);
    defer q_doc.deinit(alloc);
    try assertTrue(q_doc.operation_type == GraphQLOperationType.Query);
    try assertEqStr(q_doc.operation_name, "GetUser");
    try assertTrue(q_doc.variable_names.items.len == 1);
    try assertEqStr(q_doc.variable_names.items[0], "id");

    let req = try MswRequest.initWithBody(
        alloc,
        "POST",
        "https://api.example.com/graphql",
        "{\"query\":\"query GetUser($id: ID!) { user(id: $id) { name } }\",\"variables\":{\"id\":\"42\"}}",
    );
    defer req.deinit(alloc);
    try req.setHeader(alloc, "content-type", "application/json");

    let parsed_req = (try parseGraphQLRequest(alloc, &req)).?;
    defer parsed_req.deinit(alloc);
    try assertEqStr(parsed_req.operation_name, "GetUser");

    let mut_req = try MswRequest.initWithBody(
        alloc,
        "POST",
        "https://api.example.com/graphql",
        "{\"query\":\"mutation UpdateUser { updateUser { ok } }\"}",
    );
    defer mut_req.deinit(alloc);
    try mut_req.setHeader(alloc, "content-type", "application/json");

    let link = try graphql.link(alloc, "https://api.example.com/graphql");
    defer link.deinit(alloc);

    let qh = try link.query(alloc, "GetUser", gqlGetUserResolver, null);
    let mh = try link.mutation(alloc, "UpdateUser", gqlUpdateUserResolver, null);
    let mut_handlers: [2]AnyHandler = [
        AnyHandler.fromGraphQL(qh),
        AnyHandler.fromGraphQL(mh),
    ];
    defer {
        mut_handlers[0].deinit(alloc);
        mut_handlers[1].deinit(alloc);
    }

    let q_resp = (try getResponse(alloc, &mut_handlers, &req, null)).?;
    defer q_resp.deinit(alloc);
    try assertTrue(q_resp.status == 200);
    try assertEqStr(q_resp.text(), "{\"data\":{\"user\":{\"id\":\"42\",\"name\":\"Ada\"}}}");

    let m_resp = (try getResponse(alloc, &mut_handlers, &mut_req, null)).?;
    defer m_resp.deinit(alloc);
    try assertTrue(m_resp.status == 403);

    // GraphQL Subscription session (`graphql-transport-ws`)
    let sub_sess = GraphQLSubscriptionSession.init();
    defer sub_sess.deinit(alloc);
    const t1 = try sub_sess.handleClientFrame(alloc, "{\"type\":\"connection_init\"}");
    try assertTrue(t1 == GraphQLSubscriptionMessageType.ConnectionInit);
    try assertTrue(sub_sess.acknowledged);
    const t2 = try sub_sess.handleClientFrame(
        alloc,
        "{\"type\":\"subscribe\",\"id\":\"sub-1\",\"payload\":{\"query\":\"subscription OnMsg { messageAdded { id } }\"}}",
    );
    try assertTrue(t2 == GraphQLSubscriptionMessageType.Subscribe);
    try assertTrue(sub_sess.activeCount() == 1);
    const pushed = try sub_sess.broadcastToOperation(alloc, "OnMsg", "{\"messageAdded\":{\"id\":\"1\"}}");
    try assertTrue(pushed == 1);
    try sub_sess.emitComplete(alloc, "sub-1");
    try assertTrue(sub_sess.activeCount() == 0);
}

fn testWebSocketAndSse(alloc: std.mem.Allocator): !void {
    // WebSocket link + broadcast + rooms + truncation
    let chat = try ws.link(alloc, "wss://chat.example.com/rooms/:room");
    defer chat.deinit(alloc);
    try chat.onConnection(alloc, wsOnConnectEcho);
    try chat.onMessage(alloc, wsOnMessageEcho);

    const c1 = (try chat.dispatchConnect(alloc, "wss://chat.example.com/socket.io/rooms/general", "json", null)).?;
    defer alloc.free(c1);
    const c2 = (try chat.dispatchConnect(alloc, "wss://chat.example.com/rooms/general", "json", null)).?;
    defer alloc.free(c2);
    try assertTrue(chat.clients.activeCount() == 2);

    let msg = try WebSocketData.text(alloc, "ping");
    defer msg.deinit(alloc);
    try chat.dispatchClientMessage(alloc, c1, &msg, 1000);
    try assertEqStr(chat.clients.getClient(c1).?.lastSentText().?, "echo:ping");

    const b_sent = try chat.broadcastExcept(alloc, c1, "announcement");
    try assertTrue(b_sent == 1);
    try assertEqStr(chat.clients.getClient(c2).?.lastSentText().?, "announcement");

    let rooms = WebSocketRoomManager.init();
    defer rooms.deinit(alloc);
    try rooms.join(alloc, "vip", c1);
    try assertTrue(rooms.memberCount("vip") == 1);

    const trunc = try truncateMessage(alloc, "0123456789abcdef0123456789abcdefEXTRA", 32);
    defer alloc.free(trunc);
    try assertTrue(trunc.len == 35);

    let upg_req = try MswRequest.init(alloc, "GET", "http://localhost/ws");
    defer upg_req.deinit(alloc);
    try upg_req.setHeader(alloc, "upgrade", "websocket");
    try upg_req.setHeader(alloc, "connection", "Upgrade");
    try upg_req.setHeader(alloc, "sec-websocket-key", "dGhlIHNhbXBsZSBub25jZQ==");
    try assertTrue(isWebSocketUpgradeRequest(&upg_req));

    // SSE framing, incremental parsing, handler, and Last-Event-ID replay
    let sse_h = try sse(alloc, "https://api.example.com/events", sseStreamResolver, null);
    defer sse_h.deinit(alloc);

    let sse_req = try createSseRequest(alloc, "https://api.example.com/events", null);
    defer sse_req.deinit(alloc);

    let sse_exec = try sse_h.run(alloc, &sse_req, "req-sse-1", ResponseResolutionContext { quiet: true });
    defer sse_exec.deinit(alloc);
    try assertTrue(sse_exec.matched);
    const sse_res = sse_exec.response.?;
    try assertEqStr(sse_res.getHeader("content-type").?, "text/event-stream");

    const parsed_events = try parseSseStream(alloc, sse_res.text());
    defer {
        let i: usize = 0;
        while (i < parsed_events.len) : (i += 1) {
            let ev = parsed_events[i];
            ev.deinit(alloc);
        }
        alloc.free(parsed_events);
    }
    try assertTrue(parsed_events.len == 2);
    try assertEqStr(parsed_events[0].eventType(), "greeting");
    try assertEqStr(parsed_events[0].data, "hello\nworld");
    try assertEqStr(parsed_events[0].id, "evt-1");
    try assertTrue(parsed_events[0].retry.? == 1500);
    try assertEqStr(parsed_events[1].eventType(), "message");
    try assertEqStr(parsed_events[1].data, "second-message");

    // Resumable Last-Event-ID replay
    let tracker = SseReconnectTracker.init(2000);
    defer tracker.deinit(alloc);
    try tracker.recordEvent(alloc, "1", "tick", "a");
    try tracker.recordEvent(alloc, "2", "tick", "b");
    try tracker.recordEvent(alloc, "3", "tick", "c");
    let replay_client = try SseClient.init(alloc, "cli-1");
    defer replay_client.deinit(alloc);
    const replayed = try tracker.replayAfter(alloc, "1", &replay_client);
    try assertTrue(replayed == 2);
}

fn testSetupServerAndWorkerLifecycle(alloc: std.mem.Allocator): !void {
    let initial_http = try http.get(alloc, "https://api.example.com/users/:id", userDetailResolver, null);
    let initial_arr: [1]AnyHandler = [AnyHandler.fromHttp(initial_http)];
    defer {
        initial_arr[0].deinit(alloc);
    }

    let server = try setupServer(alloc, &initial_arr);
    defer server.deinit(alloc);

    try server.events.on(alloc, LifeCycleEventKind.RequestStart, onRequestStart);
    try server.events.on(alloc, LifeCycleEventKind.ResponseMocked, onResponseMocked);

    try server.listen(SetupServerOptions {
        on_unhandled_request: UnhandledRequestStrategy.Warn,
        quiet: false,
    });
    try assertTrue(server.isListening());

    // 1. Base handler match + cookie persistence
    let req1 = try MswRequest.init(alloc, "GET", "https://api.example.com/users/99");
    defer req1.deinit(alloc);
    let r1 = try server.handleRequest(alloc, &req1);
    defer r1.deinit(alloc);
    try assertTrue(r1.matched);
    try assertTrue(r1.response.?.status == 200);
    try assertEqStr(r1.response.?.text(), "{\"id\":\"99\",\"role\":\"admin\",\"active\":true}");
    try assertTrue(server.cookie_store.count() == 1);
    try assertTrue(g_lifecycle_start_count >= 1);
    try assertTrue(g_lifecycle_mocked_count >= 1);

    // 2. Runtime `use()` with `once: true` + `restoreHandlers()`
    try server.useHttp(alloc, try httpGetOnce(alloc, "https://api.example.com/users/:id", overrideOnceResolver));
    let r2 = try server.handleRequest(alloc, &req1);
    defer r2.deinit(alloc);
    try assertTrue(r2.response.?.status == 201);
    try assertEqStr(r2.response.?.text(), "once-override");

    // Second call falls back to initial handler because `once` handler is spent
    let r3 = try server.handleRequest(alloc, &req1);
    defer r3.deinit(alloc);
    try assertTrue(r3.response.?.status == 200);

    // `restoreHandlers()` re-enables the `once` handler
    server.restoreHandlers();
    let r4 = try server.handleRequest(alloc, &req1);
    defer r4.deinit(alloc);
    try assertTrue(r4.response.?.status == 201);

    // 3. `resetHandlers()` removes runtime overrides
    try server.resetHandlers(alloc);
    try assertTrue(server.handlerCount() == 1);

    // 4. `boundary()` scope isolation
    try server.pushBoundary(alloc);
    try server.useHttp(alloc, try http.get(alloc, "https://api.example.com/users/:id", passthroughResolver, null));
    let r_pt = try server.handleRequest(alloc, &req1);
    defer r_pt.deinit(alloc);
    try assertTrue(r_pt.matched && r_pt.passthrough);
    try assertTrue(server.popBoundary(alloc));

    // After popping boundary, original handler is active again
    let r5 = try server.handleRequest(alloc, &req1);
    defer r5.deinit(alloc);
    try assertTrue(r5.matched && !r5.passthrough);

    // 5. `bypass(request)` skips interception
    let req_bp = try bypass(alloc, &req1);
    defer req_bp.deinit(alloc);
    let r_bp = try server.handleRequest(alloc, &req_bp);
    defer r_bp.deinit(alloc);
    try assertTrue(r_bp.bypassed && !r_bp.matched);

    // 6. Unhandled request warning
    let req_unknown = try MswRequest.init(alloc, "GET", "https://api.example.com/unknown");
    defer req_unknown.deinit(alloc);
    let r_un = try server.handleRequest(alloc, &req_unknown);
    defer r_un.deinit(alloc);
    try assertTrue(!r_un.matched && r_un.warning_message.len > 0);

    // 7. Browser worker scope & integrity checks
    try assertTrue(try validateWorkerScope(alloc, "https://app.example.com/admin/", "https://app.example.com/admin/users"));
    try assertTrue(!(try validateWorkerScope(alloc, "https://app.example.com/admin/", "https://app.example.com/public")));
    try assertTrue(shouldInvalidateWorker("sha256-old", "sha256-new"));
    try assertTrue(!shouldInvalidateWorker("sha256-same", "sha256-same"));

    // 8. MSW v3 NetworkApi + RequestRecorder
    let net = try NetworkApi.define(alloc, &initial_arr);
    defer net.deinit(alloc);
    try net.enable();
    let frame = try HttpNetworkFrame.init(alloc, "frame-1", &req1);
    defer frame.deinit(alloc);
    let net_res = try net.dispatchHttpFrame(alloc, &frame);
    defer net_res.deinit(alloc);
    try assertTrue(frame.is_handled);
    try assertTrue(net.recorder.countMatched() == 1);

    server.close();
    try assertTrue(!server.isListening());
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testUrlMatchingAndHelpers(alloc);
    try testHttpResponseBuildersAndCodec(alloc);
    try testGraphQLParsingAndHandling(alloc);
    try testWebSocketAndSse(alloc);
    try testSetupServerAndWorkerLifecycle(alloc);
    std.debug.print("PASS: testPkgMsw\n", .{});
}
