// Source: Absorbed from _ref/opencode/packages/codemode/src/** & packages/core/src/{account,experimental,image}/** @ f31f18c8 | Synced: 2026-12-26
// CP-Adaptation: Reuses cap:col (OwnedBytes, ManagedVec) & @cap/quickjs/@cap/wamr architecture contracts in Pure Safe CP
// Upstream-Candidate: yes -> @cap/opencode-codemode
// CapCode 1:1 OpenCode Codemode Package + Core Account/Experimental/Image Test Suite (Strict-RAII, 0B leak).

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    EngineError,
    DiagnosticKind,
    normalizeDiagnosticKind,
    ExecutionLimits,
    scanProgramSource,
    ToolExecKind,
    SchemaTypeKind,
    ToolDef,
    ToolCatalog,
    renderToolExpression,
    renderToolSignature,
    stemWord,
    tokenizeSearchWords,
    RunPhase,
    SessionBindingKind,
    CodemodeExecutionEngine,
    ParamLocation,
    OpenApiParam,
    AuthCredentialKind,
    OpenApiAuthSpec,
    isJsonMediaType,
    buildOpenApiRequestUrl,
    applyOpenApiCredentials,
    AccountRegistry,
    FeatureFlagRegistry,
    BrowserTunnelGateway,
    BROWSER_TUNNEL_DEFAULT_TTL_MS,
    ImageMime,
    ImageLimits,
    ImageNormalizeAction,
    PhotonWorkerPhase,
    PhotonWorkerState,
    parseImageMime,
    isAllowedOutputImageMime,
    base64EncodedLength,
    detectImageHeader,
    hasTransparencySample,
    planResizeLadder,
    evaluateImageNormalizeDecision,
    PHOTON_WORKER_IDLE_MS,
} from "../../packages/@cap/codemode-engine/src/index.cp";

fn expectLimitError(limits: ExecutionLimits, expected: EngineError): bool {
    limits.validate() catch |e| return e == expected;
    return false;
}

fn expectExtError(cat: *ToolCatalog, name: []const u8, g: []const u8, m: []const u8, expected: EngineError): bool {
    cat.registerExtension(name, g, m) catch |e| return e == expected;
    return false;
}

fn expectAdmitError(eng: *CodemodeExecutionEngine, run_id: []const u8, call_id: []const u8, tool: []const u8, idem: bool, now: i64, expected: EngineError): bool {
    * = eng.admitToolCall(run_id, call_id, tool, idem, now) catch |e| return e == expected;
    return false;
}

fn expectSuspendError(eng: *CodemodeExecutionEngine, alloc: std.mem.Allocator, now: i64, max_bytes: usize, expected: EngineError): bool {
    let s = eng.suspendRun(alloc, now, max_bytes) catch |e| return e == expected;
    s.deinit();
    return false;
}

fn expectUrlError(alloc: std.mem.Allocator, base: []const u8, tmpl: []const u8, params: []const OpenApiParam, expected: EngineError): bool {
    let u = buildOpenApiRequestUrl(alloc, base, tmpl, params) catch |e| return e == expected;
    u.deinit();
    return false;
}

fn expectAuthError(alloc: std.mem.Allocator, specs: []const OpenApiAuthSpec, expected: EngineError): bool {
    let a = applyOpenApiCredentials(alloc, specs) catch |e| return e == expected;
    a.deinit();
    return false;
}

fn main() {
    test("1. codemode: diagnostic normalization & execution limits validation", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            expect_eq(normalizeDiagnosticKind("ParseError"), DiagnosticKind.ParseError);
            expect_eq(normalizeDiagnosticKind("ToolCallLimitExceeded"), DiagnosticKind.ToolCallLimitExceeded);
            expect_eq(normalizeDiagnosticKind("CustomHostError"), DiagnosticKind.ExecutionFailure);

            const bad_timeout = ExecutionLimits { .has_timeout = true, .timeout_ms = 0 };
            expect_eq(expectLimitError(bad_timeout, EngineError.InvalidLimit), true);

            const ok_limits = ExecutionLimits {
                .has_timeout = true,
                .timeout_ms = 5_000,
                .has_max_tool_calls = true,
                .max_tool_calls = 0,
                .has_max_output_bytes = true,
                .max_output_bytes = 1024,
            };
            ok_limits.validate() catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. codemode: static AST-boundary scanner (tools, modules, shadowing & rejections)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // Valid static calls, comments, string literals, optional chaining & literal module import
            const src: []const u8 =
                "import { readFile } from \"node:fs\";\n" ++
                "const p = require('path');\n" ++
                "// tools.commented.out()\n" ++
                "const msg = \"tools.inside.string()\";\n" ++
                "await tools.slack.read_thread({ id: '1' });\n" ++
                "await tools[\"my-ns\"]?.run_task({});\n" ++
                "await tools.slack.read_thread({ id: '2' });\n";
            let res = scanProgramSource(alloc, src) catch unreachable;
            defer res.deinit();
            expect_eq(res.ok, true);
            expect_eq(res.toolCount(), 2);
            expect_eq(res.toolAt(0), "slack.read_thread");
            expect_eq(res.toolAt(1), "my-ns.run_task");
            expect_eq(res.moduleCount(), 2);
            expect_eq(res.moduleAt(0), "node:fs");
            expect_eq(res.moduleAt(1), "path");

            // Empty code -> ParseError
            let empty_res = scanProgramSource(alloc, "   \n\t ") catch unreachable;
            defer empty_res.deinit();
            expect_eq(empty_res.ok, false);
            expect_eq(empty_res.error_kind, DiagnosticKind.ParseError);

            // Dynamic bracket access -> UnsupportedSyntax
            let dyn_res = scanProgramSource(alloc, "const k = 'a'; tools[k]();") catch unreachable;
            defer dyn_res.deinit();
            expect_eq(dyn_res.ok, false);
            expect_eq(dyn_res.error_kind, DiagnosticKind.UnsupportedSyntax);

            // Aliasing tools -> UnsupportedSyntax
            let alias_res = scanProgramSource(alloc, "const t = tools; t.foo();") catch unreachable;
            defer alias_res.deinit();
            expect_eq(alias_res.ok, false);
            expect_eq(alias_res.error_kind, DiagnosticKind.UnsupportedSyntax);

            // Importing "tools" -> UnsupportedSyntax
            let imp_res = scanProgramSource(alloc, "import t from \"tools\";") catch unreachable;
            defer imp_res.deinit();
            expect_eq(imp_res.ok, false);
            expect_eq(imp_res.error_kind, DiagnosticKind.UnsupportedSyntax);

            // Local shadowed `tools` variable is allowed
            let shadow_res = scanProgramSource(alloc, "const tools = { a: 1 }; console.log(tools.a);") catch unreachable;
            defer shadow_res.deinit();
            expect_eq(shadow_res.ok, true);
            expect_eq(shadow_res.toolCount(), 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. codemode: tool catalog, schema signatures, extensions & BM25 search ranking", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let cat = ToolCatalog.init(alloc);
            defer cat.deinit();

            // Register tools
            let t1 = cat.registerTool("slack.list_users", "List workspace users", "Slack messaging", ToolExecKind.Standard, false, SchemaTypeKind.Array) catch unreachable;
            t1.addField(alloc, "limit", "Max users", SchemaTypeKind.Integer, false) catch unreachable;

            * = cat.registerTool("slack.list_user_groups", "List workspace user groups", "Slack messaging", ToolExecKind.Standard, false, SchemaTypeKind.Array) catch unreachable;

            let t3 = cat.registerTool("code.apply-patch", "Apply unified patch text", "Code edits", ToolExecKind.Idempotent, true, SchemaTypeKind.Void) catch unreachable;
            t3.addField(alloc, "patchText", "Patch content", SchemaTypeKind.String, true) catch unreachable;

            expect_eq(cat.toolCount(), 3);

            // Signature rendering (standard + bracketed non-ident freeform)
            let sig1 = renderToolSignature(alloc, cat.findTool("slack.list_users").?) catch unreachable;
            defer sig1.deinit();
            expect_eq(sig1.asSlice(), "tools.slack.list_users({ limit?: number }): Promise<Array<unknown>>");

            let sig3 = renderToolSignature(alloc, cat.findTool("code.apply-patch").?) catch unreachable;
            defer sig3.deinit();
            expect_eq(sig3.asSlice(), "tools.code[\"apply-patch\"](patchText: string): Promise<void>");

            // Stemmer parity
            let st1 = stemWord(alloc, "settings") catch unreachable;
            defer st1.deinit();
            expect_eq(st1.asSlice(), "setting");
            let st2 = stemWord(alloc, "statuses") catch unreachable;
            defer st2.deinit();
            expect_eq(st2.asSlice(), "status");
            let st3 = stemWord(alloc, "entries") catch unreachable;
            defer st3.deinit();
            expect_eq(st3.asSlice(), "entry");

            // BM25 brevity boost: "users" prefers `slack.list_users` over `slack.list_user_groups`
            let p1 = cat.search(alloc, "users", "", 10, 0) catch unreachable;
            defer p1.deinit();
            expect_eq(p1.count(), 2);
            expect_eq(p1.items.asSlice()[0].path.asSlice(), "slack.list_users");

            // Exact lookup with `tools.` prefix
            let p2 = cat.search(alloc, "tools.code.apply-patch", "", 10, 0) catch unreachable;
            defer p2.deinit();
            expect_eq(p2.count(), 1);
            expect_eq(p2.items.asSlice()[0].path.asSlice(), "code.apply-patch");

            // UnknownTool diagnostic for namespace vs typo
            let d_ns = cat.diagnoseUnknownTool(alloc, "slack") catch unreachable;
            defer d_ns.deinit();
            expect_eq(d_ns.kind, DiagnosticKind.UnknownTool);
            expect_eq(std.mem.indexOf(u8, d_ns.message.asSlice(), "is a namespace") != null, true);

            // Extension globals & module alias resolution (later wins)
            cat.registerExtension("fs-ext", "fs", "node:fs") catch unreachable;
            cat.registerExtension("fs-override", "fs2", "node:fs") catch unreachable;
            expect_eq(cat.resolveModuleGlobal("node:fs") orelse "", "fs2");
            expect_eq(expectExtError(*cat, "bad", "tools", "", EngineError.DuplicateGlobal), true);
            expect_eq(expectExtError(*cat, "dup", "fs", "", EngineError.DuplicateGlobal), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. codemode: persistent execution engine, idempotency, suspend/resume, bindings & UTF-8 truncation", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const limits = ExecutionLimits {
                .has_timeout = true,
                .timeout_ms = 1_000,
                .has_max_tool_calls = true,
                .max_tool_calls = 2,
                .has_max_output_bytes = true,
                .max_output_bytes = 8,
            };
            let eng = CodemodeExecutionEngine.init(alloc, limits) catch unreachable;
            defer eng.deinit();

            eng.beginRun("run-1", 10_000) catch unreachable;
            expect_eq(eng.phase, RunPhase.Running);

            // First call admitted and fires before hook
            const f1 = eng.admitToolCall("run-1", "c1", "slack.list_users", true, 10_100) catch unreachable;
            expect_eq(f1, true);
            // Re-running idempotent call with same key does NOT double-count or re-fire before hook
            const f1_again = eng.admitToolCall("run-1", "c1", "slack.list_users", true, 10_150) catch unreachable;
            expect_eq(f1_again, false);
            expect_eq(eng.callCountForRun("run-1"), 1);

            // Second call hits budget=2
            const f2 = eng.admitToolCall("run-1", "c2", "code.patch", false, 10_200) catch unreachable;
            expect_eq(f2, true);
            // Third call exceeds max_tool_calls
            expect_eq(expectAdmitError(*eng, "run-1", "c3", "code.read", false, 10_250, EngineError.ToolCallLimitExceeded), true);

            // Suspend blocked while host call is in progress
            eng.in_host_call = true;
            expect_eq(expectSuspendError(*eng, alloc, 10_300, 1024, EngineError.SuspendBlockedByHostCall), true);
            eng.in_host_call = false;

            // Suspend too large fails leaving run active
            expect_eq(expectSuspendError(*eng, alloc, 10_300, 4, EngineError.SnapshotTooLarge), true);
            expect_eq(eng.phase, RunPhase.Running);

            // Valid suspend & resume preserves active_elapsed_ms
            let snap = eng.suspendRun(alloc, 10_400, 1024) catch unreachable;
            defer snap.deinit();
            expect_eq(eng.phase, RunPhase.Suspended);
            expect_eq(eng.active_elapsed_ms, 400);

            eng.resumeRun(snap.asSlice(), 50_000) catch unreachable;
            expect_eq(eng.phase, RunPhase.Running);
            // Active time 400 + 700 = 1100 > 1000 => TimeoutExceeded
            expect_eq(expectAdmitError(*eng, "run-1", "c1", "slack.list_users", true, 50_700, EngineError.TimeoutExceeded), true);

            // UTF-8 output truncation (8-byte limit, avoids splitting 3-byte Chinese char)
            eng.appendOutput("hello") catch unreachable;
            eng.appendOutput("世界") catch unreachable;
            expect_eq(eng.truncated, true);
            expect_eq(eng.output.asSlice(), "hello世");

            // Persistent bindings: set, trim, unload
            eng.setBinding("bigBuf", SessionBindingKind.Value, 8000) catch unreachable;
            eng.setBinding("helperFn", SessionBindingKind.Function, 256) catch unreachable;
            const trimmed = eng.trimBindings(1024);
            expect_eq(trimmed, 1);
            const unloaded = eng.unloadBindings("blob://s1/") catch unreachable;
            expect_eq(unloaded, 1);
            expect_eq(eng.bindings.asSlice()[0].blob_id.asSlice(), "blob://s1/helperFn");

            // Drain calls for run-1
            let drained = eng.takeToolCalls(alloc, "run-1") catch unreachable;
            defer {
                for (*d of drained.asMutSlice()) { d.deinit(); }
                drained.deinit();
            }
            expect_eq(drained.len, 2);
            expect_eq(eng.callCountForRun("run-1"), 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. codemode: OpenAPI URL builder, traversal guard, media types & credential carrier validation", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            expect_eq(isJsonMediaType("application/json; charset=utf-8"), true);
            expect_eq(isJsonMediaType("application/vnd.api+json"), true);
            expect_eq(isJsonMediaType("text/plain"), false);

            const ok_params: [2]OpenApiParam = [
                OpenApiParam { .name = "repo", .value = "cap/code!", .location = ParamLocation.Path, .required = true },
                OpenApiParam { .name = "q", .value = "a b", .location = ParamLocation.Query, .required = false },
            ];
            let url = buildOpenApiRequestUrl(alloc, "https://api.capdux.app/", "/v1/repos/{repo}/issues", ok_params[0..]) catch unreachable;
            defer url.deinit();
            expect_eq(url.asSlice(), "https://api.capdux.app/v1/repos/cap%2Fcode%21/issues?q=a%20b");

            // Path traversal `..` rejected
            const bad_params: [1]OpenApiParam = [
                OpenApiParam { .name = "id", .value = "..", .location = ParamLocation.Path, .required = true },
            ];
            expect_eq(expectUrlError(alloc, "https://api.capdux.app", "/v1/items/{id}", bad_params[0..], EngineError.InvalidPathParam), true);

            // Credentials: Bearer + API Key query OK; Cookie rejected; duplicate Authorization rejected
            const auth_ok: [2]OpenApiAuthSpec = [
                OpenApiAuthSpec { .kind = AuthCredentialKind.Bearer, .carrier_name = "", .secret_value = "tok123" },
                OpenApiAuthSpec { .kind = AuthCredentialKind.ApiKeyQuery, .carrier_name = "api_key", .secret_value = "k9" },
            ];
            let applied = applyOpenApiCredentials(alloc, auth_ok[0..]) catch unreachable;
            defer applied.deinit();
            expect_eq(applied.getHeader("authorization") orelse "", "Bearer tok123");
            expect_eq(applied.getQuery("api_key") orelse "", "k9");

            const auth_cookie: [1]OpenApiAuthSpec = [
                OpenApiAuthSpec { .kind = AuthCredentialKind.ApiKeyCookie, .carrier_name = "sid", .secret_value = "x" },
            ];
            expect_eq(expectAuthError(alloc, auth_cookie[0..], EngineError.UnsupportedAuthScheme), true);

            const auth_dup: [2]OpenApiAuthSpec = [
                OpenApiAuthSpec { .kind = AuthCredentialKind.Bearer, .carrier_name = "", .secret_value = "a" },
                OpenApiAuthSpec { .kind = AuthCredentialKind.Basic, .carrier_name = "", .secret_value = "b" },
            ];
            expect_eq(expectAuthError(alloc, auth_dup[0..], EngineError.DuplicateAuthCarrier), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("6. core/account & core/experimental: account registry, feature flags & browser tunnel anti-replay tickets", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // Account registry + ON DELETE SET NULL + legacy migration
            let reg = AccountRegistry.init(alloc);
            defer reg.deinit();

            reg.upsertAccount("acc-1", "dev@capdux.app", "https://code.capdux.app", "at1", "rt1", 20_000, 1_000) catch unreachable;
            reg.setActiveAccount("acc-1", "org-42") catch unreachable;
            expect_eq(reg.activeAccountId() orelse "", "acc-1");
            expect_eq(reg.activeOrgId() orelse "", "org-42");
            expect_eq(reg.isTokenExpired("acc-1", 15_000, 1_000) catch unreachable, false);
            expect_eq(reg.isTokenExpired("acc-1", 19_500, 1_000) catch unreachable, true);

            expect_eq(reg.removeAccount("acc-1"), true);
            expect_eq(reg.activeAccountId() == null, true);

            reg.migrateLegacyControlAccount("old@capdux.app", "https://capdux.app", "at2", "rt2", 0, true, 2_000) catch unreachable;
            expect_eq(reg.count(), 1);
            expect_eq(reg.activeAccountId() orelse "", "legacy:old@capdux.app@https://capdux.app");

            // Feature flags
            let flags = FeatureFlagRegistry.init(alloc);
            defer flags.deinit();
            flags.register("browser_tunnel", "Experimental browser tunnel gateway", false) catch unreachable;
            expect_eq(flags.isEnabled("browser_tunnel"), false);
            flags.setEnabled("browser_tunnel", true) catch unreachable;
            expect_eq(flags.isEnabled("browser_tunnel"), true);

            // Browser tunnel single-use anti-replay ticket gateway
            let gw = BrowserTunnelGateway.init(alloc, BROWSER_TUNNEL_DEFAULT_TTL_MS);
            defer gw.deinit();

            let t1 = gw.issueTicket(alloc, "s1", "c1", 1, "/ws", "w1", 2, 1_000) catch unreachable;
            defer t1.deinit();
            expect_eq(gw.pendingCount(), 1);

            // Wrong location fails without consuming
            expect_eq(gw.consumeTicket(t1.asSlice(), "s1", "c1", "/other", "w1", 2, 2_000), false);
            expect_eq(gw.pendingCount(), 1);

            // Exact match succeeds and atomically consumes (replay fails)
            expect_eq(gw.consumeTicket(t1.asSlice(), "s1", "c1", "/ws", "w1", 2, 2_000), true);
            expect_eq(gw.consumeTicket(t1.asSlice(), "s1", "c1", "/ws", "w1", 2, 2_001), false);

            // Attachment revocation + reserved ports
            let t2 = gw.issueTicket(alloc, "s2", "c9", 7, "/ws", "w1", 1, 3_000) catch unreachable;
            defer t2.deinit();
            expect_eq(gw.revokeAttachment("s2", "c9", 7), 1);
            expect_eq(gw.pendingCount(), 0);

            gw.addReservedLocalPort(8080) catch unreachable;
            expect_eq(gw.isReservedLocalPort(8080), true);
            expect_eq(gw.removeReservedLocalPort(8080), true);
            expect_eq(gw.isReservedLocalPort(8080), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("7. core/image: header detection, transparency sampling, resize ladder & Photon policy", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            expect_eq(parseImageMime("image/png"), ImageMime.Png);
            expect_eq(isAllowedOutputImageMime("image/webp"), true);
            expect_eq(isAllowedOutputImageMime("image/svg+xml"), false);
            expect_eq(base64EncodedLength(3), 4);
            expect_eq(base64EncodedLength(4), 8);

            // Real PNG IHDR header (1280x720)
            const png_hdr: [24]u8 = [
                0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A,
                0x00, 0x00, 0x00, 0x0D, 'I', 'H', 'D', 'R',
                0x00, 0x00, 0x05, 0x00, // width = 1280
                0x00, 0x00, 0x02, 0xD0, // height = 720
            ];
            const info = detectImageHeader(png_hdr[0..]) catch unreachable;
            expect_eq(info.mime, ImageMime.Png);
            expect_eq(info.width, 1280);
            expect_eq(info.height, 720);

            // Real GIF89a header (320x240)
            const gif_hdr: [10]u8 = [ 'G', 'I', 'F', '8', '9', 'a', 0x40, 0x01, 0xF0, 0x00 ];
            const ginfo = detectImageHeader(gif_hdr[0..]) catch unreachable;
            expect_eq(ginfo.mime, ImageMime.Gif);
            expect_eq(ginfo.width, 320);
            expect_eq(ginfo.height, 240);

            // Transparency grid sampling (2x2 RGBA: 1 transparent pixel = 25% > 5%)
            const rgba_alpha: [16]u8 = [
                255, 0, 0, 255,   0, 255, 0, 255,
                0, 0, 255, 255,   0, 0, 0, 100,
            ];
            expect_eq(hasTransparencySample(rgba_alpha[0..], 2, 2), true);

            const rgba_opaque: [16]u8 = [
                255, 0, 0, 255,   0, 255, 0, 255,
                0, 0, 255, 255,   0, 0, 0, 255,
            ];
            expect_eq(hasTransparencySample(rgba_opaque[0..], 2, 2), false);

            // Resize ladder for 4000x2000 under 2000x2000 limit starts at 2000x1000 then decays by 0.75x
            const lim = ImageLimits {};
            let ladder = planResizeLadder(alloc, 4000, 2000, lim) catch unreachable;
            defer ladder.deinit();
            expect_eq(ladder.len > 5, true);
            expect_eq(ladder.asSlice()[0].width, 2000);
            expect_eq(ladder.asSlice()[0].height, 1000);
            expect_eq(ladder.asSlice()[1].width, 1500);
            expect_eq(ladder.asSlice()[1].height, 750);

            // Normalization policy decisions
            const d_small = evaluateImageNormalizeDecision(128, 128, 20_000, ImageMime.Png, false, lim);
            expect_eq(d_small.action, ImageNormalizeAction.Unchanged);

            const d_opaque_png = evaluateImageNormalizeDecision(1000, 1000, 600_000, ImageMime.Png, false, lim);
            expect_eq(d_opaque_png.action, ImageNormalizeAction.TryJpegPassthrough);

            const d_oversize = evaluateImageNormalizeDecision(4000, 3000, 2_000_000, ImageMime.Png, true, lim);
            expect_eq(d_oversize.action, ImageNormalizeAction.ResizeAndReencode);
            expect_eq(d_oversize.png_first, true);

            const no_resize = ImageLimits { .auto_resize = false };
            const d_err = evaluateImageNormalizeDecision(4000, 3000, 2_000_000, ImageMime.Jpeg, false, no_resize);
            expect_eq(d_err.action, ImageNormalizeAction.SizeError);

            // Photon worker idle eviction & in-process fallback
            let worker = PhotonWorkerState {};
            worker.beginRequest();
            expect_eq(worker.phase, PhotonWorkerPhase.Busy);
            worker.completeRequest(true, 1_000);
            expect_eq(worker.phase, PhotonWorkerPhase.Idle);
            expect_eq(worker.sweepIdle(1_000 + PHOTON_WORKER_IDLE_MS), true);
            expect_eq(worker.phase, PhotonWorkerPhase.Terminated);
            worker.fallbackToInProcess();
            expect_eq(worker.phase, PhotonWorkerPhase.FallbackInProcess);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
