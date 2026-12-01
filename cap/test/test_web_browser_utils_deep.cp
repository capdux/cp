// Origin: Pure-CP Stdlib Deep Test Suite (cap:web/devices, cap:web/keyboard, cap:web/selector) | Created: 2026-12-01
// Comprehensive zero-leak verification covering:
//   1. cap:web/devices — 155 KnownDevices profiles, lookup, landscape variants & shortcuts
//   2. cap:web/keyboard — 110 W3C UI Events named keys, O(1) ASCII fast-path & Shift resolution
//   3. cap:web/selector — 16-lane SIMD pre-checks, unified extended selector parser (css=, xpath=, //,
//      text=, role=, aria/, pierce/, >>>, >>>>, >>, testid=, ::-p-*) & safe JS query compiler

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    DeviceViewport,
    DeviceDescriptor,
    KNOWN_DEVICES,
    findKnownDevice,
    KnownDevices,
} from "cap:web/devices";
import {
    KeyDefinition,
    NAMED_KEYS,
    USKeyboardLayout,
} from "cap:web/keyboard";
import {
    ExtSelectorError,
    ExtSelectorKind,
    ExtSelectorCombinator,
    ExtRoleOptions,
    hasComplexSelectorSimd,
    hasCustomPrefixSimd,
    indexOfByteSimd,
    ExtSelectorParser,
    ExtSelectorCompiler,
} from "cap:web/selector";
import {
    KnownDevices as WebKnownDevices,
    USKeyboardLayout as WebUSKeyboardLayout,
    ExtSelectorParser as WebExtSelectorParser,
    ExtSelectorCompiler as WebExtSelectorCompiler,
} from "cap:web";

// ============================================================================
// Test 1: cap:web/devices — 155 Device Profiles, Lookup & Shortcuts
// ============================================================================

fn testDevicesProfilesAndLookup()! {
    expect_eq(KnownDevices.count(), 155);
    expect_eq(KNOWN_DEVICES.len, 155);
    expect_eq(KnownDevices.all().len, 155);
    expect_eq(WebKnownDevices.count(), 155);

    // Every profile must have non-empty name, user_agent and valid positive viewport
    for (dev of KnownDevices.all()) {
        expect_eq(dev.name.len > 0, true);
        expect_eq(dev.user_agent.len > 0, true);
        expect_eq(dev.viewport.width > 0, true);
        expect_eq(dev.viewport.height > 0, true);
        expect_eq(dev.viewport.device_scale_factor > 0.0, true);
    }

    // Lookup existing mobile portrait & landscape variants
    const iphone15 = findKnownDevice("iPhone 15 Pro") ?? return error.MissingIphone15;
    expect_eq(iphone15.viewport.is_mobile, true);
    expect_eq(iphone15.viewport.has_touch, true);
    expect_eq(iphone15.viewport.is_landscape, false);
    expect_eq(iphone15.viewport.width < iphone15.viewport.height, true);

    const pixel5_land = KnownDevices.get("Pixel 5 landscape") ?? return error.MissingPixel5Land;
    expect_eq(pixel5_land.viewport.width, 851);
    expect_eq(pixel5_land.viewport.height, 393);
    expect_eq(pixel5_land.viewport.is_landscape, true);
    expect_eq(pixel5_land.viewport.is_mobile, true);

    // Desktop preset
    const desktop = KnownDevices.desktop1080p();
    expect_eq(std.mem.eql(u8, desktop.name, "Desktop 1920x1080"), true);
    expect_eq(desktop.viewport.width, 1920);
    expect_eq(desktop.viewport.height, 1080);
    expect_eq(desktop.viewport.is_mobile, false);
    expect_eq(desktop.viewport.has_touch, false);

    // Other shortcuts return valid descriptors
    expect_eq(KnownDevices.iPhone12().viewport.is_mobile, true);
    expect_eq(KnownDevices.iPhone13().viewport.is_mobile, true);
    expect_eq(KnownDevices.iPhone14().viewport.is_mobile, true);
    expect_eq(KnownDevices.iPhone15Pro().viewport.is_mobile, true);
    expect_eq(KnownDevices.iPhone16Pro().viewport.is_mobile, true);
    expect_eq(KnownDevices.iPhone17Pro().viewport.is_mobile, true);
    expect_eq(KnownDevices.iPad().viewport.has_touch, true);
    expect_eq(KnownDevices.iPadPro().viewport.has_touch, true);
    expect_eq(KnownDevices.pixel5().viewport.is_mobile, true);

    // Negative cases
    expect_eq(findKnownDevice("") == null, true);
    expect_eq(findKnownDevice("NonExistent Phone 999") == null, true);
}

// ============================================================================
// Test 2: cap:web/keyboard — 110 Named Keys, O(1) ASCII & Shift Resolution
// ============================================================================

fn testKeyboardLayoutAndResolve()! {
    expect_eq(USKeyboardLayout.count(), 110);
    expect_eq(NAMED_KEYS.len, 110);
    expect_eq(WebUSKeyboardLayout.count(), 110);

    // Named keys
    const enter = USKeyboardLayout.get("Enter") ?? return error.MissingEnter;
    expect_eq(enter.key_code, 13);
    expect_eq(std.mem.eql(u8, enter.code, "Enter"), true);
    expect_eq(std.mem.eql(u8, enter.text, "\r"), true);

    const f12 = USKeyboardLayout.get("F12") ?? return error.MissingF12;
    expect_eq(f12.key_code, 123);
    expect_eq(std.mem.eql(u8, f12.key, "F12"), true);

    const shift_r = USKeyboardLayout.get("ShiftRight") ?? return error.MissingShiftRight;
    expect_eq(shift_r.key_code, 16);
    expect_eq(shift_r.location, 2);

    // O(1) ASCII fast-path
    const char_a = USKeyboardLayout.get("a") ?? return error.MissingCharA;
    expect_eq(char_a.key_code, 65);
    expect_eq(std.mem.eql(u8, char_a.code, "KeyA"), true);
    expect_eq(std.mem.eql(u8, char_a.text, "a"), true);

    const char_q = USKeyboardLayout.get("?") ?? return error.MissingQuestion;
    expect_eq(char_q.key_code, 191);
    expect_eq(std.mem.eql(u8, char_q.code, "Slash"), true);

    // Unknown / empty keys
    expect_eq(USKeyboardLayout.get("") == null, true);
    expect_eq(USKeyboardLayout.get("UnknownSuperKey") == null, true);

    // Shift modifier resolution
    const d1_plain = USKeyboardLayout.resolve("Digit1", false);
    expect_eq(std.mem.eql(u8, d1_plain.key, "1"), true);
    expect_eq(std.mem.eql(u8, d1_plain.text, "1"), true);

    const d1_shift = USKeyboardLayout.resolve("Digit1", true);
    expect_eq(std.mem.eql(u8, d1_shift.key, "!"), true);
    expect_eq(std.mem.eql(u8, d1_shift.text, "!"), true);

    const ka_shift = USKeyboardLayout.resolve("KeyA", true);
    expect_eq(std.mem.eql(u8, ka_shift.key, "A"), true);
    expect_eq(std.mem.eql(u8, ka_shift.text, "A"), true);

    const np0_shift = USKeyboardLayout.resolve("Numpad0", true);
    expect_eq(np0_shift.key_code, 96);
    expect_eq(std.mem.eql(u8, np0_shift.key, "0"), true);
    expect_eq(std.mem.eql(u8, np0_shift.text, "0"), true);

    // Fallback for custom key string
    const fallback = USKeyboardLayout.resolve("CustomKey", false);
    expect_eq(std.mem.eql(u8, fallback.key, "CustomKey"), true);
    expect_eq(fallback.text.len, 0);
}

// ============================================================================
// Test 3: cap:web/selector — 16-lane SIMD Pre-checks
// ============================================================================

fn testSelectorSimdPrechecks()! {
    // hasComplexSelectorSimd: short & >16-byte inputs
    expect_eq(hasComplexSelectorSimd(""), false);
    expect_eq(hasComplexSelectorSimd("button.primary-submit-action-btn"), false);
    expect_eq(hasComplexSelectorSimd("#header-navigation-container-main"), false);
    expect_eq(hasComplexSelectorSimd("div.long-container-wrapper > span"), true);
    expect_eq(hasComplexSelectorSimd("ul.very-long-menu-list li:first-child"), true);
    expect_eq(hasComplexSelectorSimd("input.form-control-field[type='email']"), true);
    expect_eq(hasComplexSelectorSimd("a:hover"), true);

    // hasCustomPrefixSimd
    expect_eq(hasCustomPrefixSimd(""), false);
    expect_eq(hasCustomPrefixSimd("div.card.active"), false);
    expect_eq(hasCustomPrefixSimd("ul.very-long-menu-list li.item-row"), false);
    expect_eq(hasCustomPrefixSimd("css=button.ok"), true);
    expect_eq(hasCustomPrefixSimd("xpath=//div[@id='app']"), true);
    expect_eq(hasCustomPrefixSimd("//section/h1"), true);
    expect_eq(hasCustomPrefixSimd("text=Sign In"), true);
    expect_eq(hasCustomPrefixSimd("role=button[name=\"Save\"s]"), true);
    expect_eq(hasCustomPrefixSimd("aria/Close dialog"), true);
    expect_eq(hasCustomPrefixSimd("pierce/button.confirm"), true);
    expect_eq(hasCustomPrefixSimd("testid=checkout-btn"), true);
    expect_eq(hasCustomPrefixSimd("my-app-shell >>> button.submit"), true);
    expect_eq(hasCustomPrefixSimd("div.modal >> text=\"Confirm\""), true);
    expect_eq(hasCustomPrefixSimd("div::-p-text(Hello)"), true);

    // indexOfByteSimd across <16, ==16, >16 boundaries
    const long_str = "0123456789abcdef[target]=1";
    const idx_br = indexOfByteSimd(long_str, '[') ?? return error.MissingBracket;
    expect_eq(idx_br, 16);
    const idx_eq = indexOfByteSimd(long_str, '=') ?? return error.MissingEq;
    expect_eq(idx_eq, 24);
    expect_eq(indexOfByteSimd(long_str, 'Z') == null, true);
}

// ============================================================================
// Test 4: cap:web/selector — Unified Extended Selector Parser
// ============================================================================

fn testExtSelectorParserAllPrefixes()! {
    // 1. Empty
    const p_empty = ExtSelectorParser.parse("   ");
    expect_eq(p_empty.count, 0);

    // 2. Pure CSS fast-path & explicit css=
    const p_css = ExtSelectorParser.parse("button.primary");
    expect_eq(p_css.count, 1);
    expect_eq(p_css.is_pure_css, true);
    expect_eq(p_css.segments[0].kind == ExtSelectorKind.Css, true);
    expect_eq(std.mem.eql(u8, p_css.segments[0].value, "button.primary"), true);

    const p_css_explicit = WebExtSelectorParser.parse("css=#submit-btn");
    expect_eq(p_css_explicit.count, 1);
    expect_eq(p_css_explicit.segments[0].kind == ExtSelectorKind.Css, true);
    expect_eq(std.mem.eql(u8, p_css_explicit.segments[0].value, "#submit-btn"), true);

    // 3. XPath (`xpath=` and auto `//`)
    const p_xp1 = ExtSelectorParser.parse("xpath=//button[@data-id='ok']");
    expect_eq(p_xp1.count, 1);
    expect_eq(p_xp1.is_pure_css, false);
    expect_eq(p_xp1.has_xpath, true);
    expect_eq(p_xp1.segments[0].kind == ExtSelectorKind.XPath, true);
    expect_eq(std.mem.eql(u8, p_xp1.segments[0].value, "//button[@data-id='ok']"), true);

    const p_xp2 = ExtSelectorParser.parse("//main/section[1]/h2");
    expect_eq(p_xp2.count, 1);
    expect_eq(p_xp2.has_xpath, true);
    expect_eq(p_xp2.segments[0].kind == ExtSelectorKind.XPath, true);
    expect_eq(std.mem.eql(u8, p_xp2.segments[0].value, "//main/section[1]/h2"), true);

    // 4. Text (fuzzy vs quoted exact)
    const p_txt_fuzzy = ExtSelectorParser.parse("text=Sign in");
    expect_eq(p_txt_fuzzy.count, 1);
    expect_eq(p_txt_fuzzy.segments[0].kind == ExtSelectorKind.Text, true);
    expect_eq(p_txt_fuzzy.segments[0].exact, false);
    expect_eq(std.mem.eql(u8, p_txt_fuzzy.segments[0].value, "Sign in"), true);

    const p_txt_exact = ExtSelectorParser.parse("text=\"Submit Order\"");
    expect_eq(p_txt_exact.count, 1);
    expect_eq(p_txt_exact.segments[0].kind == ExtSelectorKind.Text, true);
    expect_eq(p_txt_exact.segments[0].exact, true);
    expect_eq(std.mem.eql(u8, p_txt_exact.segments[0].value, "Submit Order"), true);

    // 5. Role, Aria, Pierce, TestId
    const p_role = ExtSelectorParser.parse("role=button[name=\"Save\"s]");
    expect_eq(p_role.has_role, true);
    expect_eq(p_role.segments[0].kind == ExtSelectorKind.Role, true);
    expect_eq(std.mem.eql(u8, p_role.segments[0].value, "button[name=\"Save\"s]"), true);

    const p_aria = ExtSelectorParser.parse("aria/Close modal");
    expect_eq(p_aria.has_aria, true);
    expect_eq(p_aria.segments[0].kind == ExtSelectorKind.Aria, true);
    expect_eq(std.mem.eql(u8, p_aria.segments[0].value, "Close modal"), true);

    const p_pierce = ExtSelectorParser.parse("pierce/.shadow-btn");
    expect_eq(p_pierce.has_pierce, true);
    expect_eq(p_pierce.segments[0].kind == ExtSelectorKind.Pierce, true);
    expect_eq(std.mem.eql(u8, p_pierce.segments[0].value, ".shadow-btn"), true);

    const p_tid = ExtSelectorParser.parse("testid=login-submit");
    expect_eq(p_tid.has_testid, true);
    expect_eq(p_tid.segments[0].kind == ExtSelectorKind.TestId, true);
    expect_eq(std.mem.eql(u8, p_tid.segments[0].value, "login-submit"), true);

    // 6. Deep Shadow DOM `>>>` & `>>>>` and Playwright `>>` chaining
    const p_deep = ExtSelectorParser.parse("my-app >>> button.ok");
    expect_eq(p_deep.has_pierce, true);
    expect_eq(p_deep.count, 3);
    expect_eq(p_deep.segments[0].kind == ExtSelectorKind.Css, true);
    expect_eq(std.mem.eql(u8, p_deep.segments[0].value, "my-app"), true);
    expect_eq(p_deep.segments[1].kind == ExtSelectorKind.Pierce, true);
    expect_eq(p_deep.segments[1].combinator == ExtSelectorCombinator.Descendent, true);
    expect_eq(p_deep.segments[2].kind == ExtSelectorKind.Css, true);
    expect_eq(std.mem.eql(u8, p_deep.segments[2].value, "button.ok"), true);

    const p_chain = ExtSelectorParser.parse("div.dialog >> testid=confirm-btn");
    expect_eq(p_chain.count, 2);
    expect_eq(p_chain.has_testid, true);
    expect_eq(p_chain.segments[0].kind == ExtSelectorKind.Css, true);
    expect_eq(p_chain.segments[1].kind == ExtSelectorKind.TestId, true);
    expect_eq(p_chain.segments[1].combinator == ExtSelectorCombinator.Chain, true);

    // 7. Puppeteer ::-p-text(...)
    const p_pseudo = ExtSelectorParser.parse("div.card ::-p-text(\"Hello World\")");
    expect_eq(p_pseudo.count, 2);
    expect_eq(p_pseudo.segments[0].kind == ExtSelectorKind.Css, true);
    expect_eq(p_pseudo.segments[1].kind == ExtSelectorKind.Text, true);
    expect_eq(std.mem.eql(u8, p_pseudo.segments[1].value, "Hello World"), true);
}

// ============================================================================
// Test 5: cap:web/selector — ExtSelectorCompiler & Safe JS Escaping
// ============================================================================

fn testExtSelectorCompilerAndSafeEscaping()! {
    let sel_buf: [256]u8 = undefined;
    let js_buf: [2048]u8 = undefined;

    // 1. Helper builders: role, text, testid, chain
    const role_s = ExtSelectorCompiler.buildRole("button", ExtRoleOptions{
        name: "Submit",
        exact: true,
        disabled: false,
    }, &sel_buf)?;
    expect_eq(std.mem.eql(u8, role_s, "role=button[name=\"Submit\"s][disabled=false]"), true);

    let tid_buf: [128]u8 = undefined;
    const tid_s = ExtSelectorCompiler.buildTestId("pay-now", &tid_buf)?;
    expect_eq(std.mem.eql(u8, tid_s, "testid=pay-now"), true);

    let chain_buf: [256]u8 = undefined;
    const chained = ExtSelectorCompiler.chain("section.checkout", tid_s, &chain_buf)?;
    expect_eq(std.mem.eql(u8, chained, "section.checkout >> testid=pay-now"), true);

    // 2. toJsQuery for testid=, xpath=, text=, aria/, pierce/, >>>
    const js_tid = WebExtSelectorCompiler.toJsQuery("testid=user-avatar", "return !!el;", &js_buf)?;
    expect_eq(std.mem.indexOf(u8, js_tid, "[data-testid=\"user-avatar\"]") != null, true);
    expect_eq(std.mem.indexOf(u8, js_tid, "return !!el;") != null, true);

    const js_xp = ExtSelectorCompiler.toJsQuery("//button[@title='O\\'Brien']", "return el;", &js_buf)?;
    expect_eq(std.mem.indexOf(u8, js_xp, "document.evaluate(") != null, true);
    // Ensure single quote and backslash are safely escaped
    expect_eq(std.mem.indexOf(u8, js_xp, "\\'") != null, true);
    expect_eq(std.mem.indexOf(u8, js_xp, "\\\\") != null, true);

    const js_txt = ExtSelectorCompiler.toJsQuery("text=\"It's done\"", "return el;", &js_buf)?;
    expect_eq(std.mem.indexOf(u8, js_txt, "=== 'It\\'s done'") != null, true);

    const js_aria = ExtSelectorCompiler.toJsQuery("aria/Close \"dialog\"", "return el;", &js_buf)?;
    expect_eq(std.mem.indexOf(u8, js_aria, "[aria-label=\"Close \\\"dialog\\\"\"]") != null, true);

    const js_pierce = ExtSelectorCompiler.toJsQuery("pierce/button.inner", "return el;", &js_buf)?;
    expect_eq(std.mem.indexOf(u8, js_pierce, "shadowRoot") != null, true);

    const js_deep = ExtSelectorCompiler.toJsQuery("my-widget >>> span.badge", "return el;", &js_buf)?;
    expect_eq(std.mem.indexOf(u8, js_deep, "document.querySelector('my-widget')") != null, true);
    expect_eq(std.mem.indexOf(u8, js_deep, "shadowRoot") != null, true);
    expect_eq(std.mem.indexOf(u8, js_deep, "span.badge") != null, true);

    // 3. Error handling: empty selector & buffer too small
    expect_eq(checkEmptySelectorError(&js_buf), true);
    let tiny_buf: [8]u8 = undefined;
    expect_eq(checkBufferTooSmallError(&tiny_buf), true);
}

fn checkEmptySelectorError(buf: []u8): bool {
    const out = ExtSelectorCompiler.toJsQuery("  ", "return el;", buf) catch |e| {
        return e == ExtSelectorError.EmptySelector;
    };
    * = out;
    return false;
}

fn checkBufferTooSmallError(buf: []u8): bool {
    const out = ExtSelectorCompiler.toJsQuery("css=div.box", "return el;", buf) catch |e| {
        return e == ExtSelectorError.BufferTooSmall;
    };
    * = out;
    return false;
}

// ============================================================================
// Test Entrypoints
// ============================================================================

test("web_browser_utils: cap:web/devices 155 profiles, lookup & shortcuts", testDevicesProfilesAndLookup);
test("web_browser_utils: cap:web/keyboard 110 named keys, ASCII fast-path & Shift resolve", testKeyboardLayoutAndResolve);
test("web_browser_utils: cap:web/selector 16-lane SIMD pre-checks", testSelectorSimdPrechecks);
test("web_browser_utils: cap:web/selector unified extended selector parser", testExtSelectorParserAllPrefixes);
test("web_browser_utils: cap:web/selector JS query compiler & safe escaping", testExtSelectorCompilerAndSafeEscaping);
