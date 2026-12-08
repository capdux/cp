// cap/test/testPkgSentry.cp — Tests for sentry@0.49.6 package
const std = @import("std");
import { expect } from "cap:test";
import {
    Scheme,
    DsnError,
    Dsn,
    Level,
    SessionStatus,
    SessionMode,
    User,
    Breadcrumb,
    Frame,
    Stacktrace,
    ExceptionValue,
    SentryEvent,
    SessionUpdate,
    Span,
    Transaction,
    Attachment,
    EnvelopeItemKind,
    Envelope,
    ClientReportReason,
    RateLimitingCategory,
    ClientReportRecorder,
    parseHttpDateMs,
    RateLimiter,
    HTTP_PAYLOAD_TOO_LARGE,
    HTTP_RATE_LIMIT_STATUS,
    DEFAULT_CHANNEL_CAPACITY,
    TransportKind,
    TlsProvider,
    HttpTransportConfig,
    HttpResponse,
    TransportSendResult,
    TransportThreadOptions,
    ReqwestHttpTransportOptions,
    CurlHttpTransportOptions,
    UreqHttpTransportOptions,
    EmbeddedSVCHttpTransportOptions,
    MemoryTransport,
    DefaultTransportFactory,
    IntegrationKind,
    Integration,
    ClientOptions,
    applyDefaults,
    Scope,
    Client,
    Hub,
    init as initSentry,
    initFromDsn,
} from "sentry";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. DSN parsing, endpoint URLs, and X-Sentry-Auth header formatting
    {
        let r1 = Dsn.parse(alloc, "https://publicKey:secretKey@o123.ingest.sentry.io:8443/sub/42");
        expect(r1.ok);
        defer r1.dsn.deinit();
        expect(r1.dsn.scheme == Scheme.Https);
        expect(std.mem.eql(u8, r1.dsn.public_key, "publicKey"));
        expect(std.mem.eql(u8, r1.dsn.secret_key.?, "secretKey"));
        expect(std.mem.eql(u8, r1.dsn.host, "o123.ingest.sentry.io"));
        expect(r1.dsn.port == 8443);
        expect(std.mem.eql(u8, r1.dsn.path, "/sub/"));
        expect(std.mem.eql(u8, r1.dsn.project_id, "42"));

        const env_url = try r1.dsn.envelopeApiUrl(alloc);
        defer alloc.free(env_url);
        expect(std.mem.eql(u8, env_url, "https://o123.ingest.sentry.io:8443/sub/api/42/envelope/"));

        const store_url = try r1.dsn.storeApiUrl(alloc);
        defer alloc.free(store_url);
        expect(std.mem.eql(u8, store_url, "https://o123.ingest.sentry.io:8443/sub/api/42/store/"));

        const auth_hdr = try r1.dsn.toAuth("sentry.cp/0.49.6").toHeaderString(alloc);
        defer alloc.free(auth_hdr);
        expect(std.mem.indexOf(u8, auth_hdr, "Sentry sentry_key=publicKey") != null);
        expect(std.mem.indexOf(u8, auth_hdr, "sentry_secret=secretKey") != null);
        expect(std.mem.indexOf(u8, auth_hdr, "sentry_client=sentry.cp/0.49.6") != null);

        // Invalid DSN cases
        let bad_scheme = Dsn.parse(alloc, "ftp://key@sentry.io/1");
        expect(!bad_scheme.ok);
        expect(bad_scheme.err == DsnError.InvalidScheme);

        let no_key = Dsn.parse(alloc, "https://sentry.io/1");
        expect(!no_key.ok);
        expect(no_key.err == DsnError.NoPublicKey);

        let no_proj = Dsn.parse(alloc, "https://key@sentry.io/");
        expect(!no_proj.ok);
        expect(no_proj.err == DsnError.NoProjectId);
    }

    // 2. Protocol types: Event, Exception, Stacktrace, Transaction, Session, Envelope serialization
    {
        expect(Level.fromStr("warn").? == Level.Warning);
        expect(Level.fromStr("FATAL").? == Level.Fatal);
        expect(std.mem.eql(u8, Level.Error.asStr(), "error"));
        expect(std.mem.eql(u8, SessionStatus.Crashed.asStr(), "crashed"));

        let st = Stacktrace.init(alloc);
        defer st.deinit();
        try st.addFrame(Frame.new("handleRequest", "src/server.cp", 42));

        let ev = SentryEvent.fromMessage(alloc, "database \"timeout\"\nline2", Level.Error);
        defer ev.deinit();
        try ev.addTag("region", "us-east");
        try ev.addExtra("attempt", "3");
        try ev.addBreadcrumb(Breadcrumb.defaultBreadcrumb("query started"));
        let exc = ExceptionValue.new("TimeoutError", "deadline exceeded");
        exc.frames = st.frames.items;
        try ev.addException(exc);
        ev.user = User { id: "u-1", email: "dev@example.com", ip_address: null, username: "dev", segment: null };

        let tx = Transaction.new(alloc, "GET /api/items");
        defer tx.deinit();
        try tx.addSpan(Span.new(tx.trace_id, "db.query", "SELECT * FROM items"));

        let sess = SessionUpdate.start("app@1.0.0", "production");

        let env = Envelope.new(alloc);
        defer env.deinit();
        try env.addEvent(&ev);
        try env.addTransaction(&tx);
        try env.addSession(&sess);
        try env.addAttachment(Attachment { filename: "diag.txt", content_type: "text/plain", buffer: "hello" });
        expect(env.itemCount() == 4);

        const wire = try env.serialize(alloc);
        defer alloc.free(wire);
        expect(std.mem.indexOf(u8, wire, "\"type\":\"event\"") != null);
        expect(std.mem.indexOf(u8, wire, "\"type\":\"transaction\"") != null);
        expect(std.mem.indexOf(u8, wire, "\"type\":\"session\"") != null);
        expect(std.mem.indexOf(u8, wire, "\"type\":\"attachment\"") != null);
        expect(std.mem.indexOf(u8, wire, "handleRequest") != null);
    }

    // 3. RateLimiter: X-Sentry-Rate-Limits, Retry-After (seconds & HTTP-date), 429, Envelope filtering
    {
        const now_ms: i64 = 1_700_000_000_000;
        let rl = RateLimiter.new();
        rl.updateFromSentryHeaderAt("120:error:project:reason, 60:session:foo", now_ms);

        expect(rl.isDisabledAt(RateLimitingCategory.Error, now_ms).? == 120_000);
        expect(rl.isDisabledAt(RateLimitingCategory.Session, now_ms).? == 60_000);
        expect(rl.isDisabledAt(RateLimitingCategory.Transaction, now_ms) == null);
        expect(rl.isDisabledAt(RateLimitingCategory.LogItem, now_ms) == null);
        expect(rl.isDisabledAt(RateLimitingCategory.TraceMetric, now_ms) == null);
        expect(rl.isDisabledAt(RateLimitingCategory.Any, now_ms) == null);

        // Extend-only guarantee: shorter timeout must not overwrite longer timeout
        rl.updateFromSentryHeaderAt("10:error:project", now_ms);
        expect(rl.isDisabledAt(RateLimitingCategory.Error, now_ms).? == 120_000);
        expect(rl.nextUpdate(now_ms).? == 120_000);

        // Filter envelope: error dropped, transaction kept
        let env = Envelope.new(alloc);
        defer env.deinit();
        try env.addRawItem(EnvelopeItemKind.Event, "{\"event_id\":\"1\"}", 1);
        try env.addRawItem(EnvelopeItemKind.Transaction, "{\"type\":\"transaction\"}", 1);
        let rec = ClientReportRecorder.new(alloc);
        defer rec.deinit();

        const filtered_opt = try rl.filterAt(alloc, &env, &rec, now_ms);
        expect(filtered_opt != null);
        let filtered = filtered_opt.?;
        defer filtered.deinit();
        expect(filtered.itemCount() == 1);
        expect(filtered.items.items[0].kind == EnvelopeItemKind.Transaction);
        expect(rec.discardedForReason(ClientReportReason.RatelimitBackoff) == 1);

        // Empty categories -> global rate limit
        rl.updateFromSentryHeaderAt("30::bar, 120:invalid:invalid", now_ms);
        expect(rl.isDisabledAt(RateLimitingCategory.Any, now_ms).? == 30_000);
        expect(rl.isDisabledAt(RateLimitingCategory.Transaction, now_ms).? == 30_000);

        // Retry-After seconds & RFC 7231 HTTP-date
        let rl2 = RateLimiter.new();
        rl2.updateFromRetryAfterAt("45.2", now_ms);
        expect(rl2.isDisabledAt(RateLimitingCategory.Any, now_ms).? == 46_000);

        const http_ms = parseHttpDateMs("Wed, 21 Oct 2015 07:28:00 GMT");
        expect(http_ms != null);
        expect(http_ms.? == 1_445_412_480_000);

        let rl3 = RateLimiter.new();
        rl3.updateFrom429At(now_ms);
        expect(rl3.isDisabledAt(RateLimitingCategory.Any, now_ms).? == 60_000);
    }

    // 4. Transports: channel capacity clamping, Reqwest/Curl/Ureq/EmbeddedSVC/Memory, queue overflow & 413/429
    {
        expect(TransportThreadOptions.new().channel_capacity == DEFAULT_CHANNEL_CAPACITY);
        expect(TransportThreadOptions.new().withChannelCapacity(42).channel_capacity == 42);
        expect(TransportThreadOptions.new().withChannelCapacity(0).channel_capacity == 1);

        let pr = Dsn.parse(alloc, "https://key@sentry.io/42");
        expect(pr.ok);
        defer pr.dsn.deinit();

        let cfg = HttpTransportConfig.fromDsn(try pr.dsn.clone(alloc));
        defer cfg.deinit();
        cfg.https_proxy = "http://proxy.internal:8080";
        cfg.channel_capacity = 2;

        let req_tr = try ReqwestHttpTransportOptions.fromOptions(cfg).withClientName("custom").build(alloc);
        defer req_tr.deinit();
        expect(std.mem.eql(u8, req_tr.resolved_proxy.?, "http://proxy.internal:8080"));

        let curl_tr = try CurlHttpTransportOptions.fromOptions(cfg).withVerbose(false).build(alloc);
        defer curl_tr.deinit();
        expect(!curl_tr.verbose);

        let ureq_tr = try UreqHttpTransportOptions.fromOptions(cfg).withTlsProvider(TlsProvider.Rustls).build(alloc);
        defer ureq_tr.deinit();
        expect(ureq_tr.tls_provider == TlsProvider.Rustls);

        let emb_tr = try EmbeddedSVCHttpTransportOptions.fromOptions(cfg).build(alloc);
        defer emb_tr.deinit();
        expect(emb_tr.use_global_ca_store);

        // Queue overflow and flush with MemoryTransport
        let mem_tr = try MemoryTransport.new(alloc, 2);
        defer mem_tr.deinit();
        let e = Envelope.new(alloc);
        defer e.deinit();
        try e.addRawItem(EnvelopeItemKind.Event, "{\"msg\":\"a\"}", 1);

        expect(mem_tr.sendEnvelope(&e) == TransportSendResult.Ok);
        expect(mem_tr.sendEnvelope(&e) == TransportSendResult.Ok);
        expect(mem_tr.sendEnvelope(&e) == TransportSendResult.QueueOverflow);
        expect(mem_tr.queue.recorder.discardedForReason(ClientReportReason.QueueOverflow) == 1);

        expect(mem_tr.flush(1000));
        expect(mem_tr.sentCount() == 2);

        // HTTP 413 records SendError
        let resp_res = mem_tr.queue.processHttpResponse(&e, HttpResponse.statusOnly(HTTP_PAYLOAD_TOO_LARGE), 1000);
        expect(resp_res == TransportSendResult.PayloadTooLarge);
        expect(mem_tr.queue.recorder.discardedForReason(ClientReportReason.SendError) == 1);

        // HTTP 429 activates rate limit
        let rl_res = mem_tr.queue.processHttpResponse(&e, HttpResponse.statusOnly(HTTP_RATE_LIMIT_STATUS), 1000);
        expect(rl_res == TransportSendResult.RateLimited);
        expect(mem_tr.queue.rate_limiter.isDisabledAt(RateLimitingCategory.Any, 1000) != null);
    }

    // 5. applyDefaults, Scope, Hub, Client, ClientInitGuard, and init()
    {
        let opts = ClientOptions.new(alloc);
        defer opts.deinit();
        * = opts.withDsn("https://abc@sentry.io/99")
            .withRelease("svc@2.1.0")
            .withEnvironment("staging")
            .withAutoSessionTracking(true)
            .withSessionMode(SessionMode.Application)
            .withTransportKind(TransportKind.Memory);
        try opts.addIntegration(Integration.custom("my-custom"));

        let guard = try initSentry(alloc, &opts);
        defer guard.deinit();
        expect(guard.isEnabled());
        // 5 default integrations prepended before 1 custom integration
        expect(opts.integrations.items.len == 6);
        expect(opts.integrations.items[0].kind == IntegrationKind.AttachStacktrace);
        expect(opts.integrations.items[4].kind == IntegrationKind.ProcessStacktrace);
        expect(opts.integrations.items[5].kind == IntegrationKind.Custom);

        // Scope isolation with push/pop
        try guard.hub.currentScope().setTag("env_tier", "core");
        try guard.hub.pushScope();
        try guard.hub.currentScope().setTag("req_id", "r-42");
        try guard.hub.addBreadcrumb(Breadcrumb.defaultBreadcrumb("entering handler"));
        const eid = try guard.hub.captureMessage("hello sentry", Level.Info);
        expect(eid.len == 32);
        expect(guard.hub.popScope());
        expect(guard.hub.currentScope().tags.items.len == 1);

        const exc_id = try guard.hub.captureException("RuntimeError", "boom");
        expect(exc_id.len == 32);

        // Closing guard ends session and flushes envelopes
        expect(guard.close());
        expect(!guard.isEnabled());
        expect(guard.hub.client.?.transport.?.queue.sentCount() >= 3);

        // Disabled client when DSN is absent
        let disabled_opts = ClientOptions.new(alloc);
        defer disabled_opts.deinit();
        * = disabled_opts.withDefaultIntegrations(false);
        let disabled_guard = try initSentry(alloc, &disabled_opts);
        defer disabled_guard.deinit();
        expect(!disabled_guard.isEnabled());
    }
}
