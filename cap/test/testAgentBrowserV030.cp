// Comprehensive Tests for @agent/browser v0.3.0:
//   - networkIdle.cp (CDP Network-Idle State Machine, Worker/Remote-Frame/Resource-Type & Stale-Cutoff filters)
//   - pageState.cp (ViewportSummary, PageStateSnapshot/Diff, ScreenshotDeduplicator, Compliance System Prompt)
//   - recovery.cp (BrowserFailureKind / classifyBrowserError, Context-Loss Recovery Runner, Pure Read-Only HumanGate Detector)
//   - a11y.cp (Unicode NBSP/ZW/Emoji-Decorator normalizeAxText & foldAxText, NativeControlKind, SoM JSON bridge)
//   - Backward-compatibility verification with v0.1.0 & v0.2.0 exports from index.cp
// Uses std.testing.allocator for strict 0-byte memory leak verification.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    // v0.1.0 + v0.2.0 smoke imports (verify zero broken/conflicting exports)
    NodeRole,
    DomNodeInput,
    CompactOptions,
    compactAccessibilityTree,
    DomRect,
    PruneConfig,
    RawDomElement,
    pruneDomToSemanticSnapshot,
    // v0.3.0 networkIdle
    IdleVerdict,
    NetworkIdleTracker,
    isIgnoredResourceType,
    // v0.3.0 pageState
    ViewportSummary,
    PageChangeKind,
    PageStateSnapshot,
    diffPageState,
    fnv1a64,
    ScreenshotDeduplicator,
    formatBrowserAgentSystemPrompt,
    // v0.3.0 recovery
    RecoveryError,
    RecoveryStrategy,
    BrowserFailureKind,
    classifyBrowserError,
    isContextLossError,
    normalizePageText,
    RecoveryAttemptResult,
    ActionAttemptFn,
    executeWithContextLossRecovery,
    HumanGateKind,
    ActionDirective,
    detectHumanGate,
    // v0.3.0 a11y
    NativeControlKind,
    classifyNativeControl,
    isNativeSpecialControl,
    isValidNativeControlValue,
    normalizeAxText,
    foldAxText,
    clipAxText,
    isAxInteractiveRole,
    isAxBlockRole,
    BoundingBox,
    SomBoxEntry,
    computeCompressionPct,
    renderSomAnnotationsJson,
    renderSemanticSomJson,
} from "../../packages/@agent/browser/src/index.cp";

fn mockNavFlakyAction(attempt: u32, userdata: usize): RecoveryAttemptResult {
    * = userdata;
    if (attempt < 2) {
        return RecoveryAttemptResult {
            ok: false,
            error_msg: "Execution context was destroyed during navigation",
            payload: "",
        };
    }
    return RecoveryAttemptResult {
        ok: true,
        error_msg: "",
        payload: "clicked_submit",
    };
}

fn mockTargetClosedAction(attempt: u32, userdata: usize): RecoveryAttemptResult {
    * = attempt;
    * = userdata;
    return RecoveryAttemptResult {
        ok: false,
        error_msg: "Target closed",
        payload: "",
    };
}

fn mockPermissionDeniedAction(attempt: u32, userdata: usize): RecoveryAttemptResult {
    * = attempt;
    * = userdata;
    return RecoveryAttemptResult {
        ok: false,
        error_msg: "Permission denied by policy",
        payload: "",
    };
}

fn mockAlwaysDetachedAction(attempt: u32, userdata: usize): RecoveryAttemptResult {
    * = attempt;
    * = userdata;
    return RecoveryAttemptResult {
        ok: false,
        error_msg: "Node is detached from document",
        payload: "",
    };
}

fn mockRefreshNoop(userdata: usize) {
    * = userdata;
}

fn checkRecoveryErr(
    alloc: std.mem.Allocator,
    max_retries: u32,
    attempt_fn: ActionAttemptFn,
    expected: RecoveryError,
): bool {
    let res = executeWithContextLossRecovery(alloc, max_retries, attempt_fn, mockRefreshNoop, 0) catch |e| {
        return e == expected;
    };
    res.deinit();
    return false;
}

fn main() {
    test("1. networkIdle: tracks main-frame XHR, filters workers/ws/remote-frames & stale long-polls", () => {
        const alloc = std.testing.allocator;

        expect(isIgnoredResourceType("WebSocket"));
        expect(isIgnoredResourceType("EventSource"));
        expect(isIgnoredResourceType("media"));
        expect(isIgnoredResourceType("Ping"));
        expect(isIgnoredResourceType("Manifest"));
        expect(!isIgnoredResourceType("XHR"));
        expect(!isIgnoredResourceType("Fetch"));

        let tracker = NetworkIdleTracker.init(alloc, 1000, 10000, 500);
        defer tracker.deinit();

        // Main-frame XHR tracked
        try tracker.onCdpEventWithType("Network.requestWillBeSent", "req1", "frame-main", "loader-1", "XHR", "", 1050);
        // Web Worker fetch (empty loader_id) ignored
        try tracker.onCdpEventWithType("Network.requestWillBeSent", "req-worker", "frame-main", "", "Fetch", "", 1060);
        // WebSocket / EventSource ignored
        try tracker.onCdpEventWithType("Network.requestWillBeSent", "req-ws", "frame-main", "loader-1", "WebSocket", "", 1070);
        expect_eq(tracker.inflightCount(), 1);
        expect_eq(tracker.evaluate(1600), IdleVerdict.Waiting);

        // Cross-site iframe swap purges its pending request
        try tracker.onCdpEventWithType("Network.requestWillBeSent", "req-iframe", "frame-oop", "loader-2", "Fetch", "", 1080);
        expect_eq(tracker.inflightCount(), 2);
        try tracker.onCdpEvent("Page.frameDetached", "", "frame-oop", "", "swap", 1100);
        expect_eq(tracker.remoteFrameCount(), 1);
        expect_eq(tracker.inflightCount(), 1);
        // Further requests on swapped remote frame are ignored
        try tracker.onCdpEventWithType("Network.requestWillBeSent", "req-iframe-2", "frame-oop", "loader-2", "XHR", "", 1120);
        expect_eq(tracker.inflightCount(), 1);

        // Stale long-poll cutoff: req1 started at 1050; at 3000 it is 1950ms old (> 1500ms)
        expect_eq(tracker.activeInflightCount(3000, 1500), 0);
        expect_eq(tracker.evaluateWithStaleCutoff(3000, 1500), IdleVerdict.IdleReached);

        // Finish req1 -> normal evaluate settles after idle window (500ms)
        try tracker.onCdpEvent("Network.loadingFinished", "req1", "frame-main", "loader-1", "", 1200);
        expect_eq(tracker.inflightCount(), 0);
        expect_eq(tracker.evaluate(1650), IdleVerdict.Waiting);
        expect_eq(tracker.evaluate(1700), IdleVerdict.IdleReached);

        // Re-attach frame and reset tracker
        try tracker.onCdpEvent("Page.frameAttached", "", "frame-oop", "", "", 1750);
        expect_eq(tracker.remoteFrameCount(), 0);
        tracker.reset(2000);
        try tracker.onCdpEvent("Network.requestWillBeSent", "stuck-req", "frame-main", "loader-3", "", 2010);
        expect_eq(tracker.evaluate(12000), IdleVerdict.TimedOut);
    });

    test("2. pageState: ViewportSummary, PageStateDiff transitions, ScreenshotDeduplicator & prompt", () => {
        const alloc = std.testing.allocator;

        const vp = ViewportSummary {
            url: "https://docs.example.com/guide",
            title: "Guide",
            scroll_y: 500,
            viewport_height: 500,
            document_height: 1500,
        };
        expect_eq(vp.scrollPercent(), 50);
        expect_eq(vp.viewportsBelow(), 1);

        let hdr = try vp.formatPageHeader(alloc);
        defer hdr.deinit();
        expect(std.mem.eql(u8, hdr.asSlice(), "[PAGE] title=\"Guide\" url=\"https://docs.example.com/guide\" scroll=50% below=1vp"));

        const s0 = PageStateSnapshot {
            url: "https://shop.example.com/list",
            title: "Catalog",
            doc_token: 1001,
            mutation_seq: 10,
            content_hash: 0xAA01,
            scroll_y: 0,
            interactive_count: 12,
        };

        // Unchanged
        const d_same = diffPageState(s0, s0);
        expect(!d_same.hasChanged());
        expect_eq(d_same.kind, PageChangeKind.Unchanged);

        // Scrolled only
        let s_scroll = s0;
        s_scroll.scroll_y = 320;
        const d_scroll = diffPageState(s0, s_scroll);
        expect(d_scroll.hasChanged());
        expect_eq(d_scroll.kind, PageChangeKind.Scrolled);
        expect_eq(d_scroll.scroll_delta, 320);

        // In-page DOM mutation
        let s_mut = s0;
        s_mut.mutation_seq = 11;
        s_mut.interactive_count = 15;
        const d_mut = diffPageState(s0, s_mut);
        expect_eq(d_mut.kind, PageChangeKind.DomMutated);
        expect_eq(d_mut.interactive_delta, 3);

        // Navigation
        let s_nav = s0;
        s_nav.url = "https://shop.example.com/checkout";
        s_nav.doc_token = 1002;
        const d_nav = diffPageState(s0, s_nav);
        expect_eq(d_nav.kind, PageChangeKind.Navigated);
        expect(d_nav.url_changed);
        expect(d_nav.doc_changed);
        let nav_txt = try d_nav.formatSummary(alloc, s_nav.url);
        defer nav_txt.deinit();
        expect(std.mem.eql(u8, nav_txt.asSlice(), "navigated to https://shop.example.com/checkout"));

        // ScreenshotDeduplicator
        let dedup = ScreenshotDeduplicator.init();
        expect(!dedup.shouldEmitFrame(""));
        expect(dedup.shouldEmitFrame("PNG_FRAME_A"));
        expect(!dedup.shouldEmitFrame("PNG_FRAME_A"));
        expect(dedup.shouldEmitFrame("PNG_FRAME_B"));
        expect(!dedup.shouldEmitFrame("PNG_FRAME_A"));
        expect_eq(dedup.total_seen, 5);
        expect_eq(dedup.total_suppressed, 3);
        expect(fnv1a64("PNG_FRAME_A") != fnv1a64("PNG_FRAME_B"));

        // Compliance system prompt
        let prompt = try formatBrowserAgentSystemPrompt(alloc, 25, "docs.example.com");
        defer prompt.deinit();
        expect(std.mem.indexOf(u8, prompt.asSlice(), "AwaitHuman") != null);
        expect(std.mem.indexOf(u8, prompt.asSlice(), "docs.example.com") != null);
    });

    test("3. recovery: BrowserFailureKind classifier, context-loss runner & normalizePageText", () => {
        const alloc = std.testing.allocator;

        // RefreshAndRetry: execution context destroyed & cannot find context
        const c_ctx = classifyBrowserError("Execution context destroyed");
        expect_eq(c_ctx.kind, BrowserFailureKind.ExecutionContextDestroyed);
        expect_eq(c_ctx.strategy, RecoveryStrategy.RefreshAndRetry);
        expect(c_ctx.retryable);
        expect(c_ctx.needs_refresh);
        expect(c_ctx.is_context_loss);
        expect(isContextLossError("Execution context destroyed"));

        const c_find = classifyBrowserError("Cannot find context with specified id");
        expect_eq(c_find.kind, BrowserFailureKind.ExecutionContextDestroyed);
        expect_eq(c_find.strategy, RecoveryStrategy.RefreshAndRetry);

        // RefreshAndRetry: detached DOM node
        const c_det = classifyBrowserError("Node is detached from document");
        expect_eq(c_det.kind, BrowserFailureKind.NodeDetached);
        expect_eq(c_det.strategy, RecoveryStrategy.RefreshAndRetry);
        expect(c_det.retryable);
        expect(c_det.needs_refresh);

        // ShortRetry: transient timeout / covered target
        const c_to = classifyBrowserError("CDP operation timed out after 15000ms");
        expect_eq(c_to.kind, BrowserFailureKind.TransientTimeout);
        expect_eq(c_to.strategy, RecoveryStrategy.ShortRetry);
        expect(c_to.retryable);
        expect(!c_to.needs_refresh);

        // Unrecoverable: Target closed
        const c_closed = classifyBrowserError("Protocol error: Target closed.");
        expect_eq(c_closed.kind, BrowserFailureKind.TargetClosed);
        expect_eq(c_closed.strategy, RecoveryStrategy.None);
        expect(!c_closed.retryable);
        expect(isContextLossError("Target closed"));

        // Unrecoverable: Permanent policy error
        const c_perm = classifyBrowserError("Permission denied");
        expect_eq(c_perm.kind, BrowserFailureKind.PermanentError);
        expect_eq(c_perm.strategy, RecoveryStrategy.None);
        expect(!c_perm.retryable);

        // normalizePageText preserves interior U+00A0 & replaces lone surrogate escape with U+FFFD
        let cleaned = try normalizePageText(alloc, "  Hello\t\n  world\xC2\xA02026 \\ud83d ok  ");
        defer cleaned.deinit();
        expect(std.mem.eql(u8, cleaned.asSlice(), "Hello world\xC2\xA02026 \xEF\xBF\xBD ok"));

        // Bounded recovery succeeds after 2 refreshes
        let ok_res = try executeWithContextLossRecovery(alloc, 3, mockNavFlakyAction, mockRefreshNoop, 0);
        defer ok_res.deinit();
        expect_eq(ok_res.attempts, 3);
        expect_eq(ok_res.refreshes, 2);
        expect(std.mem.eql(u8, ok_res.payload.asSlice(), "clicked_submit"));

        // Fails fast on Target closed & Permission denied
        expect(checkRecoveryErr(alloc, 3, mockTargetClosedAction, RecoveryError.NonTransientFailure));
        expect(checkRecoveryErr(alloc, 3, mockPermissionDeniedAction, RecoveryError.NonTransientFailure));

        // Exhausts bounded retries on persistent detached node
        expect(checkRecoveryErr(alloc, 2, mockAlwaysDetachedAction, RecoveryError.RetriesExhausted));
    });

    test("4. recovery: pure read-only detectHumanGate emits AwaitHuman on all gate classes", () => {
        // Clean documentation page -> Proceed
        const clean = detectHumanGate(
            "https://docs.example.com/api/reference",
            "API Reference",
            "Welcome to the developer documentation.",
        );
        expect_eq(clean.kind, HumanGateKind.None);
        expect_eq(clean.directive, ActionDirective.Proceed);
        expect(!clean.requiresHuman());

        // LoginWall
        const login = detectHumanGate(
            "https://app.example.com/login?next=/dashboard",
            "Sign In - Example",
            "Enter your email and password.",
        );
        expect_eq(login.kind, HumanGateKind.LoginWall);
        expect_eq(login.directive, ActionDirective.AwaitHuman);
        expect(login.requiresHuman());

        // VerificationChallenge
        const challenge = detectHumanGate(
            "https://portal.example.com/check",
            "Just a moment...",
            "Please verify you are human to continue.",
        );
        expect_eq(challenge.kind, HumanGateKind.VerificationChallenge);
        expect_eq(challenge.directive, ActionDirective.AwaitHuman);
        expect(challenge.requiresHuman());

        // MfaRequired
        const mfa = detectHumanGate(
            "https://app.example.com/account",
            "Two-Factor Verification",
            "Enter the 6-digit authenticator code from your device.",
        );
        expect_eq(mfa.kind, HumanGateKind.MfaRequired);
        expect_eq(mfa.directive, ActionDirective.AwaitHuman);
        expect(mfa.requiresHuman());

        // ConsentWall
        const consent = detectHumanGate(
            "https://news.example.com/article",
            "Before you continue to Example News",
            "Manage cookie preferences or accept all cookies.",
        );
        expect_eq(consent.kind, HumanGateKind.ConsentWall);
        expect_eq(consent.directive, ActionDirective.AwaitHuman);
        expect(consent.requiresHuman());
    });

    test("5. a11y: normalizeAxText/foldAxText (NBSP, ZW, BOM, isolated emoji decorators) & clipAxText", () => {
        const alloc = std.testing.allocator;

        // NBSP (U+00A0), narrow NBSP (U+202F), ZWSP (U+200B), BOM (U+FEFF),
        // isolated VS16 (U+FE0F), isolated skin-tone (U+1F3FD), lone surrogate escape \ud83d
        const messy = "\xEF\xBB\xBF\xC2\xA0  Order\xC2\xA0\xC2\xA0Summary\xE2\x80\x8B \xEF\xB8\x8F \xF0\x9F\x8F\xBD \xE2\x80\xAF\tTotal: $42 \\ud83d  \xC2\xA0";
        let norm = try normalizeAxText(alloc, messy);
        defer norm.deinit();
        expect(std.mem.eql(u8, norm.asSlice(), "Order Summary Total: $42"));

        let folded = try foldAxText(alloc, messy);
        defer folded.deinit();
        expect(std.mem.eql(u8, folded.asSlice(), "order summary total: $42"));

        // Pure NBSP / zero-width spacer collapses to empty string
        let blank = try normalizeAxText(alloc, "\xC2\xA0\xE2\x80\x8B\xEF\xBB\xBF\xEF\xB8\x8F");
        defer blank.deinit();
        expect_eq(blank.length(), 0);

        // Valid emoji + VS16 (U+26A0 U+FE0F) is preserved while trailing isolated VS16 is stripped
        let emoji_ok = try normalizeAxText(alloc, "Alert \xE2\x9A\xA0\xEF\xB8\x8F  \xEF\xB8\x8F Done");
        defer emoji_ok.deinit();
        expect(std.mem.eql(u8, emoji_ok.asSlice(), "Alert \xE2\x9A\xA0\xEF\xB8\x8F Done"));

        // UTF-8 safe clipAxText
        let clipped = try clipAxText(alloc, "Checkout Summary Details", 12);
        defer clipped.deinit();
        expect(clipped.length() <= 12);
        expect(std.mem.eql(u8, clipped.asSlice(), "Checkout ..."));
    });

    test("6. a11y: NativeControlKind recognition, value validation & SoM JSON bridge with semanticDom", () => {
        const alloc = std.testing.allocator;

        expect_eq(classifyNativeControl("input", "date", ""), NativeControlKind.Date);
        expect_eq(classifyNativeControl("input", "time", ""), NativeControlKind.Time);
        expect_eq(classifyNativeControl("input", "datetime-local", ""), NativeControlKind.DateTimeLocal);
        expect_eq(classifyNativeControl("input", "month", ""), NativeControlKind.Month);
        expect_eq(classifyNativeControl("input", "week", ""), NativeControlKind.Week);
        expect_eq(classifyNativeControl("input", "color", ""), NativeControlKind.Color);
        expect_eq(classifyNativeControl("input", "range", ""), NativeControlKind.Range);
        expect_eq(classifyNativeControl("select", "", ""), NativeControlKind.Select);
        expect_eq(classifyNativeControl("input", "file", ""), NativeControlKind.File);
        expect_eq(classifyNativeControl("input", "text", "textbox"), NativeControlKind.None);

        // AX role fallback recognition
        expect_eq(classifyNativeControl("", "", "Date"), NativeControlKind.Date);
        expect_eq(classifyNativeControl("", "", "InputTime"), NativeControlKind.Time);
        expect_eq(classifyNativeControl("", "", "DateTime"), NativeControlKind.DateTimeLocal);
        expect_eq(classifyNativeControl("", "", "ColorWell"), NativeControlKind.Color);
        expect_eq(classifyNativeControl("", "", "slider"), NativeControlKind.Range);

        expect(isNativeSpecialControl("input", "date", ""));
        expect(!isNativeSpecialControl("input", "email", "textbox"));
        expect(NativeControlKind.Date.isDateOrTime());
        expect(NativeControlKind.Color.requiresDirectValueSet());
        expect(!NativeControlKind.Color.isDateOrTime());

        // Format validation
        expect(isValidNativeControlValue(.Date, "2026-12-27"));
        expect(!isValidNativeControlValue(.Date, "2026-13-01"));
        expect(isValidNativeControlValue(.Time, "14:30"));
        expect(isValidNativeControlValue(.Time, "14:30:59"));
        expect(!isValidNativeControlValue(.Time, "25:00"));
        expect(isValidNativeControlValue(.DateTimeLocal, "2026-12-27T09:15"));
        expect(!isValidNativeControlValue(.DateTimeLocal, "2026-12-27 09:15"));
        expect(isValidNativeControlValue(.Month, "2026-12"));
        expect(!isValidNativeControlValue(.Month, "2026-00"));
        expect(isValidNativeControlValue(.Week, "2026-W52"));
        expect(!isValidNativeControlValue(.Week, "2026-W60"));
        expect(isValidNativeControlValue(.Color, "#1a2B3c"));
        expect(!isValidNativeControlValue(.Color, "red"));
        expect(isValidNativeControlValue(.Range, "-12.5"));
        expect(!isValidNativeControlValue(.Range, "abc"));

        // AX interactive/block role predicates & compression pct
        expect(isAxInteractiveRole("button"));
        expect(isAxInteractiveRole("combobox"));
        expect(!isAxInteractiveRole("paragraph"));
        expect(isAxBlockRole("paragraph"));
        expect(isAxBlockRole("LabelText"));
        expect_eq(computeCompressionPct(1000, 150), 85);

        // Lightweight SomBoxEntry JSON rendering
        const boxes: [1]SomBoxEntry = [
            SomBoxEntry {
                ref_id: 1,
                role: "button",
                bbox: BoundingBox { x: 10, y: 20, w: 120, h: 36 },
            },
        ];
        let som_json = try renderSomAnnotationsJson(alloc, &boxes);
        defer som_json.deinit();
        expect(std.mem.eql(u8, som_json.asSlice(), "[{\"ref_id\":1,\"role\":\"button\",\"x\":10,\"y\":20,\"w\":120,\"h\":36}]"));

        // End-to-end bridge with v0.2.0 pruneDomToSemanticSnapshot + v0.1.0 compactAccessibilityTree
        const raw_dom: [1]RawDomElement = [
            RawDomElement {
                node_id: 7,
                tag: "button",
                role: "button",
                text: "Apply Date",
                css_selector: "#apply-date",
                bounds: DomRect { x: 100.0, y: 200.0, width: 120.0, height: 40.0 },
                visible: true,
                interactive: true,
            },
        ];
        let snap = try pruneDomToSemanticSnapshot(alloc, &raw_dom, PruneConfig {});
        defer snap.deinit();
        let bridged = try renderSemanticSomJson(alloc, snap.som_boxes.items);
        defer bridged.deinit();
        expect(std.mem.eql(u8, bridged.asSlice(), "[{\"ref_id\":1,\"role\":\"button\",\"x\":100,\"y\":200,\"w\":120,\"h\":40}]"));

        const ax_nodes: [1]DomNodeInput = [
            DomNodeInput {
                node_id: 1,
                role: NodeRole.Button,
                tag: "button",
                text: "Confirm",
            },
        ];
        let compacted = try compactAccessibilityTree(alloc, &ax_nodes, CompactOptions {});
        defer compacted.deinit();
        expect_eq(compacted.stats.interactive_ref_count, 1);
    });
}
