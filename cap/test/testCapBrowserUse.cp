// End-to-end test suite for @cap/browser-use — Pure-CP Browser-Use Agent
// observation/action loop adapter bridging cap:harness (initBrowserUse + LoopGuard)
// with headless browsers (cap:cdp / CapSurf).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    HarnessPreset,
    HarnessPhase,
    initBrowserUse,
} from "cap:harness";
import {
    BROWSER_USE_VERSION,
    BrowserUseError,
    DomRole,
    domRoleName,
    isInteractiveRole,
    domRoleFromTagAndAttr,
    DomElement,
    PageObservation,
    buildElementMap,
    formatObservationForLlm,
    BrowserActionKind,
    browserActionKindName,
    BrowserAction,
    resolveTargetElement,
    validateActionAgainstObservation,
    actionToJson,
    parseBrowserActionJson,
    fingerprintObservation,
    fingerprintAction,
    formatHarnessActionKey,
    LoopCheckResult,
    BrowserLoopTracker,
} from "@cap/browser-use";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn expectResolveError(obs: *const PageObservation, idx: u32, expected: BrowserUseError): bool {
    const _res = resolveTargetElement(obs, idx) catch |e| {
        return e == expected;
    };
    return false;
}

fn expectParseError(alloc: std.mem.Allocator, input: []const u8, expected: BrowserUseError): bool {
    let act = parseBrowserActionJson(alloc, input) catch |e| {
        return e == expected;
    };
    act.deinit();
    return false;
}

test("1. @cap/browser-use — PageObservation, buildElementMap, formatObservationForLlm & strict max_chars", () => {
    const alloc = std.heap.page_allocator;
    expect(std.mem.eql(u8, BROWSER_USE_VERSION, "1.0.0")).toBe(true);

    // Role classification helpers
    expect(domRoleFromTagAndAttr("button", "", "") == DomRole.Button).toBe(true);
    expect(domRoleFromTagAndAttr("a", "", "") == DomRole.Link).toBe(true);
    expect(domRoleFromTagAndAttr("input", "", "checkbox") == DomRole.Checkbox).toBe(true);
    expect(domRoleFromTagAndAttr("input", "", "radio") == DomRole.Radio).toBe(true);
    expect(domRoleFromTagAndAttr("div", "menuitem", "") == DomRole.MenuItem).toBe(true);
    expect(domRoleFromTagAndAttr("div", "tab", "") == DomRole.Tab).toBe(true);
    expect(isInteractiveRole(DomRole.Button)).toBe(true);
    expect(isInteractiveRole(DomRole.Text)).toBe(false);
    expect(std.mem.eql(u8, domRoleName(DomRole.Textarea), "textarea")).toBe(true);

    const raw: [5]DomElement = [
        DomElement {
            role: DomRole.Button,
            tag: "button",
            text: "  Sign   In  ",
            selector: "#login-btn",
            visible: true,
            enabled: true,
        },
        DomElement {
            role: DomRole.Button,
            tag: "button",
            text: "Hidden Modal Close",
            selector: "#secret-close",
            visible: false,
            enabled: true,
        },
        DomElement {
            role: DomRole.Input,
            tag: "input",
            placeholder: "Email",
            aria_label: "Email address",
            selector: "input[name=email]",
            visible: true,
            enabled: true,
        },
        DomElement {
            role: DomRole.Link,
            tag: "a",
            text: "Create Account",
            href: "/signup",
            selector: "a.signup",
            visible: true,
            enabled: true,
        },
        DomElement {
            role: DomRole.Button,
            tag: "button",
            text: "Checkout",
            selector: "#checkout",
            visible: true,
            enabled: false,
        },
    ];

    // buildElementMap filters invisible elements and assigns 1-based indices [1..4]
    const indexed = buildElementMap(alloc, raw[0..])?;
    defer alloc.free(indexed);
    expect_eq(indexed.len, 4 as usize);
    expect_eq(indexed[0].index, 1 as u32);
    expect_eq(indexed[1].index, 2 as u32);
    expect_eq(indexed[2].index, 3 as u32);
    expect_eq(indexed[3].index, 4 as u32);

    // Format directly from raw (containing invisible element) to verify formatter also skips invisible
    const obs = PageObservation {
        url: "https://example.com/login",
        title: "Sign In — Portal",
        elements: raw[0..],
        text_excerpt: "Welcome back! Please sign in to continue.",
        scroll_y: 120,
        viewport_h: 800,
        doc_h: 2400,
    };

    const full_map = formatObservationForLlm(alloc, &obs, 2048)?;
    defer alloc.free(full_map);

    expect(containsSubstr(full_map, "URL: https://example.com/login\n")).toBe(true);
    expect(containsSubstr(full_map, "Title: Sign In — Portal\n")).toBe(true);
    expect(containsSubstr(full_map, "[1] <button> Sign In\n")).toBe(true);
    expect(containsSubstr(full_map, "[2] <input placeholder=\"Email\" aria=\"Email address\">\n")).toBe(true);
    expect(containsSubstr(full_map, "[3] <a href=\"/signup\"> Create Account\n")).toBe(true);
    expect(containsSubstr(full_map, "[4] <button disabled> Checkout\n")).toBe(true);
    expect(containsSubstr(full_map, "Hidden Modal Close")).toBe(false);
    expect(containsSubstr(full_map, "Excerpt: Welcome back!")).toBe(true);

    // Strict max_chars enforcement across edge budgets
    const cap_0 = formatObservationForLlm(alloc, &obs, 0)?;
    defer alloc.free(cap_0);
    expect_eq(cap_0.len, 0 as usize);

    const cap_2 = formatObservationForLlm(alloc, &obs, 2)?;
    defer alloc.free(cap_2);
    expect(cap_2.len <= 2).toBe(true);

    const cap_48 = formatObservationForLlm(alloc, &obs, 48)?;
    defer alloc.free(cap_48);
    expect(cap_48.len <= 48).toBe(true);
    expect(std.mem.endsWith(u8, cap_48, "...")).toBe(true);
});

test("2. @cap/browser-use — BrowserAction RFC 8259 JSON codec round-trip & element validation", () => {
    const alloc = std.heap.page_allocator;

    // 2a. Round-trip all 8 action kinds
    const actions: [8]BrowserAction = [
        BrowserAction.navigate("https://example.com/search?q=cp+lang&page=1"),
        BrowserAction.click(3),
        BrowserAction.typeText(2, "alice@example.com\n\"quoted\"", true),
        BrowserAction.scroll(-450),
        BrowserAction.wait(1200),
        BrowserAction.back(),
        BrowserAction.extract("flight prices in USD"),
        BrowserAction.done("Lowest fare is $299 on Flight CP101"),
    ];

    let i: usize = 0;
    while (i < actions.len) {
        const encoded = actionToJson(alloc, &actions[i])?;
        defer alloc.free(encoded);

        let decoded = parseBrowserActionJson(alloc, encoded)?;
        defer decoded.deinit();

        expect(decoded.kind == actions[i].kind).toBe(true);
        expect_eq(decoded.element_index, actions[i].element_index);
        expect(std.mem.eql(u8, decoded.url, actions[i].url)).toBe(true);
        expect(std.mem.eql(u8, decoded.text, actions[i].text)).toBe(true);
        expect(decoded.submit == actions[i].submit).toBe(true);
        expect_eq(decoded.delta_y, actions[i].delta_y);
        expect_eq(decoded.wait_ms, actions[i].wait_ms);
        expect(std.mem.eql(u8, decoded.query, actions[i].query)).toBe(true);
        expect(std.mem.eql(u8, decoded.answer, actions[i].answer)).toBe(true);
        i += 1;
    }

    // 2b. Unicode escape & surrogate pair decoding + unknown extra metadata ignored
    let uni = parseBrowserActionJson(
        alloc,
        "{\"action\":\"done\",\"answer\":\"OK \\u0041 \\uD83D\\uDE80\",\"meta\":{\"confidence\":0.98,\"tags\":[\"fast\"]}}",
    )?;
    defer uni.deinit();
    expect(uni.kind == BrowserActionKind.Done).toBe(true);
    expect(std.mem.eql(u8, uni.answer, "OK A 🚀")).toBe(true);

    // 2c. Strict RFC 8259 error cases
    expect(expectParseError(alloc, "{\"action\":\"fly\"}", BrowserUseError.UnknownAction)).toBe(true);
    expect(expectParseError(alloc, "{\"action\":\"click\"}", BrowserUseError.MissingField)).toBe(true);
    expect(expectParseError(alloc, "{\"action\":\"navigate\",\"url\":\"\"}", BrowserUseError.MissingField)).toBe(true);
    expect(expectParseError(alloc, "{\"action\":\"click\",\"element_index\":01}", BrowserUseError.InvalidJson)).toBe(true);
    expect(expectParseError(alloc, "{\"action\":\"back\"} trailing", BrowserUseError.InvalidJson)).toBe(true);
    expect(expectParseError(alloc, "{\"action\":\"scroll\",\"delta_y\":1.5}", BrowserUseError.InvalidFieldType)).toBe(true);
    expect(expectParseError(alloc, "{\"action\":\"type\",\"element_index\":1,\"text\":\"hi\",\"submit\":\"yes\"}", BrowserUseError.InvalidFieldType)).toBe(true);

    // 2d. Element bounds & disabled validation against PageObservation
    const elems: [3]DomElement = [
        DomElement { index: 1, role: DomRole.Button, tag: "button", text: "Search", visible: true, enabled: true },
        DomElement { index: 2, role: DomRole.Button, tag: "button", text: "Pay Now", visible: true, enabled: false },
        DomElement { index: 3, role: DomRole.Link, tag: "a", text: "Hidden", visible: false, enabled: true },
    ];
    const obs = PageObservation {
        url: "https://shop.example.com",
        title: "Shop",
        elements: elems[0..],
    };

    const ok_el = resolveTargetElement(&obs, 1)?;
    expect(std.mem.eql(u8, ok_el.text, "Search")).toBe(true);

    expect(expectResolveError(&obs, 0, BrowserUseError.ElementNotFound)).toBe(true);
    expect(expectResolveError(&obs, 2, BrowserUseError.ElementDisabled)).toBe(true);
    expect(expectResolveError(&obs, 3, BrowserUseError.ElementNotFound)).toBe(true);
    expect(expectResolveError(&obs, 99, BrowserUseError.ElementNotFound)).toBe(true);

    const click_ok = BrowserAction.click(1);
    validateActionAgainstObservation(&obs, &click_ok)?;
});

test("3. @cap/browser-use — fingerprintObservation sensitivity & BrowserLoopTracker stuck/oscillation", () => {
    const elems_a: [2]DomElement = [
        DomElement { index: 1, role: DomRole.Button, tag: "button", text: "Next", visible: true, enabled: true },
        DomElement { index: 2, role: DomRole.Text, tag: "div", text: "Hidden v1", visible: false, enabled: true },
    ];
    const elems_a_hidden_changed: [2]DomElement = [
        DomElement { index: 1, role: DomRole.Button, tag: "button", text: "Next", visible: true, enabled: true },
        DomElement { index: 2, role: DomRole.Text, tag: "div", text: "Hidden v2 different", visible: false, enabled: true },
    ];
    const elems_b: [1]DomElement = [
        DomElement { index: 1, role: DomRole.Button, tag: "button", text: "Back", visible: true, enabled: true },
    ];

    const obs_a1 = PageObservation { url: "https://app.test/step1", title: "Step 1", elements: elems_a[0..], scroll_y: 0 };
    const obs_a2 = PageObservation { url: "https://app.test/step1", title: "Step 1", elements: elems_a_hidden_changed[0..], scroll_y: 0 };
    const obs_scrolled = PageObservation { url: "https://app.test/step1", title: "Step 1", elements: elems_a[0..], scroll_y: 300 };
    const obs_b = PageObservation { url: "https://app.test/step2", title: "Step 2", elements: elems_b[0..], scroll_y: 0 };

    // Invisible DOM noise must NOT change the page fingerprint
    const fp_a1 = fingerprintObservation(&obs_a1);
    const fp_a2 = fingerprintObservation(&obs_a2);
    expect_eq(fp_a1, fp_a2);

    // Scroll position or visible DOM changes MUST change the fingerprint
    const fp_scroll = fingerprintObservation(&obs_scrolled);
    const fp_b = fingerprintObservation(&obs_b);
    expect(fp_a1 != fp_scroll).toBe(true);
    expect(fp_a1 != fp_b).toBe(true);

    // 3a. StuckOnSameState detection (max_stuck_steps = 2)
    let tracker = BrowserLoopTracker.init(2);
    defer tracker.deinit();

    const click1 = BrowserAction.click(1);
    expect(tracker.recordStep(&obs_a1, &click1) == LoopCheckResult.Ok).toBe(true);
    // Same click on scrolled state -> DOM state changed, so NOT stuck
    expect(tracker.recordStep(&obs_scrolled, &click1) == LoopCheckResult.Ok).toBe(true);
    // Repeating same click on unchanged scrolled state -> StuckOnSameState!
    expect(tracker.recordStep(&obs_scrolled, &click1) == LoopCheckResult.StuckOnSameState).toBe(true);
    expect_eq(tracker.stepCount(), 3 as u64);

    // 3b. A-B-A-B Oscillation detection
    tracker.reset();
    expect_eq(tracker.historyLen(), 0 as usize);
    const act_a = BrowserAction.click(1);
    const act_b = BrowserAction.back();

    expect(tracker.recordStep(&obs_a1, &act_a) == LoopCheckResult.Ok).toBe(true);
    expect(tracker.recordStep(&obs_b, &act_b) == LoopCheckResult.Ok).toBe(true);
    expect(tracker.recordStep(&obs_a1, &act_a) == LoopCheckResult.Ok).toBe(true);
    expect(tracker.recordStep(&obs_b, &act_b) == LoopCheckResult.Oscillating).toBe(true);
});

test("4. @cap/browser-use — Integration with cap:harness initBrowserUse preset & LoopGuard", () => {
    const alloc = std.heap.page_allocator;

    let graph = initBrowserUse(alloc, "bu-adapter-1", "Search and book cheapest flight")?;
    defer graph.deinit();

    expect(graph.preset == HarnessPreset.BrowserUse).toBe(true);
    expect_eq(graph.budget_guard.budget.max_repeated_tool_calls, 2 as u32);

    // Configure BrowserLoopTracker from the harness preset's tight loop budget
    let tracker = BrowserLoopTracker.init(graph.budget_guard.budget.max_repeated_tool_calls);
    defer tracker.deinit();

    const elems_page1: [2]DomElement = [
        DomElement { index: 1, role: DomRole.Input, tag: "input", placeholder: "Destination", visible: true, enabled: true },
        DomElement { index: 2, role: DomRole.Button, tag: "button", text: "Search Flights", visible: true, enabled: true },
    ];
    const obs1 = PageObservation {
        url: "https://travel.example.com",
        title: "Flights",
        elements: elems_page1[0..],
        scroll_y: 0,
        viewport_h: 900,
        doc_h: 1800,
    };

    // Step 1: Type destination -> allowed by both tracker and harness LoopGuard
    const type_act = BrowserAction.typeText(1, "Tokyo", true);
    validateActionAgainstObservation(&obs1, &type_act)?;
    expect(tracker.recordStep(&obs1, &type_act) == LoopCheckResult.Ok).toBe(true);
    const key1 = formatHarnessActionKey(alloc, &obs1, &type_act)?;
    defer alloc.free(key1);
    const v1 = graph.recordToolCall(browserActionKindName(type_act.kind), key1)?;
    expect(v1.isAllow()).toBe(true);

    // Step 2: Click Search Flights (1st attempt) -> allowed
    const click_act = BrowserAction.click(2);
    validateActionAgainstObservation(&obs1, &click_act)?;
    expect(tracker.recordStep(&obs1, &click_act) == LoopCheckResult.Ok).toBe(true);
    const key2 = formatHarnessActionKey(alloc, &obs1, &click_act)?;
    defer alloc.free(key2);
    const v2 = graph.recordToolCall(browserActionKindName(click_act.kind), key2)?;
    expect(v2.isAllow()).toBe(true);

    // Step 3: Click Search Flights again on unchanged DOM -> BOTH tracker & harness LoopGuard halt!
    expect(tracker.recordStep(&obs1, &click_act) == LoopCheckResult.StuckOnSameState).toBe(true);
    const key3 = formatHarnessActionKey(alloc, &obs1, &click_act)?;
    defer alloc.free(key3);
    const v3 = graph.recordToolCall(browserActionKindName(click_act.kind), key3)?;
    expect(v3.isHalt()).toBe(true);
    expect(graph.phase == HarnessPhase.Halted).toBe(true);
    expect(std.mem.eql(u8, graph.halt_reason, "repeated_tool_call_loop")).toBe(true);
});

test("5. @cap/browser-use — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const raw: [3]DomElement = [
            DomElement { role: DomRole.Input, tag: "input", placeholder: "Query", visible: true, enabled: true },
            DomElement { role: DomRole.Button, tag: "button", text: "Go", visible: true, enabled: true },
            DomElement { role: DomRole.Link, tag: "a", text: "Hidden", visible: false, enabled: true },
        ];
        const indexed = buildElementMap(alloc, raw[0..])?;
        defer alloc.free(indexed);

        const obs = PageObservation {
            url: "https://raii.example.com",
            title: "RAII Check",
            elements: indexed,
            text_excerpt: "Deterministic cleanup verification.",
            scroll_y: 0,
            viewport_h: 720,
            doc_h: 1440,
        };

        const rendered = formatObservationForLlm(alloc, &obs, 512)?;
        defer alloc.free(rendered);
        expect(rendered.len > 0 && rendered.len <= 512).toBe(true);

        // 5a. Automatic scope-exit `~init()` on parsed BrowserAction (no explicit deinit)
        let auto_act = parseBrowserActionJson(
            alloc,
            "{\"action\":\"type\",\"element_index\":1,\"text\":\"hello world\",\"submit\":true}",
        )?;
        expect(auto_act.kind == BrowserActionKind.Type).toBe(true);
        const encoded = actionToJson(alloc, &auto_act)?;
        defer alloc.free(encoded);

        // 5b. Explicit `deinit()` + automatic `~init()` idempotency on parsed BrowserAction
        let explicit_act = parseBrowserActionJson(
            alloc,
            "{\"action\":\"navigate\",\"url\":\"https://raii.example.com/next\"}",
        )?;
        defer explicit_act.deinit();
        expect(explicit_act.kind == BrowserActionKind.Navigate).toBe(true);

        // 5c. Automatic scope-exit `~init()` on BrowserLoopTracker (no explicit deinit)
        let auto_tracker = BrowserLoopTracker.initWithOscillation(3, 2);
        expect(auto_tracker.recordStep(&obs, &auto_act) == LoopCheckResult.Ok).toBe(true);

        // 5d. Explicit `deinit()` + automatic `~init()` idempotency on BrowserLoopTracker
        let explicit_tracker = BrowserLoopTracker.init(2);
        defer explicit_tracker.deinit();
        expect(explicit_tracker.recordStep(&obs, &explicit_act) == LoopCheckResult.Ok).toBe(true);

        // 5e. Harness key + initBrowserUse zero-leak check
        let graph = initBrowserUse(alloc, "raii-bu", "Zero leak browser loop")?;
        defer graph.deinit();
        const key = formatHarnessActionKey(alloc, &obs, &auto_act)?;
        defer alloc.free(key);
        const verdict = graph.recordToolCall(browserActionKindName(auto_act.kind), key)?;
        expect(verdict.isAllow()).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
