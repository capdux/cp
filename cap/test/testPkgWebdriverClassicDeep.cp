// Comprehensive unit tests for @cap/webdriver-classic (W3C WebDriver Classic protocol engine).

import { test, expect_eq } from "cap:test";
import {
    // Errors & Wire Responses
    ClassicErrorCode,
    DevToolsErrorKind,
    ClassicError,
    WireJsonBuf,
    classicErrorAsStr,
    classicErrorHttpStatus,
    classicErrorFromStr,
    classicErrorFromDevToolsKind,
    formatErrorResponse,
    formatStatusResponse,
    formatDeleteSessionResponse,
    formatNewSessionResponse,
    // Core Types & Session Registry
    CLASSIC_ELEMENT_REFERENCE_KEY,
    CLASSIC_SHADOW_ROOT_REFERENCE_KEY,
    CLASSIC_FRAME_REFERENCE_KEY,
    CLASSIC_WINDOW_REFERENCE_KEY,
    CLASSIC_HEADLESS_SCREEN_WIDTH,
    CLASSIC_HEADLESS_SCREEN_HEIGHT,
    CLASSIC_HEADLESS_AVAILABLE_HEIGHT,
    MAX_SAFE_INTEGER,
    ClassicTimeouts,
    ClassicPageLoadStrategy,
    ClassicPromptHandler,
    ClassicUnhandledPromptBehavior,
    ClassicWindowRect,
    ClassicWindowRectUpdate,
    ClassicWindowState,
    ClassicCookie,
    ClassicSessionRegistry,
    classicWindowRectForState,
    validateCookie,
    cdpNodeIdFromClassicElementId,
    cdpNodeIdFromClassicShadowRootId,
    classicElementId,
    classicShadowRootId,
    validateLocatorStrategy,
    // REST Router
    HttpMethod,
    ClassicEndpoint,
    ClassicRouteMatch,
    matchClassicRoute,
    matchClassicRouteStr,
    // Capabilities Negotiation
    CLASSIC_BROWSER_NAME,
    ClassicProxyConfig,
    ClassicCapabilitySet,
    ClassicCapabilitiesRequest,
    CapabilityNegotiationResult,
    validateProxyConfig,
    negotiateCapabilities,
    negotiateCapabilitiesWithTarget,
    // Keyboard & Actions State Machine
    CLASSIC_MODIFIER_ALT,
    CLASSIC_MODIFIER_CONTROL,
    CLASSIC_MODIFIER_META,
    CLASSIC_MODIFIER_SHIFT,
    ClassicWebDriverKey,
    parseSingleWebDriverKey,
    ClassicViewportBounds,
    ClassicElementOriginMap,
    ClassicInputSourceKind,
    ClassicPointerType,
    ClassicActionOriginKind,
    ClassicActionStep,
    ClassicActionSourceSpec,
    ClassicInputEventKind,
    ClassicActionTick,
    ClassicPerformActionsResult,
    ClassicActionState,
    pointerButtonMask,
    performActionsTicks,
    releaseActionsCommands,
    elementSendKeysInputEvents,
} from "../../packages/webdriver-classic/src/index.cp";

fn eqStr(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn main() {
    test("1. W3C REST Router — Core session, navigation, timeouts, document & script routes", () => {
        const r_status = matchClassicRouteStr("GET", "/status");
        expect_eq(r_status.ok, true);
        expect_eq(r_status.endpoint == ClassicEndpoint.Status, true);

        const r_new = matchClassicRouteStr("POST", "/session");
        expect_eq(r_new.ok, true);
        expect_eq(r_new.endpoint == ClassicEndpoint.NewSession, true);

        const r_del = matchClassicRouteStr("DELETE", "/session/sess-42");
        expect_eq(r_del.ok, true);
        expect_eq(r_del.endpoint == ClassicEndpoint.DeleteSession, true);
        expect_eq(eqStr(r_del.session_id, "sess-42"), true);

        const r_get_to = matchClassicRouteStr("GET", "/session/s1/timeouts");
        expect_eq(r_get_to.ok, true);
        expect_eq(r_get_to.endpoint == ClassicEndpoint.GetTimeouts, true);

        const r_set_to = matchClassicRouteStr("POST", "/session/s1/timeouts");
        expect_eq(r_set_to.ok, true);
        expect_eq(r_set_to.endpoint == ClassicEndpoint.SetTimeouts, true);

        const r_nav = matchClassicRouteStr("POST", "/session/s1/url");
        expect_eq(r_nav.ok, true);
        expect_eq(r_nav.endpoint == ClassicEndpoint.NavigateTo, true);

        const r_url = matchClassicRouteStr("GET", "/session/s1/url?foo=bar");
        expect_eq(r_url.ok, true);
        expect_eq(r_url.endpoint == ClassicEndpoint.GetCurrentUrl, true);
        expect_eq(eqStr(r_url.session_id, "s1"), true);

        expect_eq(matchClassicRouteStr("GET", "/session/s1/title").endpoint == ClassicEndpoint.GetTitle, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/back").endpoint == ClassicEndpoint.Back, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/forward").endpoint == ClassicEndpoint.Forward, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/refresh").endpoint == ClassicEndpoint.Refresh, true);
        expect_eq(matchClassicRouteStr("GET", "/session/s1/source").endpoint == ClassicEndpoint.GetPageSource, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/execute/sync").endpoint == ClassicEndpoint.ExecuteScript, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/execute/async").endpoint == ClassicEndpoint.ExecuteAsyncScript, true);
        expect_eq(matchClassicRouteStr("GET", "/session/s1/screenshot").endpoint == ClassicEndpoint.TakeScreenshot, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/print").endpoint == ClassicEndpoint.PrintPage, true);
    });

    test("2. W3C REST Router — Window, frame, element, shadow, cookie, actions, alert & error distinction", () => {
        // Window & Frame
        expect_eq(matchClassicRouteStr("GET", "/session/s1/window").endpoint == ClassicEndpoint.GetWindowHandle, true);
        expect_eq(matchClassicRouteStr("DELETE", "/session/s1/window").endpoint == ClassicEndpoint.CloseWindow, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/window").endpoint == ClassicEndpoint.SwitchToWindow, true);
        expect_eq(matchClassicRouteStr("GET", "/session/s1/window/handles").endpoint == ClassicEndpoint.GetWindowHandles, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/window/new").endpoint == ClassicEndpoint.NewWindow, true);
        expect_eq(matchClassicRouteStr("GET", "/session/s1/window/rect").endpoint == ClassicEndpoint.GetWindowRect, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/window/rect").endpoint == ClassicEndpoint.SetWindowRect, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/window/maximize").endpoint == ClassicEndpoint.MaximizeWindow, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/window/minimize").endpoint == ClassicEndpoint.MinimizeWindow, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/window/fullscreen").endpoint == ClassicEndpoint.FullscreenWindow, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/frame").endpoint == ClassicEndpoint.SwitchToFrame, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/frame/parent").endpoint == ClassicEndpoint.SwitchToParentFrame, true);

        // Element & Shadow parameter extraction
        expect_eq(matchClassicRouteStr("POST", "/session/s1/element").endpoint == ClassicEndpoint.FindElement, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/elements").endpoint == ClassicEndpoint.FindElements, true);
        expect_eq(matchClassicRouteStr("GET", "/session/s1/element/active").endpoint == ClassicEndpoint.GetActiveElement, true);

        const r_click = matchClassicRouteStr("POST", "/session/s1/element/moli-node-7/click");
        expect_eq(r_click.ok, true);
        expect_eq(r_click.endpoint == ClassicEndpoint.ElementClick, true);
        expect_eq(eqStr(r_click.element_id, "moli-node-7"), true);

        const r_attr = matchClassicRouteStr("GET", "/session/s1/element/moli-node-9/attribute/href");
        expect_eq(r_attr.ok, true);
        expect_eq(r_attr.endpoint == ClassicEndpoint.GetElementAttribute, true);
        expect_eq(eqStr(r_attr.element_id, "moli-node-9"), true);
        expect_eq(eqStr(r_attr.name, "href"), true);

        const r_css = matchClassicRouteStr("GET", "/session/s1/element/moli-node-9/css/background-color");
        expect_eq(r_css.ok, true);
        expect_eq(r_css.endpoint == ClassicEndpoint.GetElementCssValue, true);
        expect_eq(eqStr(r_css.name, "background-color"), true);

        const r_shadow = matchClassicRouteStr("POST", "/session/s1/shadow/moli-shadow-3/elements");
        expect_eq(r_shadow.ok, true);
        expect_eq(r_shadow.endpoint == ClassicEndpoint.FindElementsFromShadowRoot, true);
        expect_eq(eqStr(r_shadow.shadow_id, "moli-shadow-3"), true);

        // Cookies, Actions & Alerts
        const r_cookie = matchClassicRouteStr("GET", "/session/s1/cookie/session_token");
        expect_eq(r_cookie.ok, true);
        expect_eq(r_cookie.endpoint == ClassicEndpoint.GetNamedCookie, true);
        expect_eq(eqStr(r_cookie.name, "session_token"), true);

        expect_eq(matchClassicRouteStr("DELETE", "/session/s1/cookie").endpoint == ClassicEndpoint.DeleteAllCookies, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/actions").endpoint == ClassicEndpoint.PerformActions, true);
        expect_eq(matchClassicRouteStr("DELETE", "/session/s1/actions").endpoint == ClassicEndpoint.ReleaseActions, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/alert/accept").endpoint == ClassicEndpoint.AcceptAlert, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/alert/dismiss").endpoint == ClassicEndpoint.DismissAlert, true);
        expect_eq(matchClassicRouteStr("GET", "/session/s1/alert/text").endpoint == ClassicEndpoint.GetAlertText, true);
        expect_eq(matchClassicRouteStr("POST", "/session/s1/alert/text").endpoint == ClassicEndpoint.SendAlertText, true);

        // 404 UnknownCommand vs 405 UnknownMethod
        const r_404 = matchClassicRouteStr("GET", "/session/s1/nonexistent");
        expect_eq(r_404.ok, false);
        expect_eq(r_404.err.code == ClassicErrorCode.UnknownCommand, true);
        expect_eq(r_404.err.httpStatus(), 404);

        const r_405 = matchClassicRoute(HttpMethod.Delete, "/status");
        expect_eq(r_405.ok, false);
        expect_eq(r_405.err.code == ClassicErrorCode.UnknownMethod, true);
        expect_eq(r_405.err.httpStatus(), 405);
    });

    test("3. Capabilities Negotiation — alwaysMatch + firstMatch merge, conflict & validation", () => {
        // Case A: Successful merge of alwaysMatch + second firstMatch candidate
        let req = ClassicCapabilitiesRequest.init();
        req.always_match.has_accept_insecure_certs = true;
        req.always_match.accept_insecure_certs = true;
        req.always_match.has_page_load_strategy = true;
        req.always_match.page_load_strategy_str = "eager";

        let c1 = ClassicCapabilitySet.empty();
        c1.has_browser_name = true;
        c1.browser_name = "firefox";
        * = req.addFirstMatch(c1);

        let c2 = ClassicCapabilitySet.empty();
        c2.has_browser_name = true;
        c2.browser_name = CLASSIC_BROWSER_NAME;
        c2.has_timeouts = true;
        c2.timeouts = ClassicTimeouts{
            has_script: true,
            script: 5000,
            has_page_load: true,
            page_load: 15000,
            has_implicit: true,
            implicit: 200,
        };
        * = req.addFirstMatch(c2);

        const res = negotiateCapabilities(req);
        expect_eq(res.ok, true);
        expect_eq(eqStr(res.matched.browser_name, "moli"), true);
        expect_eq(res.matched.accept_insecure_certs, true);
        expect_eq(res.matched.page_load_strategy == ClassicPageLoadStrategy.Eager, true);
        expect_eq(res.matched.timeouts.script, 5000);
        expect_eq(res.matched.timeouts.implicit, 200);

        // Case B: Conflict between alwaysMatch and firstMatch -> InvalidArgument
        let conflict_req = ClassicCapabilitiesRequest.init();
        conflict_req.always_match.has_page_load_strategy = true;
        conflict_req.always_match.page_load_strategy_str = "normal";
        let cf = ClassicCapabilitySet.empty();
        cf.has_page_load_strategy = true;
        cf.page_load_strategy_str = "none";
        * = conflict_req.addFirstMatch(cf);
        const cf_res = negotiateCapabilities(conflict_req);
        expect_eq(cf_res.ok, false);
        expect_eq(cf_res.err.code == ClassicErrorCode.InvalidArgument, true);

        // Case C: Explicit empty firstMatch -> InvalidArgument
        let empty_fm = ClassicCapabilitiesRequest.init();
        empty_fm.has_first_match = true;
        empty_fm.first_match_len = 0;
        const empty_res = negotiateCapabilities(empty_fm);
        expect_eq(empty_res.ok, false);
        expect_eq(empty_res.err.code == ClassicErrorCode.InvalidArgument, true);

        // Case D: No matching browserName -> SessionNotCreated (HTTP 500)
        let nomatch = ClassicCapabilitiesRequest.init();
        nomatch.always_match.has_browser_name = true;
        nomatch.always_match.browser_name = "safari";
        const nm_res = negotiateCapabilitiesWithTarget(nomatch, "moli", "linux");
        expect_eq(nm_res.ok, false);
        expect_eq(nm_res.err.code == ClassicErrorCode.SessionNotCreated, true);
        expect_eq(nm_res.err.httpStatus(), 500);

        // Case E: Proxy validation (PAC without URL, manual with invalid socksVersion, valid manual)
        const bad_pac = ClassicProxyConfig{ proxy_type: "pac" };
        expect_eq(validateProxyConfig(bad_pac) != null, true);
        const bad_socks = ClassicProxyConfig{
            proxy_type: "manual",
            socks_proxy: "127.0.0.1:1080",
            has_socks_version: true,
            socks_version: 300,
        };
        expect_eq(validateProxyConfig(bad_socks) != null, true);
        const good_manual = ClassicProxyConfig{
            proxy_type: "manual",
            http_proxy: "127.0.0.1:8080",
            socks_proxy: "127.0.0.1:1080",
            has_socks_version: true,
            socks_version: 5,
        };
        expect_eq(validateProxyConfig(good_manual) == null, true);

        // Case F: Invalid pageLoadStrategy & invalid timeout safe integer
        let bad_pls = ClassicCapabilitiesRequest.init();
        bad_pls.always_match.has_page_load_strategy = true;
        bad_pls.always_match.page_load_strategy_str = "instant";
        expect_eq(negotiateCapabilities(bad_pls).err.code == ClassicErrorCode.InvalidArgument, true);

        let bad_to = ClassicCapabilitiesRequest.init();
        bad_to.always_match.has_timeouts = true;
        bad_to.always_match.timeouts = ClassicTimeouts{
            has_script: true,
            script: MAX_SAFE_INTEGER + 1,
            has_page_load: true,
            page_load: 1000,
            has_implicit: true,
            implicit: 0,
        };
        expect_eq(negotiateCapabilities(bad_to).err.code == ClassicErrorCode.InvalidArgument, true);
    });

    test("4. W3C Actions State Machine — Multi-source tick sync, key shift, pointer origin & releaseActions", () => {
        let state = ClassicActionState.init();
        let origins = ClassicElementOriginMap.init();
        * = origins.set("moli-node-10", 100.0, 200.0);
        const viewport = ClassicViewportBounds{ width: 1280.0, height: 720.0 };

        // Source 1: Keyboard (ShiftLeft down -> 'a' down -> 'a' up, leaving ShiftLeft held for releaseActions)
        let key_src = ClassicActionSourceSpec.init("kbd1", ClassicInputSourceKind.Key, ClassicPointerType.Mouse);
        * = key_src.push(ClassicActionStep.keyDown("\u{E008}")); // ShiftLeft
        * = key_src.push(ClassicActionStep.keyDown("a"));
        * = key_src.push(ClassicActionStep.keyUp("a"));

        // Source 2: Mouse (move to element origin + (10, 20) with 50ms duration -> pointerDown left -> relative move)
        let mouse_src = ClassicActionSourceSpec.init("mouse1", ClassicInputSourceKind.Pointer, ClassicPointerType.Mouse);
        * = mouse_src.push(ClassicActionStep.pointerMoveElement("moli-node-10", 10.0, 20.0, 50));
        * = mouse_src.push(ClassicActionStep.pointerDown(0));
        * = mouse_src.push(ClassicActionStep.pointerMove(ClassicActionOriginKind.Pointer, 5.0, -5.0, 25));

        // Source 3: Wheel (pause 100ms -> scroll at viewport (300, 400))
        let wheel_src = ClassicActionSourceSpec.init("wheel1", ClassicInputSourceKind.Wheel, ClassicPointerType.Mouse);
        * = wheel_src.push(ClassicActionStep.pause(100));
        * = wheel_src.push(ClassicActionStep.scroll(ClassicActionOriginKind.Viewport, 300.0, 400.0, 0.0, 120.0, 30));

        // Source 4: None (pause 10ms)
        let none_src = ClassicActionSourceSpec.init("none1", ClassicInputSourceKind.None, ClassicPointerType.Mouse);
        * = none_src.push(ClassicActionStep.pause(10));

        let sources: [4]ClassicActionSourceSpec = [key_src, mouse_src, wheel_src, none_src];
        const res = performActionsTicks(sources[0..4], origins, viewport, &state);
        expect_eq(res.ok, true);
        expect_eq(res.tick_count, 3);

        // Tick 0: max duration = max(0, 50, 100, 10) = 100ms; events: ShiftLeft KeyDown + MouseMove(110, 220)
        expect_eq(res.ticks[0].duration_ms, 100);
        expect_eq(res.ticks[0].len, 2);
        expect_eq(res.ticks[0].events[0].kind == ClassicInputEventKind.KeyDown, true);
        expect_eq(eqStr(res.ticks[0].events[0].key, "Shift"), true);
        expect_eq(eqStr(res.ticks[0].events[0].code, "ShiftLeft"), true);
        expect_eq(res.ticks[0].events[0].location, 1);
        expect_eq(res.ticks[0].events[0].modifiers, CLASSIC_MODIFIER_SHIFT);
        expect_eq(res.ticks[0].events[1].kind == ClassicInputEventKind.MouseMove, true);
        expect_eq(res.ticks[0].events[1].x == 110.0, true);
        expect_eq(res.ticks[0].events[1].y == 220.0, true);

        // Tick 1: duration = 30ms; events: 'A' KeyDown (shifted!), MouseDown(button=0, buttons=1), Wheel(deltaY=120)
        expect_eq(res.ticks[1].duration_ms, 30);
        expect_eq(res.ticks[1].len, 3);
        expect_eq(eqStr(res.ticks[1].events[0].key, "A"), true);
        expect_eq(eqStr(res.ticks[1].events[0].text, "A"), true);
        expect_eq(res.ticks[1].events[1].kind == ClassicInputEventKind.MouseDown, true);
        expect_eq(res.ticks[1].events[1].buttons, pointerButtonMask(0));
        expect_eq(res.ticks[1].events[1].click_count, 1);
        expect_eq(res.ticks[1].events[2].kind == ClassicInputEventKind.Wheel, true);
        expect_eq(res.ticks[1].events[2].delta_y == 120.0, true);

        // Tick 2: 'A' KeyUp + relative MouseMove to (115, 215) with buttons=1
        expect_eq(res.ticks[2].duration_ms, 25);
        expect_eq(res.ticks[2].len, 2);
        expect_eq(res.ticks[2].events[0].kind == ClassicInputEventKind.KeyUp, true);
        expect_eq(res.ticks[2].events[1].x == 115.0, true);
        expect_eq(res.ticks[2].events[1].y == 215.0, true);
        expect_eq(res.ticks[2].events[1].buttons, 1);

        // Verify persisted state before releaseActions
        expect_eq(state.pointerButtons("mouse1").?, 1);
        expect_eq(state.keyModifiers("kbd1").?, CLASSIC_MODIFIER_SHIFT);

        // releaseActions must release in REVERSE order: MouseUp(0) first, then Shift KeyUp! ('a' was already released)
        const rel = releaseActionsCommands(&state);
        expect_eq(rel.len, 2);
        expect_eq(rel.events[0].kind == ClassicInputEventKind.MouseUp, true);
        expect_eq(rel.events[0].button, 0);
        expect_eq(rel.events[1].kind == ClassicInputEventKind.KeyUp, true);
        expect_eq(eqStr(rel.events[1].key, "Shift"), true);
        expect_eq(rel.events[1].modifiers, 0);
        expect_eq(state.cancelCount(), 0);
    });

    test("5. W3C Actions — Multi-touch coalescing, viewport bounds, error rollback & sendKeys Null", () => {
        let state = ClassicActionState.init();
        const origins = ClassicElementOriginMap.init();
        const viewport = ClassicViewportBounds{ width: 400.0, height: 300.0 };

        // Multi-touch: two fingers start on same tick -> coalesced into 1 TouchStart event with 2 touch points
        let f1 = ClassicActionSourceSpec.init("finger1", ClassicInputSourceKind.Pointer, ClassicPointerType.Touch);
        * = f1.push(ClassicActionStep.pointerMove(ClassicActionOriginKind.Viewport, 50.0, 60.0, 0));
        * = f1.push(ClassicActionStep.pointerDown(0));

        let f2 = ClassicActionSourceSpec.init("finger2", ClassicInputSourceKind.Pointer, ClassicPointerType.Touch);
        * = f2.push(ClassicActionStep.pointerMove(ClassicActionOriginKind.Viewport, 150.0, 160.0, 0));
        * = f2.push(ClassicActionStep.pointerDown(0));

        let t_sources: [2]ClassicActionSourceSpec = [f1, f2];
        const t_res = performActionsTicks(t_sources[0..2], origins, viewport, &state);
        expect_eq(t_res.ok, true);
        expect_eq(t_res.tick_count, 2);
        expect_eq(t_res.ticks[0].len, 0); // Touch move while not pressed emits no event
        expect_eq(t_res.ticks[1].len, 1); // Two TouchStart events coalesced!
        expect_eq(t_res.ticks[1].events[0].kind == ClassicInputEventKind.TouchStart, true);
        expect_eq(t_res.ticks[1].events[0].touch_points_len, 2);
        expect_eq(t_res.ticks[1].events[0].touch_points[0].id, 0);
        expect_eq(t_res.ticks[1].events[0].touch_points[1].id, 1);

        // Out-of-bounds pointerMove -> MoveTargetOutOfBounds (state must remain intact)
        let oob = ClassicActionSourceSpec.init("mouse_oob", ClassicInputSourceKind.Pointer, ClassicPointerType.Mouse);
        * = oob.push(ClassicActionStep.pointerMove(ClassicActionOriginKind.Viewport, 500.0, 10.0, 0));
        let oob_arr: [1]ClassicActionSourceSpec = [oob];
        const oob_res = performActionsTicks(oob_arr[0..1], origins, viewport, &state);
        expect_eq(oob_res.ok, false);
        expect_eq(oob_res.err.code == ClassicErrorCode.MoveTargetOutOfBounds, true);

        // Cross-type conflict: reusing "finger1" as Key source -> InvalidArgument
        let bad_reuse = ClassicActionSourceSpec.init("finger1", ClassicInputSourceKind.Key, ClassicPointerType.Mouse);
        * = bad_reuse.push(ClassicActionStep.pause(0));
        let bad_arr: [1]ClassicActionSourceSpec = [bad_reuse];
        const bad_res = performActionsTicks(bad_arr[0..1], origins, viewport, &state);
        expect_eq(bad_res.ok, false);
        expect_eq(bad_res.err.code == ClassicErrorCode.InvalidArgument, true);

        // Release both active touches -> coalesced into 1 TouchEnd with 2 points in reverse order
        const rel_t = releaseActionsCommands(&state);
        expect_eq(rel_t.len, 1);
        expect_eq(rel_t.events[0].kind == ClassicInputEventKind.TouchEnd, true);
        expect_eq(rel_t.events[0].touch_points_len, 2);

        // Element Send Keys: Shift + 'a' + Null(U+E000) + 'b'
        const sk = elementSendKeysInputEvents("\u{E008}a\u{E000}b");
        // Shift down, A down, A up, Shift up (from U+E000), b down, b up => 6 events
        expect_eq(sk.len, 6);
        expect_eq(eqStr(sk.events[1].text, "A"), true);
        expect_eq(sk.events[3].kind == ClassicInputEventKind.KeyUp, true);
        expect_eq(eqStr(sk.events[3].key, "Shift"), true);
        expect_eq(eqStr(sk.events[4].text, "b"), true);
        expect_eq(sk.events[4].modifiers, 0);

        // Key location rules (Right Shift = 2, Numpad0 = 3, NumpadEnter E007 = 1)
        const rshift = parseSingleWebDriverKey("\u{E050}").?;
        expect_eq(rshift.location, 2);
        const num0 = parseSingleWebDriverKey("\u{E01A}").?;
        expect_eq(num0.location, 3);
        const legacy_enter = parseSingleWebDriverKey("\u{E007}").?;
        expect_eq(legacy_enter.location, 1);
        expect_eq(eqStr(legacy_enter.code, "NumpadEnter"), true);
    });

    test("6. Standard Error Table, Wire Codecs, Session Registry & Element/Shadow ID Codec", () => {
        // Error strings & HTTP statuses
        expect_eq(eqStr(classicErrorAsStr(ClassicErrorCode.InvalidSessionId), "invalid session id"), true);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.InvalidSessionId), 404);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.NoSuchElement), 404);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.StaleElementReference), 404);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.ElementNotInteractable), 400);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.InvalidArgument), 400);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.JavascriptError), 500);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.Timeout), 500);
        expect_eq(classicErrorHttpStatus(ClassicErrorCode.UnknownMethod), 405);

        expect_eq(classicErrorFromStr("stale element reference").? == ClassicErrorCode.StaleElementReference, true);
        expect_eq(classicErrorFromStr("unknown-bogus") == null, true);
        expect_eq(classicErrorFromDevToolsKind(DevToolsErrorKind.NoSuchNode) == ClassicErrorCode.StaleElementReference, true);
        expect_eq(classicErrorFromDevToolsKind(DevToolsErrorKind.NoSuchTarget) == ClassicErrorCode.NoSuchWindow, true);

        // Wire JSON envelopes
        const err_json = formatErrorResponse(ClassicError.init(ClassicErrorCode.NoSuchElement, "missing"));
        expect_eq(eqStr(err_json.slice(), "{\"value\":{\"error\":\"no such element\",\"message\":\"missing\",\"stacktrace\":\"\"}}"), true);

        const st_json = formatStatusResponse(true, "ready");
        expect_eq(eqStr(st_json.slice(), "{\"value\":{\"ready\":true,\"message\":\"ready\"}}"), true);

        const del_json = formatDeleteSessionResponse();
        expect_eq(eqStr(del_json.slice(), "{\"value\":null}"), true);

        const ns_json = formatNewSessionResponse("sid-1", "{\"browserName\":\"moli\"}");
        expect_eq(eqStr(ns_json.slice(), "{\"value\":{\"sessionId\":\"sid-1\",\"capabilities\":{\"browserName\":\"moli\"}}}"), true);

        // Session Registry
        let reg = ClassicSessionRegistry.init();
        expect_eq(reg.createSession("sid-1", ClassicPageLoadStrategy.Eager, ClassicUnhandledPromptBehavior.defaults(), ClassicTimeouts.defaults()), true);
        expect_eq(reg.sessionCount(), 1);
        expect_eq(reg.setCurrentTargetId("sid-1", "target-A"), true);
        expect_eq(eqStr(reg.currentTargetId("sid-1").?, "target-A"), true);
        expect_eq(reg.setCurrentFrameId("sid-1", "frame-1"), true);
        expect_eq(eqStr(reg.currentFrameId("sid-1").?, "frame-1"), true);
        expect_eq(reg.releaseSession("sid-1"), true);
        expect_eq(reg.sessionCount(), 0);

        // Element & Shadow ID codec + Reference Keys + Window State + Cookie + Locator
        expect_eq(eqStr(CLASSIC_ELEMENT_REFERENCE_KEY, "element-6066-11e4-a52e-4f735466cecf"), true);
        expect_eq(eqStr(CLASSIC_SHADOW_ROOT_REFERENCE_KEY, "shadow-6066-11e4-a52e-4f735466cecf"), true);
        expect_eq(eqStr(CLASSIC_FRAME_REFERENCE_KEY, "frame-075b-4da1-b6ba-e579c2d3230a"), true);
        expect_eq(eqStr(CLASSIC_WINDOW_REFERENCE_KEY, "window-fcc6-11e5-b4f8-330a88ab9d7f"), true);

        expect_eq(eqStr(classicElementId(42).slice(), "moli-node-42"), true);
        expect_eq(cdpNodeIdFromClassicElementId("moli-node-42").?, 42);
        expect_eq(cdpNodeIdFromClassicElementId("moli-node-42-element-99").?, 42);
        expect_eq(cdpNodeIdFromClassicElementId("bad-id") == null, true);

        expect_eq(eqStr(classicShadowRootId(7).slice(), "moli-shadow-7"), true);
        expect_eq(cdpNodeIdFromClassicShadowRootId("moli-shadow-7-shadow-3").?, 7);

        const max_rect = classicWindowRectForState(ClassicWindowRect{}, ClassicWindowState.Maximized);
        expect_eq(max_rect.width, CLASSIC_HEADLESS_SCREEN_WIDTH);
        expect_eq(max_rect.height, CLASSIC_HEADLESS_AVAILABLE_HEIGHT);
        const fs_rect = classicWindowRectForState(ClassicWindowRect{}, ClassicWindowState.Fullscreen);
        expect_eq(fs_rect.height, CLASSIC_HEADLESS_SCREEN_HEIGHT);

        expect_eq(validateCookie(ClassicCookie{ name: "sid", value: "abc", same_site: "Lax" }) == null, true);
        expect_eq(validateCookie(ClassicCookie{ name: "sid", value: "abc", same_site: "Invalid" }) != null, true);
        expect_eq(validateLocatorStrategy("css selector", ".btn") == null, true);
        expect_eq(validateLocatorStrategy("class name", "a b").?.code == ClassicErrorCode.InvalidSelector, true);
        expect_eq(validateLocatorStrategy("unknown", "x").?.code == ClassicErrorCode.InvalidArgument, true);
    });
}
