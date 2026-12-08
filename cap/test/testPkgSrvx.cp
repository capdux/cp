const std = @import("std");
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import {
    SrvxError,
    RuntimeKind,
    runtimeName,
    ServerHeaders,
    TrustProxyMode,
    TrustProxyConfig,
    TlsOptions,
    ServerRequestTLS,
    ServerRequest,
    ServerResponse,
    ServerOptions,
    FastURL,
    FastSearchParams,
    percentDecode,
    buildServerUrl,
    isLoopbackAddress,
    isTrustedProxy,
    trustedHops,
    resolveClientIP,
    applyTrustedProxy,
    BodyLimitReader,
    BodyLimitOptions,
    checkRequestBodyLimit,
    limitRequestBody,
    resolvePortAndHost,
    fmtURL,
    formatListeningBanner,
    resolveTLSOptions,
    createWaitUntil,
    MiddlewareNextFn,
    MiddlewarePipeline,
    GracefulShutdownConfig,
    ShutdownPhase,
    GracefulShutdownController,
    MtlsOptions,
    validateMtlsSetup,
    enforceMtlsRequest,
    TracingOptions,
    TracingCollector,
    LoggerOptions,
    formatAccessLogLine,
    AccessLogger,
    mimeTypeForExt,
    isCompressibleMime,
    buildCacheControl,
    computeETag,
    matchesIfNoneMatch,
    parseRange,
    RangeStatus,
    parseAcceptEncoding,
    DEFAULT_ENCODING_SPECS,
    isDeniedDotPath,
    hasPathTraversal,
    StaticOptions,
    StaticServer,
    safeStatusText,
    isBodylessStatus,
    isValidHeaderName,
    NodeRawRequest,
    NodeRawResponse,
    nodeToServerRequest,
    sendNodeResponse,
    fetchNodeHandler,
    toNodeHandler,
    NodeServer,
    AwsEventVersion,
    AwsLambdaEvent,
    AwsLambdaServer,
    createMockContext,
    awsRequest,
    responseToAwsResult,
    awsResultToResponse,
    requestToAwsEvent,
    GenericServer,
    BunServer,
    DenoServer,
    CloudflareServer,
    BunnyServer,
    ServiceWorkerServer,
    UniversalServer,
    createServer,
    CliMode,
    parseCliArgs,
    escapeHtml,
    renderErrorHtml,
    getResponseFormat,
    formatUsage,
    executeCliFetch,
} from "../../packages/srvx/src/index.cp";

fn assert(cond: bool, msg: []const u8): !void {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.TestFailed;
    }
}

fn echoHandler(allocator: std.mem.Allocator, req: *ServerRequest): anyerror!ServerResponse {
    const out = try std.fmt.allocPrint(allocator, "{s}:{s}:{s}", .{
        req.method,
        req.url,
        req.body,
    });
    defer allocator.free(out);
    let resp = try ServerResponse.text(allocator, 200, out);
    errdefer resp.deinit(allocator);
    try resp.headers.set(allocator, "x-runtime", runtimeName(req.runtime));
    if (ip := req.ip) {
        try resp.headers.set(allocator, "x-client-ip", ip);
    }
    return resp;
}

fn failingHandler(allocator: std.mem.Allocator, req: *ServerRequest): anyerror!ServerResponse {
    * = allocator;
    * = req;
    return SrvxError.HandlerFailed;
}

fn customErrorHandler(allocator: std.mem.Allocator, err_name: []const u8, req: *const ServerRequest): anyerror!ServerResponse {
    * = req;
    const msg = try std.fmt.allocPrint(allocator, "caught:{s}", .{err_name});
    defer allocator.free(msg);
    return ServerResponse.text(allocator, 502, msg);
}

fn tagMiddleware(
    allocator: std.mem.Allocator,
    req: *ServerRequest,
    next: MiddlewareNextFn,
    next_ctx: *const anyopaque,
): anyerror!ServerResponse {
    let resp = try next(allocator, req, next_ctx);
    errdefer resp.deinit(allocator);
    try resp.headers.set(allocator, "x-mw", "applied");
    return resp;
}

fn rawNodeHello(allocator: std.mem.Allocator, req: *const NodeRawRequest, res: *NodeRawResponse): anyerror!void {
    let hdrs = ServerHeaders{};
    defer hdrs.deinit(allocator);
    try hdrs.set(allocator, "content-type", "text/plain");
    try hdrs.set(allocator, "transfer-encoding", "chunked");
    try res.writeHead(allocator, 201, "Created\r\nBad", &hdrs);
    try res.write(allocator, "node:");
    try res.write(allocator, req.url);
    res.end();
}

fn testUrlAndTrustProxy(allocator: std.mem.Allocator): !void {
    let u = try FastURL.parse(allocator, "https://user:pass@example.com:8443/api/items?tag=a%20b&k=1#sec");
    defer u.deinit(allocator);
    try assert(std.mem.eql(u8, u.protocol, "https:"), "url protocol");
    try assert(std.mem.eql(u8, u.hostname, "example.com"), "url hostname");
    try assert(u.effectivePort() == 8443, "url effectivePort");
    try assert(std.mem.eql(u8, u.pathname, "/api/items"), "url pathname");

    let sp = try u.searchParams(allocator);
    defer sp.deinit(allocator);
    try assert(std.mem.eql(u8, sp.get("tag") ?? "", "a b"), "query percent decode");
    try assert(std.mem.eql(u8, sp.get("k") ?? "", "1"), "query k");

    const built = try buildServerUrl(allocator, false, "0.0.0.0", 3000);
    defer allocator.free(built);
    try assert(std.mem.eql(u8, built, "http://localhost:3000/"), "buildServerUrl");

    try assert(isLoopbackAddress("::ffff:127.0.0.1"), "mapped loopback");
    const cfg = TrustProxyConfig{ mode: TrustProxyMode.Loopback };
    try assert(isTrustedProxy(cfg, "127.0.0.1"), "loopback trusted");
    try assert(!isTrustedProxy(cfg, "198.51.100.1"), "public untrusted");

    let req = try ServerRequest.init(allocator, "GET", "http://127.0.0.1:3000/hello");
    defer req.deinit(allocator);
    try req.setIp(allocator, "127.0.0.1");
    try req.headers.set(allocator, "x-forwarded-for", "203.0.113.9, 127.0.0.1");
    try req.headers.set(allocator, "x-forwarded-proto", "https");
    try req.headers.set(allocator, "x-forwarded-host", "app.example.com");
    try applyTrustedProxy(allocator, &req, cfg);
    try assert(std.mem.eql(u8, req.ip ?? "", "203.0.113.9"), "resolved client ip");
    try assert(std.mem.eql(u8, req.url, "https://app.example.com/hello"), "rewritten proxy url");
}

fn testBodyLimitAndUtils(allocator: std.mem.Allocator): !void {
    let reader = BodyLimitReader.init(5);
    defer reader.deinit(allocator);
    try reader.pushChunk(allocator, "abc");
    try assert(std.mem.eql(u8, reader.bytes(), "abc"), "reader bytes");
    try std.testing.expectError(SrvxError.BodyTooLarge, reader.pushChunk(allocator, "def"));

    let req = try ServerRequest.init(allocator, "POST", "http://localhost/upload");
    defer req.deinit(allocator);
    try req.setBody(allocator, "0123456789");
    let lim = try limitRequestBody(allocator, &req, 4);
    try assert(lim != null, "limit triggers 413");
    let lim_resp = lim.?;
    defer lim_resp.deinit(allocator);
    try assert(lim_resp.status == 413, "status 413");

    const ph = try resolvePortAndHost(null, "8080", "127.0.0.1");
    try assert(ph.port == 8080 && std.mem.eql(u8, ph.hostname, "127.0.0.1"), "resolvePortAndHost");

    const v6 = (try fmtURL(allocator, "::1", 443, true)).?;
    defer allocator.free(v6);
    try assert(std.mem.eql(u8, v6, "https://[::1]:443/"), "fmtURL ipv6");

    const banner = try formatListeningBanner(allocator, "http://0.0.0.0:3000/", false);
    defer allocator.free(banner);
    try assert(std.mem.indexOf(u8, banner, "localhost:3000") != null, "banner localhost");
    try assert(std.mem.indexOf(u8, banner, "(all interfaces)") != null, "banner all interfaces");

    const pem_cert = "-----BEGIN CERTIFICATE-----\nTEST\n-----END CERTIFICATE-----";
    const pem_key = "-----BEGIN PRIVATE KEY-----\nTEST\n-----END PRIVATE KEY-----";
    let tls_res = (try resolveTLSOptions(allocator, TlsOptions{ cert: pem_cert, key: pem_key }, false, true)).?;
    defer tls_res.deinit(allocator);
    try assert(std.mem.startsWith(u8, tls_res.cert, "-----BEGIN CERTIFICATE-----"), "tls cert");

    let wt = createWaitUntil();
    wt.track();
    wt.track();
    try assert(wt.size() == 2, "waitUntil pending");
    try assert(wt.waitAll() == 2 && wt.size() == 0, "waitUntil flushed");
}

fn testPluginsAndLogger(allocator: std.mem.Allocator): !void {
    let pipe = MiddlewarePipeline{};
    defer pipe.deinit(allocator);
    try pipe.use(allocator, tagMiddleware);
    pipe.setErrorHandler(customErrorHandler);

    let req = try ServerRequest.init(allocator, "GET", "http://localhost/mw");
    defer req.deinit(allocator);
    let r1 = try pipe.dispatch(allocator, &req, echoHandler);
    defer r1.deinit(allocator);
    try assert(std.mem.eql(u8, r1.headers.get("x-mw") ?? "", "applied"), "mw header");

    let r2 = try pipe.dispatch(allocator, &req, failingHandler);
    defer r2.deinit(allocator);
    try assert(r2.status == 502 && std.mem.eql(u8, r2.body, "caught:HandlerFailed"), "error handler");

    let gs = GracefulShutdownController.init(GracefulShutdownConfig{ enabled: true, graceful_timeout_sec: 2 });
    try gs.beginRequest();
    try assert(gs.initiateShutdown() == ShutdownPhase.Draining, "draining phase");
    try std.testing.expectError(SrvxError.ServerDraining, gs.beginRequest());
    try assert(gs.tick(2000) == ShutdownPhase.ForceClosed, "timeout force close");

    const ca_list: [1][]const u8 = ["-----BEGIN CERTIFICATE-----\nCA"];
    let mtls_ok = try validateMtlsSetup(
        allocator,
        RuntimeKind.Node,
        TlsOptions{ cert: "-----BEGIN CERTIFICATE-----\nA", key: "-----BEGIN PRIVATE KEY-----\nB" },
        MtlsOptions{ ca: &ca_list },
    );
    defer mtls_ok.deinit(allocator);
    try assert(mtls_ok.resolved_cas.items.len == 1, "mtls ca resolved");

    let missing_cert = (try enforceMtlsRequest(allocator, &req, true)).?;
    defer missing_cert.deinit(allocator);
    try assert(missing_cert.status == 496, "mtls 496");

    req.tls = ServerRequestTLS{ authorized: true, subject_cn: "client.local" };
    const auth_res = try enforceMtlsRequest(allocator, &req, true);
    try assert(auth_res == null, "mtls authorized passes");

    let tc = TracingCollector.init(TracingOptions{});
    defer tc.deinit(allocator);
    try tc.recordRequest(allocator, &req, 200, false, 1200);
    try tc.recordMiddleware(allocator, &req, 0, 200, false, 300);
    try assert(tc.len() == 2, "tracing records");

    let logger = AccessLogger.init(LoggerOptions{ batch: true, colors: false });
    defer logger.deinit(allocator);
    try logger.logRequest(allocator, &req, &r1, 1.25, 3661);
    try assert(logger.pendingBytes() > 0, "batched pending");
    const flushed = try logger.flush(allocator);
    try assert(flushed > 0, "flushed bytes");
    try assert(std.mem.indexOf(u8, logger.flushedOutput(), "[01:01:01] GET http://localhost/mw [200] (1.25ms)") != null, "log format");
}

fn testStaticServer(allocator: std.mem.Allocator): !void {
    try assert(std.mem.eql(u8, mimeTypeForExt(".html"), "text/html"), "mime html");
    try assert(isCompressibleMime("application/json"), "compressible json");
    try assert(!isCompressibleMime("image/png"), "png not compressible");

    const cc = try buildCacheControl(allocator, 3600, true);
    defer allocator.free(cc);
    try assert(std.mem.eql(u8, cc, "max-age=3600, immutable"), "cache-control");

    const tag = try computeETag(allocator, 256, 1700000000000, "gzip");
    defer allocator.free(tag);
    try assert(matchesIfNoneMatch(tag, tag), "etag match");
    try assert(matchesIfNoneMatch("*", tag), "etag wildcard");

    const r_ok = parseRange("bytes=0-3", 10);
    try assert(r_ok.status == RangeStatus.Satisfiable && r_ok.range.start == 0 && r_ok.range.end == 3, "range 0-3");
    const r_suf = parseRange("bytes=-4", 10);
    try assert(r_suf.status == RangeStatus.Satisfiable && r_suf.range.start == 6 && r_suf.range.end == 9, "range suffix");
    const r_bad = parseRange("bytes=50-60", 10);
    try assert(r_bad.status == RangeStatus.Unsatisfiable, "range 416");

    let encs = try parseAcceptEncoding(allocator, "gzip;q=0.8, br;q=1.0", &DEFAULT_ENCODING_SPECS);
    defer encs.deinit(allocator);
    try assert(encs.items.len == 2, "accept-encoding");

    const allowed_dots: [1][]const u8 = [".well-known"];
    try assert(isDeniedDotPath(".env", false, &allowed_dots), "deny .env");
    try assert(!isDeniedDotPath(".well-known/security.txt", false, &allowed_dots), "allow .well-known");
    try assert(hasPathTraversal("../secret.txt"), "detect traversal");

    // Test real filesystem static serving in a temp directory
    const tmp_dir = "/tmp/srvx_static_test_dir";
    mkdir(tmp_dir);
    mkdir(tmp_dir ++ "/.well-known");
    writeFileSync(tmp_dir ++ "/index.html", "<h1>Hello Srvx</h1>");
    writeFileSync(tmp_dir ++ "/.env", "SECRET=1");
    writeFileSync(tmp_dir ++ "/.well-known/info.txt", "ok-well-known");
    defer {
        remove(tmp_dir ++ "/index.html");
        remove(tmp_dir ++ "/.env");
        remove(tmp_dir ++ "/.well-known/info.txt");
        rmdir(tmp_dir ++ "/.well-known");
        rmdir(tmp_dir);
    }

    const static_srv = StaticServer.init(StaticOptions{ dir: tmp_dir, max_age: 60 });

    let req1 = try ServerRequest.init(allocator, "GET", "http://localhost/");
    defer req1.deinit(allocator);
    let res1 = (try static_srv.handle(allocator, &req1)).?;
    defer res1.deinit(allocator);
    try assert(res1.status == 200 && std.mem.eql(u8, res1.body, "<h1>Hello Srvx</h1>"), "static index.html");
    const etag_hdr = res1.headers.get("etag") ?? "";
    try assert(etag_hdr.len > 0, "static etag header");

    // Conditional 304
    try req1.headers.set(allocator, "if-none-match", etag_hdr);
    let res304 = (try static_srv.handle(allocator, &req1)).?;
    defer res304.deinit(allocator);
    try assert(res304.status == 304 && res304.body.len == 0, "static 304");

    // Byte range 206
    let req_r = try ServerRequest.init(allocator, "GET", "http://localhost/index.html");
    defer req_r.deinit(allocator);
    try req_r.headers.set(allocator, "range", "bytes=0-3");
    let res206 = (try static_srv.handle(allocator, &req_r)).?;
    defer res206.deinit(allocator);
    try assert(res206.status == 206 && std.mem.eql(u8, res206.body, "<h1>"), "static 206");

    // Denied dotfile returns null
    let req_env = try ServerRequest.init(allocator, "GET", "http://localhost/.env");
    defer req_env.deinit(allocator);
    const res_env = try static_srv.handle(allocator, &req_env);
    try assert(res_env == null, "dotfile denied");

    // Allowed .well-known
    let req_wk = try ServerRequest.init(allocator, "GET", "http://localhost/.well-known/info.txt");
    defer req_wk.deinit(allocator);
    let res_wk = (try static_srv.handle(allocator, &req_wk)).?;
    defer res_wk.deinit(allocator);
    try assert(res_wk.status == 200 && std.mem.eql(u8, res_wk.body, "ok-well-known"), "well-known served");
}

fn testNodeAndAwsAndAdapters(allocator: std.mem.Allocator): !void {
    const clean = try safeStatusText(allocator, "OK\r\nInjected");
    defer allocator.free(clean);
    try assert(std.mem.eql(u8, clean, "OKInjected"), "safeStatusText strips CRLF");
    try assert(isBodylessStatus(204) && isValidHeaderName("X-Custom-Header"), "node helpers");

    // Node raw -> web -> Node raw
    let raw_req = NodeRawRequest{ method: "POST", url: "/items?x=1", remote_address: "127.0.0.1" };
    defer raw_req.deinit(allocator);
    try raw_req.addRawHeader(allocator, "Host", "api.local");
    try raw_req.addRawHeader(allocator, "Cookie", "a=1");
    try raw_req.addRawHeader(allocator, "Cookie", "b=2");
    raw_req.body = try allocator.dupe(u8, "payload");
    raw_req.owns_body = true;

    let raw_res = NodeRawResponse{};
    defer raw_res.deinit(allocator);
    try toNodeHandler(allocator, echoHandler, &raw_req, &raw_res, TrustProxyConfig{}, 0);
    try assert(raw_res.status_code == 200, "toNodeHandler status");
    try assert(std.mem.indexOf(u8, raw_res.body(), "POST:http://api.local/items?x=1:payload") != null, "toNodeHandler body");

    // fetchNodeHandler
    let wreq = try ServerRequest.init(allocator, "GET", "http://localhost/ping?ok=1");
    defer wreq.deinit(allocator);
    let wres = try fetchNodeHandler(allocator, rawNodeHello, &wreq);
    defer wres.deinit(allocator);
    try assert(wres.status == 201 && std.mem.eql(u8, wres.body, "node:/ping?ok=1"), "fetchNodeHandler");
    try assert(!wres.headers.has("transfer-encoding"), "transfer-encoding stripped");

    // NodeServer
    let ns = NodeServer.init(ServerOptions{ port: 4000, fetch: echoHandler });
    defer ns.deinit(allocator);
    try ns.use(allocator, tagMiddleware);
    const ns_url = (try ns.url(allocator)).?;
    defer allocator.free(ns_url);
    try assert(std.mem.eql(u8, ns_url, "http://localhost:4000/"), "NodeServer url");
    let ns_resp = try ns.fetch(allocator, &wreq);
    defer ns_resp.deinit(allocator);
    try assert(std.mem.eql(u8, ns_resp.headers.get("x-runtime") ?? "", "node"), "NodeServer runtime");
    ns.close(false);

    // AWS Lambda adapter
    const mock_ctx = createMockContext();
    try assert(std.mem.eql(u8, mock_ctx.function_name, "local"), "mock lambda ctx");

    let ev = AwsLambdaEvent{
        version: AwsEventVersion.V2,
        http_method: "POST",
        path: "/lambda",
        raw_query_string: "a=1",
        domain_name: "fn.aws.local",
        body: "aGVsbG8=",
        is_base64_encoded: true,
    };
    defer ev.deinit(allocator);
    try ev.addCookie(allocator, "sid=xyz");

    let aws_srv = AwsLambdaServer.init(ServerOptions{ fetch: echoHandler });
    defer aws_srv.deinit(allocator);
    let aws_res = try aws_srv.handleEvent(allocator, &ev);
    defer aws_res.deinit(allocator);
    try assert(aws_res.status_code == 200 && !aws_res.is_base64_encoded, "aws text response");
    try assert(std.mem.indexOf(u8, aws_res.body, "POST:https://fn.aws.local/lambda?a=1:hello") != null, "aws decoded base64 body");

    let roundtrip_resp = try awsResultToResponse(allocator, &aws_res);
    defer roundtrip_resp.deinit(allocator);
    try assert(roundtrip_resp.status == 200, "awsResultToResponse");

    // Multi-runtime adapters
    let cf = CloudflareServer.init(ServerOptions{ fetch: echoHandler });
    defer cf.deinit(allocator);
    let cf_req = try ServerRequest.init(allocator, "GET", "https://edge.example/cf");
    defer cf_req.deinit(allocator);
    try cf_req.headers.set(allocator, "cf-connecting-ip", "198.51.100.42");
    let cf_res = try cf.fetch(allocator, &cf_req);
    defer cf_res.deinit(allocator);
    try assert(std.mem.eql(u8, cf_res.headers.get("x-runtime") ?? "", "cloudflare"), "cloudflare runtime");
    try assert(std.mem.eql(u8, cf_res.headers.get("x-client-ip") ?? "", "198.51.100.42"), "cloudflare ip");

    let univ = createServer(ServerOptions{ port: 8081, fetch: echoHandler });
    defer univ.deinit(allocator);
    let u_res = try univ.fetch(allocator, &wreq);
    defer u_res.deinit(allocator);
    try assert(u_res.status == 200, "universal serve fetch");
}

fn testCli(allocator: std.mem.Allocator): !void {
    const args: [11][]const u8 = [ "fetch", "-X", "POST", "-H", "X-Test: 1", "-d", "body123", "--tls", "--host", "api.test", "/v1/run" ];
    let cli_opts = try parseCliArgs(allocator, &args);
    defer cli_opts.deinit(allocator);
    try assert(cli_opts.mode == CliMode.Fetch, "cli fetch mode");
    try assert(std.mem.eql(u8, cli_opts.method ?? "", "POST"), "cli method");
    try assert(cli_opts.headers.items.len == 1, "cli headers");

    let fetch_res = try executeCliFetch(allocator, &cli_opts, echoHandler);
    defer fetch_res.deinit(allocator);
    try assert(fetch_res.status == 200, "cli fetch status");
    try assert(std.mem.eql(u8, fetch_res.body, "POST:https://api.test/v1/run:body123"), "cli fetch body");

    const esc = try escapeHtml(allocator, "<script>&\"'</script>");
    defer allocator.free(esc);
    try assert(std.mem.eql(u8, esc, "&lt;script&gt;&amp;&quot;&#39;&lt;/script&gt;"), "escapeHtml");

    let err_html = try renderErrorHtml(allocator, false, "boom <x>", 500, "Err");
    defer err_html.deinit(allocator);
    try assert(err_html.status == 500 && std.mem.indexOf(u8, err_html.body, "boom &lt;x&gt;") != null, "renderErrorHtml");

    const fmt = getResponseFormat(&err_html);
    try assert(!fmt.is_binary && std.mem.eql(u8, fmt.encoding, "utf-8"), "getResponseFormat");

    const usage_txt = try formatUsage(allocator, "srvx");
    defer allocator.free(usage_txt);
    try assert(std.mem.indexOf(u8, usage_txt, "SERVE MODE") != null, "formatUsage");
}

pub fn main(): !void {
    const allocator: std.mem.Allocator = std.heap.page_allocator;

    try testUrlAndTrustProxy(allocator);
    try testBodyLimitAndUtils(allocator);
    try testPluginsAndLogger(allocator);
    try testStaticServer(allocator);
    try testNodeAndAwsAndAdapters(allocator);
    try testCli(allocator);
}
