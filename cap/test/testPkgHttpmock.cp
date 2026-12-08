// Comprehensive tests for packages/httpmock (crates.io/httpmock@0.9.0)
const std = @import("std");
import {
    Method,
    HttpMockRequest,
    HttpMockResponse,
    HttpMockBytes,
    HttpMockRegex,
    JsonValue,
    CompiledRegex,
    MockServer,
    MockSet,
    When,
    Then,
    ForwardingRuleBuilder,
    ProxyRuleBuilder,
    RecordingRuleBuilder,
    HttpsConfigBuilder,
    GeneratingCertificateResolver,
    parseExtraSans,
    parseStandaloneCliArgs,
    formatStandaloneHelp,
    formatAccessLogLine,
    formatAccessLogJson,
    dispatchAdminJsonRequest,
    RemoteAdminRequestBuilder,
    parseCreatedIdFromResponse,
    mockDefinitionToJson,
    mockDefinitionFromJson,
    MockDefinition,
    MockScenario,
    FaultInjector,
    FaultKind,
    MockServerPool,
    whenGet,
    whenPost,
    whenBasicAuth,
    whenJsonContentType,
    thenJsonOk,
    thenProblemJson,
    thenCorsHeaders,
    thenSseEvent,
    diffStr,
    Tokenizer,
    createDiffResultOutput,
    serializeHttp1Request,
    parseHttp1Request,
    serializeHttp1Response,
    parseHttp1Response,
    computeCoverageReport,
    formatCoverageReport,
    verifyRecordedYamlPlayback,
} from "../../packages/httpmock/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED:\n  actual:   '{s}'\n  expected: '{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn specTranslate(when: *When, then: *Then): anyerror!void {
    * = try when.method(Method.GET);
    * = try when.path("/translate");
    * = try when.queryParam("word", "hello");
    * = try when.header("accept", "text/plain");
    * = try when.cookie("lang", "ja");

    * = then.status(200);
    * = try then.header("content-type", "text/plain");
    * = try then.body("ohi");
}

fn specCreateUser(when: *When, then: *Then): anyerror!void {
    * = try whenPost(when, "/api/v1/users");
    * = try whenJsonContentType(when);
    * = try when.jsonBodyIncludesStr("{\"role\":\"admin\",\"active\":true}");
    * = try when.pathMatches("^/api/v[0-9]+/users$");

    * = try thenJsonOk(then, "{\"id\":42,\"created\":true}");
}

fn dynamicEchoCallback(alloc: std.mem.Allocator, req: *const HttpMockRequest): anyerror!HttpMockResponse {
    let b = HttpMockResponse.builder(alloc);
    errdefer b.deinit();
    * = b.status(200);
    * = try b.header("x-echo-method", req.methodStr());
    * = try b.body(req.bodyBytes());
    return b.build();
}

fn customAuthPredicate(req: *const HttpMockRequest): bool {
    if (v := req.headerValue("x-custom-secret")) {
        return std.mem.eql(u8, v, "s3cr3t");
    }
    return false;
}

fn fakeUpstreamTransport(
    alloc: std.mem.Allocator,
    target_url: []const u8,
    req: *const HttpMockRequest,
): anyerror!HttpMockResponse {
    let b = HttpMockResponse.builder(alloc);
    errdefer b.deinit();
    * = b.status(200);
    * = try b.header("x-forwarded-target", target_url);
    if (inj := req.headerValue("x-injected")) {
        * = try b.header("x-seen-injected", inj);
    }
    * = try b.body("upstream-ok");
    return b.build();
}

fn testBasicMockingAndMatchers(alloc: std.mem.Allocator): !void {
    let server = try MockServer.start(alloc);
    defer server.deinit();
    try assertTrue(server.ping());

    let hello_mock = try server.mock(specTranslate);
    let user_mock = try server.mock(specCreateUser);

    // 1. Matching GET /translate?word=hello
    let req1 = try HttpMockRequest.new(alloc, Method.GET, "http://127.0.0.1:8080/translate?word=hello");
    defer req1.deinit(alloc);
    try req1.withHeader(alloc, "Accept", "text/plain");
    try req1.withHeader(alloc, "Cookie", "theme=dark; lang=ja");

    let resp1 = try server.handleRequest(&req1);
    defer resp1.deinit(alloc);
    try assertTrue(resp1.status == 200);
    try assertEqStr(resp1.bodyBytes(), "ohi");
    try hello_mock.assertCalledOnce(alloc);

    // 2. Non-matching request -> 404 + rich mismatch diagnostic
    let bad_req = try HttpMockRequest.new(alloc, Method.GET, "http://127.0.0.1:8080/translate?word=goodbye");
    defer bad_req.deinit(alloc);
    try bad_req.withHeader(alloc, "Accept", "text/plain");
    try bad_req.withHeader(alloc, "Cookie", "lang=ja");

    let bad_resp = try server.handleRequest(&bad_req);
    defer bad_resp.deinit(alloc);
    try assertTrue(bad_resp.status == 404);

    let ver = try hello_mock.checkHits(alloc, 2);
    defer ver.deinit(alloc);
    try assertTrue(!ver.passed);
    try assertTrue(ver.failure_message != null);
    try assertTrue(std.mem.indexOf(u8, ver.failure_message.?, "Query Parameter Mismatch") != null);
    try assertTrue(std.mem.indexOf(u8, ver.failure_message.?, "hello") != null);

    // 3. JSON partial matching + regex path matching
    let req2 = try HttpMockRequest.new(alloc, Method.POST, "/api/v1/users");
    defer req2.deinit(alloc);
    try req2.withHeader(alloc, "Content-Type", "application/json; charset=utf-8");
    try req2.setBody(alloc, "{\"name\":\"Alice\",\"role\":\"admin\",\"active\":true,\"extra\":123}");

    let resp2 = try server.handleRequest(&req2);
    defer resp2.deinit(alloc);
    try assertTrue(resp2.status == 200);
    try assertEqStr(resp2.bodyBytes(), "{\"id\":42,\"created\":true}");
    try user_mock.assertCalledOnce(alloc);

    // 4. Custom predicate + dynamic response callback + up_to_n_times
    let w = When.init(alloc);
    defer w.deinit();
    * = try w.post();
    * = try w.path("/echo");
    * = try w.isTrue(customAuthPredicate);

    let t = Then.init(alloc);
    defer t.deinit();
    * = t.respondWith(dynamicEchoCallback);

    let echo_mock = try server.mockFromBuilders(&w, &t);
    * = try echo_mock.upToNTimes(1);

    let req3 = try HttpMockRequest.new(alloc, Method.POST, "/echo");
    defer req3.deinit(alloc);
    try req3.withHeader(alloc, "x-custom-secret", "s3cr3t");
    try req3.setBody(alloc, "ping-payload");

    let resp3 = try server.handleRequest(&req3);
    defer resp3.deinit(alloc);
    try assertTrue(resp3.status == 200);
    try assertEqStr(resp3.bodyBytes(), "ping-payload");
    try assertEqStr(resp3.headerValue("x-echo-method").?, "POST");

    // Second call should miss because up_to_n_times == 1
    let resp3_again = try server.handleRequest(&req3);
    defer resp3_again.deinit(alloc);
    try assertTrue(resp3_again.status == 404);
    try assertTrue((try echo_mock.hits()) == 1);
}

fn testRegexDiffJsonAndHttp1Codec(alloc: std.mem.Allocator): !void {
    // Regex engine
    let re = try CompiledRegex.compile(alloc, "^/items/[0-9]{2,4}/(edit|view)$");
    defer re.deinit();
    try assertTrue(re.isMatch("/items/123/edit"));
    try assertTrue(re.isMatch("/items/99/view"));
    try assertTrue(!re.isMatch("/items/1/edit"));
    try assertTrue(!re.isMatch("/items/123/delete"));

    // Diff engine
    let dr = try diffStr(alloc, "line1\nline2\nline3", "line1\nline2-mod\nline3", Tokenizer.Line);
    defer dr.deinit(alloc);
    const rendered = try createDiffResultOutput(alloc, &dr);
    defer alloc.free(rendered);
    try assertTrue(std.mem.indexOf(u8, rendered, "- line2") != null);
    try assertTrue(std.mem.indexOf(u8, rendered, "+ line2-mod") != null);

    // JSON partial inclusion
    let exp_j = try JsonValue.parse(alloc, "{\"user\":{\"name\":\"Bob\"},\"tags\":[\"rust\"]}");
    defer exp_j.deinit(alloc);
    let act_j = try JsonValue.parse(alloc, "{\"user\":{\"name\":\"Bob\",\"id\":7},\"tags\":[\"cp\",\"rust\",\"zig\"],\"ok\":true}");
    defer act_j.deinit(alloc);
    try assertTrue(exp_j.isIncludedIn(&act_j));
    try assertTrue(!exp_j.equals(&act_j));

    // HTTP/1.1 wire codec roundtrip
    let raw_req = "POST /submit?a=1 HTTP/1.1\r\nHost: example.com\r\nContent-Type: text/plain\r\n\r\nhello-wire";
    let parsed_req = try parseHttp1Request(alloc, raw_req);
    defer parsed_req.deinit(alloc);
    try assertEqStr(parsed_req.methodStr(), "POST");
    try assertEqStr(parsed_req.path(), "/submit");
    try assertEqStr(parsed_req.bodyBytes(), "hello-wire");

    const wire_req = try serializeHttp1Request(alloc, &parsed_req);
    defer alloc.free(wire_req);
    try assertTrue(std.mem.indexOf(u8, wire_req, "POST /submit?a=1 HTTP/1.1\r\n") != null);

    let resp_b = HttpMockResponse.builder(alloc);
    defer resp_b.deinit();
    * = resp_b.status(201);
    * = try resp_b.header("x-test", "yes");
    * = try resp_b.body("created");
    let built_resp = resp_b.build();
    defer built_resp.deinit(alloc);

    const wire_resp = try serializeHttp1Response(alloc, &built_resp);
    defer alloc.free(wire_resp);
    let parsed_resp = try parseHttp1Response(alloc, wire_resp);
    defer parsed_resp.deinit(alloc);
    try assertTrue(parsed_resp.status == 201);
    try assertEqStr(parsed_resp.bodyBytes(), "created");
    try assertEqStr(parsed_resp.headerValue("x-test").?, "yes");
}

fn testForwardingRecordingYamlAdminTlsAndScenarios(alloc: std.mem.Allocator): !void {
    let server = try MockServer.start(alloc);
    defer server.deinit();
    server.setForwardTransport(fakeUpstreamTransport);

    // Recording rule capturing forwarded traffic
    let rb = RecordingRuleBuilder.init(alloc);
    defer rb.deinit();
    * = try rb.recordRequestHeader("x-trace");
    let rec = try server.record(rb.build());

    // Forwarding rule
    let fb = try ForwardingRuleBuilder.init(alloc, "https://upstream.example.com");
    defer fb.deinit();
    let fw = When.init(alloc);
    defer fw.deinit();
    * = try fw.pathPrefix("/proxy/");
    * = fb.filter(fw.build());
    * = try fb.addRequestHeader("x-injected", "proxy-tag");
    let fwd_rule = try server.forwardTo(fb.build());

    let req = try HttpMockRequest.new(alloc, Method.GET, "/proxy/items?page=2");
    defer req.deinit(alloc);
    try req.withHeader(alloc, "x-trace", "abc-123");

    let resp = try server.handleRequest(&req);
    defer resp.deinit(alloc);
    try assertTrue(resp.status == 200);
    try assertEqStr(resp.bodyBytes(), "upstream-ok");
    try assertEqStr(resp.headerValue("x-forwarded-target").?, "https://upstream.example.com/proxy/items?page=2");
    try assertEqStr(resp.headerValue("x-seen-injected").?, "proxy-tag");

    // Export recorded traffic to YAML and replay on a fresh server
    const yaml = try rec.toYamlString(alloc);
    defer alloc.free(yaml);
    try assertTrue(std.mem.indexOf(u8, yaml, "path: \"/proxy/items\"") != null);
    try assertTrue(std.mem.indexOf(u8, yaml, "upstream-ok") != null);

    let replay_srv = try MockServer.start(alloc);
    defer replay_srv.deinit();
    const pb_rep = try verifyRecordedYamlPlayback(alloc, &replay_srv, yaml);
    try assertTrue(pb_rep.total_documents == 1);
    try assertTrue(pb_rep.allPassed());

    try assertTrue(fwd_rule.delete());
    try assertTrue(rec.delete());

    // Admin JSON REST protocol end-to-end
    let admin_builder = try RemoteAdminRequestBuilder.init(alloc, "127.0.0.1", 8080, false);
    defer admin_builder.deinit();

    let w_adm = When.init(alloc);
    defer w_adm.deinit();
    * = try w_adm.get();
    * = try w_adm.path("/admin-created");
    let t_adm = Then.init(alloc);
    defer t_adm.deinit();
    * = try thenProblemJson(&t_adm, 418, "Teapot", "Short and stout");
    let def_adm = MockDefinition { request: w_adm.build(), response: t_adm.build(), up_to_n_times: 2 };
    defer def_adm.deinit(alloc);

    let create_req = try admin_builder.createMockRequest(&def_adm);
    defer create_req.deinit(alloc);
    let create_resp = try dispatchAdminJsonRequest(alloc, &server.adapter.local.?.server.state, &create_req);
    defer create_resp.deinit(alloc);
    try assertTrue(create_resp.status == 201);
    const created_id = try parseCreatedIdFromResponse(alloc, &create_resp);
    try assertTrue(created_id == 0);

    // TLS SAN certificate resolver
    let resolver = try GeneratingCertificateResolver.init(alloc, "CA-CERT", "CA-KEY");
    defer resolver.deinit();
    const cert1 = try resolver.resolveForSni("api.test.local");
    const cert2 = try resolver.resolveForSni("api.test.local");
    try assertTrue(cert1.serial_number == cert2.serial_number);
    try assertTrue(resolver.cachedCertCount() == 1);

    // Standalone CLI parser
    const cli_args: [6][]const u8 = [ "--port", "9090", "--expose", "--https", "--extra-sans", "DNS:foo.local,IP:10.0.0.1" ];
    let cli_opts = try parseStandaloneCliArgs(alloc, &cli_args);
    defer cli_opts.deinit(alloc);
    try assertTrue(cli_opts.port == 9090 && cli_opts.expose && cli_opts.enable_https);
    try assertTrue(formatStandaloneHelp().len > 50);

    // Stateful MockScenario + FaultInjector + MockServerPool
    let scen = try MockScenario.init(alloc, "login-flow", "logged_out");
    defer scen.deinit();

    let sw1 = When.init(alloc);
    defer sw1.deinit();
    * = try sw1.post();
    * = try sw1.path("/login");
    let st1 = Then.init(alloc);
    defer st1.deinit();
    * = st1.ok();
    * = try st1.body("token-1");
    try scen.addStep("logged_out", "logged_in", sw1.build(), st1.build());

    let sw2 = When.init(alloc);
    defer sw2.deinit();
    * = try sw2.get();
    * = try sw2.path("/me");
    let st2 = Then.init(alloc);
    defer st2.deinit();
    * = st2.ok();
    * = try st2.body("alice");
    try scen.addStep("logged_in", null, sw2.build(), st2.build());

    let me_req = try HttpMockRequest.new(alloc, Method.GET, "/me");
    defer me_req.deinit(alloc);
    try assertTrue((try scen.handleRequest(&me_req)) == null);

    let login_req = try HttpMockRequest.new(alloc, Method.POST, "/login");
    defer login_req.deinit(alloc);
    let login_resp = (try scen.handleRequest(&login_req)).?;
    defer login_resp.deinit(alloc);
    try assertEqStr(login_resp.bodyBytes(), "token-1");
    try assertEqStr(scen.stateName(), "logged_in");

    let me_resp = (try scen.handleRequest(&me_req)).?;
    defer me_resp.deinit(alloc);
    try assertEqStr(me_resp.bodyBytes(), "alice");

    let fi = FaultInjector.init(FaultKind.TooManyRequests429, 2, 0);
    try assertTrue((try fi.maybeInject(alloc)) == null);
    let fault_r = (try fi.maybeInject(alloc)).?;
    defer fault_r.deinit(alloc);
    try assertTrue(fault_r.status == 429);

    let pool = MockServerPool.init(alloc, 19000, 4);
    defer pool.deinit();
    const s1 = try pool.checkout();
    try assertTrue(s1.port() == 19000);
    try pool.checkin(s1);
    try assertTrue(pool.idleCount() == 1);
    let s2 = try pool.checkout();
    defer s2.deinit();
    try assertTrue(s2.port() == 19000);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testBasicMockingAndMatchers(alloc);
    try testRegexDiffJsonAndHttp1Codec(alloc);
    try testForwardingRecordingYamlAdminTlsAndScenarios(alloc);
    std.debug.print("PASS: testPkgHttpmock\n", .{});
}
