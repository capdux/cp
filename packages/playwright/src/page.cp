// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/page.ts | Synced: 2026-11-28
// ============================================================================
// packages/playwright/src/page.cp — Playwright Page Abstraction
// Wraps a CDP target session via cap:cdp Domains (Page, Runtime, DOM, Input,
// Network, Emulation, Accessibility) with full DOM, emulation & wait APIs.
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { readFileSync, exists } from "cap:fs";
import {
    CdpEndpoint,
    CdpConnectionState,
    CdpFrameScanner,
    CdpEvent,
    PageDomain,
    PageNavigateParams,
    PageCaptureScreenshotParams,
    PagePrintToPdfParams,
    RuntimeDomain,
    RuntimeEvaluateParams,
    InputDomain,
    InputKeyEventParams,
    InputMouseEventParams,
    AccessibilityDomain,
    AccessibilityGetFullAXTreeParams,
} from "cap:cdp";
import { USKeyboardLayout } from "cap:web/keyboard";
import {
    PlaywrightError,
    Request,
    Response,
    Route,
    RouteAction,
    RouteEntry,
    RouteHandlerFn,
    WebSocketRoute,
    WebSocketRouteEntry,
    WebSocketRouteHandlerFn,
    UrlMatcher,
    ScriptTagOptions,
    StyleTagOptions,
    WorkerInfo,
    PageEventRecord,
    ExposedBindingFn,
    ExposedBindingEntry,
    findHeaderInJson,
} from "./network";
import { AriaSnapshot, AriaSnapshotOptions, AriaRefMapping, formatAriaSnapshotWithOptions, parseCdpAxNodesIntoSnapshot } from "./aria";
import {
    Locator,
    ByRoleOptions,
    WaitForState,
    WaitForOptions,
    StrictOptions,
    SelectorCompiler,
    lastCallLog as getGlobalCallLog,
    recordCallLogLine,
} from "./locator";
import { ActionabilityOptions } from "./actionability";
import { Clock } from "./clock";
import { Frame } from "./frames";
import { Coverage } from "./coverage";
import { Video } from "./artifacts";
import { JSHandle, ElementHandle, ScreenshotClip, ScreenshotOptions, saveBase64ScreenshotFile } from "./js_handle";

const PageTimespec = extern struct {
    tv_sec: isize = 0,
    tv_nsec: isize = 0,
};

fn pageSleepMs(ms: u32) {
    if (ms == 0) return;
    const ts = PageTimespec{
        tv_sec: (ms / 1000) as isize,
        tv_nsec: ((ms % 1000) as isize) * 1_000_000,
    };
    const ts_ptr: *const std.c.timespec = unsafe { @ptrCast(&ts) };
    * = std.c.nanosleep(ts_ptr, null);
}

pub const PointerActionHookFn = fn (ctx: usize) void;

pub struct ClickOptions {
    pub no_wait_after: bool = false,
    pub timeout_ms: u32 = 30000,
    pub force: bool = false,
    pub strict: bool = false,
    pub before_pointer_action_hook: PointerActionHookFn? = null,
    pub after_pointer_action_hook: PointerActionHookFn? = null,
    pub hook_ctx: usize = 0,
}

pub struct WaitForNavigationOptions {
    pub timeout_ms: u32 = 30000,
    pub wait_until: []const u8 = "load",
}

pub struct GotoOptions {
    referer: []const u8 = "",
    timeout_ms: u32 = 30000,
    wait_until: []const u8 = "load",
}

pub struct PdfOptions {
    landscape: bool = false,
    print_background: bool = true,
    scale: f64 = 1.0,
    width: f64 = 8.5,
    height: f64 = 11.0,
}

pub struct ViewportSize {
    pub width: u32 = 1280,
    pub height: u32 = 720,
}

pub struct EmulateMediaOptions {
    pub media: []const u8 = "",
    pub color_scheme: []const u8 = "",
    pub reduced_motion: []const u8 = "",
    pub forced_colors: []const u8 = "",
}

pub struct Dialog {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    pub dialog_type: []const u8 = "alert",
    pub message: []const u8 = "",
    pub default_value: []const u8 = "",
    pub handled: bool = false,

    pub fn type_(): []const u8 {
        return _.dialog_type;
    }

    pub fn accept(*_, prompt_text: []const u8): void!PlaywrightError {
        if (_.handled) return;
        _.handled = true;
        if (_.endpoint.state != CdpConnectionState.Connected) return;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        let p: []const u8 = "{\"accept\":true}";
        if (prompt_text.len > 0) {
            let pos: usize = 0;
            const head = "{\"accept\":true,\"promptText\":\"";
            @memcpy(pbuf[0..head.len], head);
            pos = head.len;
            for (b of prompt_text) {
                if (b == '"' || b == '\\') {
                    if (pos + 2 > pbuf.len - 2) return PlaywrightError.BufferTooSmall;
                    pbuf[pos] = '\\';
                    pbuf[pos + 1] = b;
                    pos += 2;
                } else if (b == '\n') {
                    if (pos + 2 > pbuf.len - 2) return PlaywrightError.BufferTooSmall;
                    pbuf[pos] = '\\';
                    pbuf[pos + 1] = 'n';
                    pos += 2;
                } else {
                    if (pos + 1 > pbuf.len - 2) return PlaywrightError.BufferTooSmall;
                    pbuf[pos] = b;
                    pos += 1;
                }
            }
            pbuf[pos] = '"';
            pbuf[pos + 1] = '}';
            pos += 2;
            p = pbuf[0..pos];
        }
        const cid = _.endpoint.sendCommand(_.session_id, "Page.handleJavaScriptDialog", p, &fbuf) catch return PlaywrightError.ProtocolError;
        if (cid == 0) {}
    }

    pub fn dismiss(*_): void!PlaywrightError {
        if (_.handled) return;
        _.handled = true;
        if (_.endpoint.state != CdpConnectionState.Connected) return;
        let fbuf: [512]u8 = undefined;
        const cid = _.endpoint.sendCommand(_.session_id, "Page.handleJavaScriptDialog", "{\"accept\":false}", &fbuf) catch return PlaywrightError.ProtocolError;
        if (cid == 0) {}
    }
}

pub const DialogHandlerFn = fn (ctx: usize, dialog: *Dialog);
pub const LocatorHandlerFn = fn (ctx: usize, locator: *Locator);

pub struct LocatorHandlerEntry {
    pub selector: []const u8 = "",
    pub handler: LocatorHandlerFn = undefined,
    pub ctx: usize = 0,
    pub remaining_times: u32 = 0,
    pub no_wait_after: bool = false,
    pub timeout_ms: u32 = 30000,
}

pub struct InitScriptOptions {
    content: []const u8 = "",
    path: []const u8 = "",
}

pub struct InitScriptDisposable {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    identifier_buf: [128]u8 = undefined,
    identifier_len: usize = 0,
    disposed: bool = false,

    pub fn identifier(): []const u8 {
        return _.identifier_buf[0.._.identifier_len];
    }

    pub fn dispose(*_): void!PlaywrightError {
        if (_.disposed) return;
        _.disposed = true;
        if (_.identifier_len == 0 || _.endpoint.state != CdpConnectionState.Connected) return;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"identifier\":\"{s}\"}}", .{_.identifier()}) catch return PlaywrightError.BufferTooSmall;
        const cid = _.endpoint.sendCommand(_.session_id, "Page.removeScriptToEvaluateOnNewDocument", params, &fbuf) catch return PlaywrightError.ProtocolError;
        const _r = _.endpoint.takeResponse(cid);
        * = _r;
    }
}

pub type ResponsePredicateFn = fn (ctx: usize, resp: Response) bool;
pub type RequestPredicateFn = fn (ctx: usize, req: Request) bool;
pub const RequestEventFn = fn (ctx: usize, req: *Request);
pub const FrameEventFn = fn (ctx: usize, frame: *Frame);

pub struct AddLocatorHandlerOptions {
    pub times: u32 = 0,
    pub no_wait_after: bool = false,
    pub timeout_ms: u32 = 30000,
}

pub struct PageKeyboard {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    modifiers: i32 = 0,
    modifiers_ptr: (*i32)? = null,

    pub static fn init(endpoint: *CdpEndpoint, session_id: []const u8): PageKeyboard {
        return PageKeyboard{
            endpoint: endpoint,
            session_id: session_id,
            modifiers: 0,
            modifiers_ptr: null,
        };
    }

    pub static fn initWithModifiers(endpoint: *CdpEndpoint, session_id: []const u8, mods_ptr: *i32): PageKeyboard {
        return PageKeyboard{
            endpoint: endpoint,
            session_id: session_id,
            modifiers: mods_ptr.*,
            modifiers_ptr: mods_ptr,
        };
    }

    static fn modifierBit(name: []const u8): i32 {
        if (std.mem.eql(u8, name, "Alt")) return 1;
        if (std.mem.eql(u8, name, "Control") || std.mem.eql(u8, name, "Ctrl")) return 2;
        if (std.mem.eql(u8, name, "Meta") || std.mem.eql(u8, name, "Command")) return 4;
        if (std.mem.eql(u8, name, "Shift")) return 8;
        return 0;
    }

    fn dispatchKey(ev_type: []const u8, key_str: []const u8, code_str: []const u8, text_str: []const u8, mods: i32): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        let params_buf: [512]u8 = undefined;
        let frame_buf: [1024]u8 = undefined;
        const req = InputDomain.dispatchKeyEvent(
            _.endpoint.next_id,
            _.session_id,
            InputKeyEventParams{
                event_type: ev_type,
                key: key_str,
                code: code_str,
                text: text_str,
                modifiers: mods,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cid = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        const _resp = _.endpoint.takeResponse(cid);
        * = _resp;
    }

    pub fn down(key_name: []const u8): void!PlaywrightError {
        let cur_mods: i32 = _.modifiers;
        if (mp := _.modifiers_ptr) {
            cur_mods = mp.*;
        }
        const bit = PageKeyboard.modifierBit(key_name);
        if (bit != 0) {
            cur_mods = cur_mods | bit;
            if (mp := _.modifiers_ptr) {
                mp.* = cur_mods;
            }
        }
        const has_shift = (cur_mods & 8) != 0;
        const def = USKeyboardLayout.resolve(key_name, has_shift);
        const text_str = if (bit != 0) "" else if (def.text.len > 0) def.text else "";
        const ev_type = if (text_str.len > 0) "keyDown" else "rawKeyDown";
        _.dispatchKey(ev_type, def.key, def.code, text_str, cur_mods)?;
    }

    pub fn up(key_name: []const u8): void!PlaywrightError {
        let cur_mods: i32 = _.modifiers;
        if (mp := _.modifiers_ptr) {
            cur_mods = mp.*;
        }
        const bit = PageKeyboard.modifierBit(key_name);
        if (bit != 0) {
            cur_mods = cur_mods & (~bit);
            if (mp := _.modifiers_ptr) {
                mp.* = cur_mods;
            }
        }
        const has_shift = (cur_mods & 8) != 0;
        const def = USKeyboardLayout.resolve(key_name, has_shift);
        _.dispatchKey("keyUp", def.key, def.code, "", cur_mods)?;
    }

    pub fn press(key_combo: []const u8): void!PlaywrightError {
        let mod_names: [4][]const u8 = .{ "", "", "", "" };
        let mod_count: usize = 0;
        let main_key: []const u8 = key_combo;

        let start: usize = 0;
        let i: usize = 0;
        while (i <= key_combo.len) : (i += 1) {
            if (i == key_combo.len || (key_combo[i] == '+' && i > start)) {
                const tok = key_combo[start..i];
                if (i < key_combo.len && PageKeyboard.modifierBit(tok) != 0 && mod_count < 4) {
                    mod_names[mod_count] = tok;
                    mod_count += 1;
                } else {
                    main_key = tok;
                }
                start = i + 1;
            }
        }

        let mi: usize = 0;
        while (mi < mod_count) : (mi += 1) {
            _.down(mod_names[mi])?;
        }
        _.down(main_key)?;
        _.up(main_key)?;
        while (mi > 0) {
            mi -= 1;
            _.up(mod_names[mi])?;
        }
    }

    pub fn typeText(text: []const u8): void!PlaywrightError {
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            const ch = text[i .. i + 1];
            _.press(ch)?;
        }
    }

    pub fn insertText(text: []const u8): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        let params_buf: [2048]u8 = undefined;
        let frame_buf: [2560]u8 = undefined;
        let pos: usize = 0;
        const prefix = "{\"text\":\"";
        @memcpy(params_buf[0..prefix.len], prefix);
        pos = prefix.len;
        for (b of text) {
            if (b == '"' || b == '\\') {
                if (pos + 2 > params_buf.len - 2) return PlaywrightError.BufferTooSmall;
                params_buf[pos] = '\\';
                params_buf[pos + 1] = b;
                pos += 2;
            } else if (b == '\n') {
                if (pos + 2 > params_buf.len - 2) return PlaywrightError.BufferTooSmall;
                params_buf[pos] = '\\';
                params_buf[pos + 1] = 'n';
                pos += 2;
            } else {
                if (pos + 1 > params_buf.len - 2) return PlaywrightError.BufferTooSmall;
                params_buf[pos] = b;
                pos += 1;
            }
        }
        params_buf[pos] = '"';
        params_buf[pos + 1] = '}';
        pos += 2;
        const cid = _.endpoint.sendCommand(_.session_id, "Input.insertText", params_buf[0..pos], &frame_buf) catch return PlaywrightError.ProtocolError;
        const _resp = _.endpoint.takeResponse(cid);
        * = _resp;
    }
}

pub struct PageMouse {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    x: f64 = 0.0,
    y: f64 = 0.0,
    x_ptr: (*f64)? = null,
    y_ptr: (*f64)? = null,
    modifiers_ptr: (*i32)? = null,

    pub static fn init(endpoint: *CdpEndpoint, session_id: []const u8): PageMouse {
        return PageMouse{
            endpoint: endpoint,
            session_id: session_id,
            x: 0.0,
            y: 0.0,
            x_ptr: null,
            y_ptr: null,
            modifiers_ptr: null,
        };
    }

    pub static fn initWithModifiers(endpoint: *CdpEndpoint, session_id: []const u8, mods_ptr: *i32): PageMouse {
        return PageMouse{
            endpoint: endpoint,
            session_id: session_id,
            x: 0.0,
            y: 0.0,
            x_ptr: null,
            y_ptr: null,
            modifiers_ptr: mods_ptr,
        };
    }

    pub static fn initWithState(endpoint: *CdpEndpoint, session_id: []const u8, mods_ptr: *i32, xp: *f64, yp: *f64): PageMouse {
        return PageMouse{
            endpoint: endpoint,
            session_id: session_id,
            x: xp.*,
            y: yp.*,
            x_ptr: xp,
            y_ptr: yp,
            modifiers_ptr: mods_ptr,
        };
    }

    fn currentModifiers(): i32 {
        if (mp := _.modifiers_ptr) return mp.*;
        return 0;
    }

    fn dispatchMouse(*_, event_type: []const u8, x: f64, y: f64, button: []const u8, click_count: i32): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        _.x = x;
        _.y = y;
        if (xp := _.x_ptr) xp.* = x;
        if (yp := _.y_ptr) yp.* = y;
        const mods = _.currentModifiers();
        let params_buf: [512]u8 = undefined;
        let frame_buf: [1024]u8 = undefined;
        const params = std.fmt.bufPrint(
            &params_buf,
            "{{\"type\":\"{s}\",\"x\":{d:.2},\"y\":{d:.2},\"button\":\"{s}\",\"clickCount\":{d},\"modifiers\":{d}}}",
            .{ event_type, x, y, button, click_count, mods },
        ) catch return PlaywrightError.BufferTooSmall;
        const cid = _.endpoint.sendCommand(_.session_id, "Input.dispatchMouseEvent", params, &frame_buf) catch return PlaywrightError.ProtocolError;
        const _r = _.endpoint.takeResponse(cid);
        * = _r;
    }

    pub fn move(*_, x: f64, y: f64): void!PlaywrightError {
        return _.dispatchMouse("mouseMoved", x, y, "none", 0);
    }

    pub fn down(*_): void!PlaywrightError {
        return _.dispatchMouse("mousePressed", _.x, _.y, "left", 1);
    }

    pub fn up(*_): void!PlaywrightError {
        return _.dispatchMouse("mouseReleased", _.x, _.y, "left", 1);
    }

    pub fn click(*_, x: f64, y: f64): void!PlaywrightError {
        _.move(x, y)?;
        _.dispatchMouse("mousePressed", x, y, "left", 1)?;
        _.dispatchMouse("mouseReleased", x, y, "left", 1)?;
    }

    pub fn dblclick(*_, x: f64, y: f64): void!PlaywrightError {
        _.move(x, y)?;
        _.dispatchMouse("mousePressed", x, y, "left", 1)?;
        _.dispatchMouse("mouseReleased", x, y, "left", 1)?;
        _.dispatchMouse("mousePressed", x, y, "left", 2)?;
        _.dispatchMouse("mouseReleased", x, y, "left", 2)?;
    }

    pub fn wheel(*_, delta_x: f64, delta_y: f64): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const mods = _.currentModifiers();
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"type\":\"mouseWheel\",\"x\":{d:.2},\"y\":{d:.2},\"deltaX\":{d:.2},\"deltaY\":{d:.2},\"modifiers\":{d}}}",
            .{ _.x, _.y, delta_x, delta_y, mods },
        ) catch return PlaywrightError.BufferTooSmall;
        const cid = _.endpoint.sendCommand(_.session_id, "Input.dispatchMouseEvent", params, &fbuf) catch return PlaywrightError.ProtocolError;
        const _r = _.endpoint.takeResponse(cid);
        * = _r;
    }
}

pub struct FrameLocator {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    default_timeout_ms: u32 = 30000,
    frame_sel_buf: [512]u8 = undefined,
    frame_sel_len: usize = 0,

    pub static fn init(
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        frame_selector: []const u8,
        timeout_ms: u32,
    ): FrameLocator {
        let fl = FrameLocator{
            endpoint: endpoint,
            session_id: session_id,
            default_timeout_ms: timeout_ms,
        };
        const n = if (frame_selector.len <= fl.frame_sel_buf.len) frame_selector.len else fl.frame_sel_buf.len;
        if (n > 0) @memcpy(fl.frame_sel_buf[0..n], frame_selector[0..n]);
        fl.frame_sel_len = n;
        return fl;
    }

    pub fn frameSelector(): []const u8 {
        return _.frame_sel_buf[0.._.frame_sel_len];
    }

    pub fn locator(selector: []const u8): Locator {
        let buf: [1024]u8 = undefined;
        const step1 = SelectorCompiler.chainSelector(_.frameSelector(), "internal:control=enter-frame", &buf) catch _.frameSelector();
        let buf2: [1536]u8 = undefined;
        const full = SelectorCompiler.chainSelector(step1, selector, &buf2) catch selector;
        return Locator.init(_.endpoint, _.session_id, full, _.default_timeout_ms);
    }

    pub fn getByRole(role: []const u8, opts: ByRoleOptions): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileRole(role, opts, &buf) catch role;
        return _.locator(compiled);
    }

    pub fn getByText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileText(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByLabel(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileLabel(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByTestId(test_id: []const u8): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTestId(test_id, &buf) catch test_id;
        return _.locator(compiled);
    }

    pub fn getByPlaceholder(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compilePlaceholder(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByAltText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileAltText(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByTitle(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTitle(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn owner(): Locator {
        return Locator.init(_.endpoint, _.session_id, _.frameSelector(), _.default_timeout_ms);
    }

    pub fn first(): FrameLocator {
        let buf: [1024]u8 = undefined;
        const chained = SelectorCompiler.chainSelector(_.frameSelector(), "nth=0", &buf) catch _.frameSelector();
        return FrameLocator.init(_.endpoint, _.session_id, chained, _.default_timeout_ms);
    }

    pub fn locatorFrom(sub: Locator): Locator {
        return _.locator(sub.selector());
    }

    pub fn ariaSnapshot(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.locator("body").ariaSnapshotWithOptions(alloc, .{});
    }

    pub fn frameLocator(selector: []const u8): FrameLocator {
        let buf: [1024]u8 = undefined;
        const step1 = SelectorCompiler.chainSelector(_.frameSelector(), "internal:control=enter-frame", &buf) catch _.frameSelector();
        let buf2: [1536]u8 = undefined;
        const full = SelectorCompiler.chainSelector(step1, selector, &buf2) catch selector;
        return FrameLocator.init(_.endpoint, _.session_id, full, _.default_timeout_ms);
    }
}

struct FrameContextEntry {
    frame_id: []const u8 = "",
    context_id: i64 = 0,
}

pub struct Page {
    allocator: std.mem.Allocator = undefined,
    pub endpoint: *CdpEndpoint = undefined,
    pub session_id: []const u8 = "",
    pub target_id: []const u8 = "",
    pub closed: bool = false,
    pub default_timeout_ms: u32 = 30000,
    pub default_navigation_timeout_ms: u32 = 30000,
    keyboard_modifiers: i32 = 0,
    mouse_x: f64 = 0.0,
    mouse_y: f64 = 0.0,
    on_request_cb: RequestEventFn? = null,
    on_request_ctx: usize = 0,
    on_request_finished_cb: RequestEventFn? = null,
    on_request_finished_ctx: usize = 0,
    on_frame_attached_cb: FrameEventFn? = null,
    on_frame_attached_ctx: usize = 0,
    pub viewport_width: u32 = 1280,
    pub viewport_height: u32 = 720,
    pub paused: bool = false,
    fetch_enabled: bool = false,
    network_listener_registered: bool = false,
    runtime_listener_registered: bool = false,
    binding_listener_registered: bool = false,
    dialog_listener_registered: bool = false,
    page_events_subscribed: bool = false,
    inflight_requests: i32 = 0,
    dialog_handler: DialogHandlerFn? = null,
    dialog_ctx: usize = 0,
    pub emulated_media: EmulateMediaOptions = .{},
    pub extra_http_headers_json: []const u8 = "{}",
    pub opener_ptr: (*Page)? = null,

    current_url_buf: [1024]u8 = undefined,
    current_url_len: usize = 0,
    current_title_buf: [256]u8 = undefined,
    current_title_len: usize = 0,
    html_content: std.ArrayList(u8) = .empty,
    history: std.ArrayList([]u8) = .empty,
    history_idx: usize = 0,
    routes: std.ArrayList(RouteEntry) = .empty,
    ws_routes: std.ArrayList(WebSocketRouteEntry) = .empty,
    locator_handlers: std.ArrayList(LocatorHandlerEntry) = .empty,
    init_scripts: std.ArrayList([]const u8) = .empty,
    exposed_bindings: std.ArrayList(ExposedBindingEntry) = .empty,
    workers_list: std.ArrayList(WorkerInfo) = .empty,
    pending_events: std.ArrayList(PageEventRecord) = .empty,
    recorded_requests: std.ArrayList(*Request) = .empty,
    recorded_responses: std.ArrayList(*Response) = .empty,
    frame_contexts: std.ArrayList(FrameContextEntry) = .empty,
    owned_strings: std.ArrayList([]u8) = .empty,
    main_frame_ptr: (*Frame)? = null,
    video_ptr: (*Video)? = null,

    pub static fn init(
        alloc: std.mem.Allocator,
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        target_id: []const u8,
    ): Page {
        let p = Page{
            allocator: alloc,
            endpoint: endpoint,
            session_id: session_id,
            target_id: target_id,
            closed: false,
            default_timeout_ms: 30000,
            default_navigation_timeout_ms: 30000,
            viewport_width: 1280,
            viewport_height: 720,
            paused: false,
            emulated_media: .{},
            extra_http_headers_json: "{}",
            opener_ptr: null,
            current_url_len: 0,
            current_title_len: 0,
            html_content: .empty,
            history: .empty,
            history_idx: 0,
            routes: .empty,
            ws_routes: .empty,
            locator_handlers: .empty,
            init_scripts: .empty,
            exposed_bindings: .empty,
            workers_list: .empty,
            pending_events: .empty,
            recorded_requests: .empty,
            recorded_responses: .empty,
            frame_contexts: .empty,
            owned_strings: .empty,
            main_frame_ptr: null,
            video_ptr: null,
        };
        p.setUrlInternal("about:blank");
        return p;
    }

    pub fn deinit(*_) {
        _.closed = true;
        if (mf := _.main_frame_ptr) {
            mf.deinit();
            unsafe { _.allocator.destroy(mf); }
            _.main_frame_ptr = null;
        }
        if (vp := _.video_ptr) {
            vp.deinit();
            unsafe { _.allocator.destroy(vp); }
            _.video_ptr = null;
        }
        _.html_content.deinit(_.allocator);
        _.html_content = .empty;
        for (h of _.history.items) {
            unsafe { _.allocator.free(h); }
        }
        _.history.deinit(_.allocator);
        _.history = .empty;
        _.routes.deinit(_.allocator);
        _.routes = .empty;
        _.ws_routes.deinit(_.allocator);
        _.ws_routes = .empty;
        _.locator_handlers.deinit(_.allocator);
        _.locator_handlers = .empty;
        _.init_scripts.deinit(_.allocator);
        _.init_scripts = .empty;
        _.exposed_bindings.deinit(_.allocator);
        _.exposed_bindings = .empty;
        _.workers_list.deinit(_.allocator);
        _.workers_list = .empty;
        _.pending_events.deinit(_.allocator);
        _.pending_events = .empty;
        for (rq of _.recorded_requests.items) {
            unsafe { _.allocator.destroy(rq); }
        }
        _.recorded_requests.deinit(_.allocator);
        _.recorded_requests = .empty;
        for (rp of _.recorded_responses.items) {
            unsafe { _.allocator.destroy(rp); }
        }
        _.recorded_responses.deinit(_.allocator);
        _.recorded_responses = .empty;
        _.frame_contexts.deinit(_.allocator);
        _.frame_contexts = .empty;
        for (s of _.owned_strings.items) {
            unsafe { _.allocator.free(s); }
        }
        _.owned_strings.deinit(_.allocator);
        _.owned_strings = .empty;
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!PlaywrightError {
        if (s.len == 0) return "";
        const duped = unsafe { _.allocator.dupe(u8, s) } catch return PlaywrightError.OutOfMemory;
        _.owned_strings.append(_.allocator, duped) catch {
            unsafe { _.allocator.free(duped); }
            return PlaywrightError.OutOfMemory;
        };
        return duped;
    }

    fn setUrlInternal(*_, u: []const u8) {
        const n = if (u.len <= 1024) u.len else 1024;
        const aliased = unsafe { @intFromPtr(u.ptr) == @intFromPtr(&_.current_url_buf[0]) };
        if (n > 0 && !aliased) {
            @memcpy(_.current_url_buf[0..n], u[0..n]);
        }
        _.current_url_len = n;
    }

    fn setTitleInternal(*_, t: []const u8) {
        const n = if (t.len <= 256) t.len else 256;
        @memcpy(_.current_title_buf[0..n], t[0..n]);
        _.current_title_len = n;
    }

    fn sendCdp(*_, method: []const u8, params_json: []const u8): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        let cmd_id: i64 = 0;
        if (params_json.len <= 2048) {
            let frame_buf: [4096]u8 = undefined;
            cmd_id = _.endpoint.sendCommand(_.session_id, method, params_json, &frame_buf) catch |e| {
                return switch (e) {
                    error.NotConnected => PlaywrightError.NotConnected,
                    error.ConnectionClosed => PlaywrightError.ConnectionClosed,
                    error.SessionClosed => PlaywrightError.PageClosed,
                    error.SessionNotFound => PlaywrightError.TargetNotFound,
                    error.BufferTooSmall => PlaywrightError.BufferTooSmall,
                    error.OutOfMemory => PlaywrightError.OutOfMemory,
                    else => PlaywrightError.ProtocolError,
                };
            };
        } else {
            const dyn_buf = unsafe { _.allocator.alloc(u8, params_json.len + 512) } catch return PlaywrightError.OutOfMemory;
            defer { unsafe { _.allocator.free(dyn_buf); } }
            cmd_id = _.endpoint.sendCommand(_.session_id, method, params_json, dyn_buf) catch |e| {
                return switch (e) {
                    error.NotConnected => PlaywrightError.NotConnected,
                    error.ConnectionClosed => PlaywrightError.ConnectionClosed,
                    error.SessionClosed => PlaywrightError.PageClosed,
                    error.SessionNotFound => PlaywrightError.TargetNotFound,
                    error.BufferTooSmall => PlaywrightError.BufferTooSmall,
                    error.OutOfMemory => PlaywrightError.OutOfMemory,
                    else => PlaywrightError.ProtocolError,
                };
            };
        }

        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error) return PlaywrightError.ProtocolError;
            return resp.result_json;
        }
        return "{}";
    }

    fn evalSelectorAction(*_, selector: []const u8, action_js: []const u8): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (selector.len == 0) return PlaywrightError.InvalidSelector;
        let js_buf: [1536]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(selector, action_js, &js_buf)?;
        return _.evaluate(expr);
    }

    static fn unescapeEvalJsonStr(alloc: std.mem.Allocator, raw: []const u8): ([]u8)!PlaywrightError {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] == '\\' && i + 1 < raw.len) {
                i += 1;
                const esc = raw[i];
                switch (esc) {
                    'n' => out.appendByte('\n') catch return PlaywrightError.OutOfMemory,
                    'r' => out.appendByte('\r') catch return PlaywrightError.OutOfMemory,
                    't' => out.appendByte('\t') catch return PlaywrightError.OutOfMemory,
                    '"' => out.appendByte('"') catch return PlaywrightError.OutOfMemory,
                    '\\' => out.appendByte('\\') catch return PlaywrightError.OutOfMemory,
                    '/' => out.appendByte('/') catch return PlaywrightError.OutOfMemory,
                    'u' => {
                        if (i + 4 < raw.len) {
                            const cp = std.fmt.parseInt(u21, raw[i + 1 .. i + 5], 16) catch 0;
                            let ubuf: [4]u8 = undefined;
                            const ulen = std.unicode.utf8Encode(cp, &ubuf) catch 0;
                            if (ulen > 0) {
                                out.appendSlice(ubuf[0..ulen]) catch return PlaywrightError.OutOfMemory;
                            }
                            i += 4;
                        }
                    },
                    else => out.appendByte(esc) catch return PlaywrightError.OutOfMemory,
                }
            } else {
                out.appendByte(raw[i]) catch return PlaywrightError.OutOfMemory;
            }
        }
        return out.toOwnedSlice() catch return PlaywrightError.OutOfMemory;
    }

    static fn extractEvalString(alloc: std.mem.Allocator, res: []const u8): ([]u8)!PlaywrightError {
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return Page.unescapeEvalJsonStr(alloc, val);
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    static fn extractEvalBool(res: []const u8, default_val: bool): bool {
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
        }
        return default_val;
    }

    fn cachedUrl(): []const u8 {
        return _.current_url_buf[0.._.current_url_len];
    }

    pub fn url(*_): []const u8 {
        if (!_.closed && _.endpoint.state == CdpConnectionState.Connected) {
            const res = _.evaluate("window.location.href") catch "";
            if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    if (val.len > 0) {
                        _.setUrlInternal(val);
                    }
                }
            }
        }
        return _.current_url_buf[0.._.current_url_len];
    }

    pub fn title(*_): []const u8 {
        if (_.current_title_len == 0 && !_.closed && _.endpoint.state == CdpConnectionState.Connected) {
            const title_res = _.evaluate("document.title") catch "";
            if (result_obj := CdpFrameScanner.extractTopLevelField(title_res, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    _.setTitleInternal(val);
                }
            }
        }
        return _.current_title_buf[0.._.current_title_len];
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn opener(): (*Page)? {
        return _.opener_ptr;
    }

    pub fn workers(): []const WorkerInfo {
        return _.workers_list.items;
    }

    pub fn registerWorker(*_, worker_url: []const u8, worker_target_id: []const u8): void!PlaywrightError {
        const wu = _.intern(worker_url)?;
        const wt = _.intern(worker_target_id)?;
        _.workers_list.append(_.allocator, WorkerInfo{
            url: wu,
            target_id: wt,
        }) catch return PlaywrightError.OutOfMemory;
    }

    pub fn viewportSize(): ViewportSize {
        return ViewportSize{
            width: _.viewport_width,
            height: _.viewport_height,
        };
    }

    pub fn setViewportSize(*_, width: u32, height: u32): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        _.viewport_width = width;
        _.viewport_height = height;
        let params_buf: [256]u8 = undefined;
        const p = std.fmt.bufPrint(
            &params_buf,
            "{{\"width\":{d},\"height\":{d},\"deviceScaleFactor\":1,\"mobile\":false}}",
            .{ width, height },
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.sendCdp("Emulation.setDeviceMetricsOverride", p)?;
        * = res;
    }

    pub fn bringToFront(*_): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        * = _.sendCdp("Page.bringToFront", "{}")?;
    }

    pub fn emulateMedia(*_, opts: EmulateMediaOptions): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        _.emulated_media = opts;
        let params_buf: [512]u8 = undefined;
        const p = std.fmt.bufPrint(
            &params_buf,
            "{{\"media\":\"{s}\",\"features\":[{{\"name\":\"prefers-color-scheme\",\"value\":\"{s}\"}},{{\"name\":\"prefers-reduced-motion\",\"value\":\"{s}\"}},{{\"name\":\"forced-colors\",\"value\":\"{s}\"}}]}}",
            .{ opts.media, opts.color_scheme, opts.reduced_motion, opts.forced_colors },
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.sendCdp("Emulation.setEmulatedMedia", p)?;
        * = res;
    }

    pub fn setExtraHTTPHeaders(*_, headers_json: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const stored = _.intern(if (headers_json.len > 0) headers_json else "{}")?;
        _.extra_http_headers_json = stored;
        * = _.sendCdp("Network.enable", "{}") catch "";
        let params_buf: [1024]u8 = undefined;
        const p = std.fmt.bufPrint(&params_buf, "{{\"headers\":{s}}}", .{stored}) catch return PlaywrightError.BufferTooSmall;
        const res = _.sendCdp("Network.setExtraHTTPHeaders", p)?;
        * = res;
    }

    pub fn pause(*_): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        _.paused = true;
        * = _.sendCdp("Debugger.pause", "{}")?;
    }

    pub fn setDefaultTimeout(*_, timeout_ms: u32) {
        _.default_timeout_ms = timeout_ms;
    }

    pub fn setDefaultNavigationTimeout(*_, timeout_ms: u32) {
        _.default_navigation_timeout_ms = timeout_ms;
    }

    pub fn addInitScript(*_, script: []const u8): void!PlaywrightError {
        const _d = _.addInitScriptWithOptions(InitScriptOptions{ content: script })?;
        * = _d;
    }

    pub fn addInitScriptDisposable(*_, script: []const u8): InitScriptDisposable!PlaywrightError {
        return _.addInitScriptWithOptions(InitScriptOptions{ content: script });
    }

    pub fn addInitScriptFromPath(*_, path: []const u8): InitScriptDisposable!PlaywrightError {
        return _.addInitScriptWithOptions(InitScriptOptions{ path: path });
    }

    pub fn addInitScriptWithOptions(*_, opts: InitScriptOptions): InitScriptDisposable!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (opts.path.len == 0 && opts.content.len == 0) {
            return PlaywrightError.ProtocolError;
        }
        const src: []const u8 = if (opts.path.len > 0) blk: {
            if (!exists(opts.path)) return PlaywrightError.ProtocolError;
            break :blk readFileSync(opts.path);
        } else opts.content;

        const stored = _.intern(src)?;
        _.init_scripts.append(_.allocator, stored) catch return PlaywrightError.OutOfMemory;

        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(_.allocator);
        pbuf.appendSlice(_.allocator, "{\"source\":\"") catch return PlaywrightError.OutOfMemory;
        Page.appendJsonEscapedStr(_.allocator, &pbuf, src);
        pbuf.appendSlice(_.allocator, "\"}") catch return PlaywrightError.OutOfMemory;

        const res = _.sendCdp("Page.addScriptToEvaluateOnNewDocument", pbuf.items)?;
        let disp = InitScriptDisposable{
            endpoint: _.endpoint,
            session_id: _.session_id,
            identifier_len: 0,
            disposed: false,
        };
        if (id_val := CdpFrameScanner.extractTopLevelField(res, "identifier", true)) {
            const n = if (id_val.len <= disp.identifier_buf.len) id_val.len else disp.identifier_buf.len;
            if (n > 0) @memcpy(disp.identifier_buf[0..n], id_val[0..n]);
            disp.identifier_len = n;
        }
        return disp;
    }

    pub fn addScriptTag(*_, opts: ScriptTagOptions): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (opts.url.len == 0 && opts.path.len == 0 && opts.content.len == 0) {
            return PlaywrightError.ProtocolError;
        }
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(_.allocator);
        if (opts.url.len > 0) {
            js_buf.appendSlice(_.allocator, "new Promise((resolve, reject) => { let vio = false; const onV = () => { vio = true; }; document.addEventListener('securitypolicyviolation', onV, { once: true }); const s = document.createElement('script'); s.src = \"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, opts.url);
            js_buf.appendSlice(_.allocator, "\"; if (\"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, opts.tag_type);
            js_buf.appendSlice(_.allocator, "\") s.type = \"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, opts.tag_type);
            js_buf.appendSlice(_.allocator, "\"; s.onload = () => { document.removeEventListener('securitypolicyviolation', onV); if (vio) reject(new Error('CSP blocked script')); else resolve('script'); }; s.onerror = () => { document.removeEventListener('securitypolicyviolation', onV); reject(new Error('Failed to load script or blocked by CSP')); }; document.head.appendChild(s); })") catch return PlaywrightError.OutOfMemory;
        } else {
            const body: []const u8 = if (opts.path.len > 0) blk: {
                if (!exists(opts.path)) return PlaywrightError.ProtocolError;
                break :blk readFileSync(opts.path);
            } else opts.content;
            js_buf.appendSlice(_.allocator, "new Promise((resolve, reject) => { let vio = false; const onV = () => { vio = true; }; document.addEventListener('securitypolicyviolation', onV, { once: true }); const s = document.createElement('script'); s.textContent = \"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, body);
            js_buf.appendSlice(_.allocator, "\"; if (\"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, opts.tag_type);
            js_buf.appendSlice(_.allocator, "\") s.type = \"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, opts.tag_type);
            js_buf.appendSlice(_.allocator, "\"; document.head.appendChild(s); setTimeout(() => { document.removeEventListener('securitypolicyviolation', onV); if (vio) reject(new Error('CSP blocked inline script')); else resolve('script'); }, 0); })") catch return PlaywrightError.OutOfMemory;
        }
        const res = _.evaluate(js_buf.items)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        return res;
    }

    pub fn addStyleTag(*_, opts: StyleTagOptions): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (opts.url.len == 0 && opts.path.len == 0 && opts.content.len == 0) {
            return PlaywrightError.ProtocolError;
        }
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(_.allocator);
        if (opts.url.len > 0) {
            js_buf.appendSlice(_.allocator, "new Promise((resolve, reject) => { let vio = false; const onV = () => { vio = true; }; document.addEventListener('securitypolicyviolation', onV, { once: true }); const l = document.createElement('link'); l.rel = 'stylesheet'; l.href = \"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, opts.url);
            js_buf.appendSlice(_.allocator, "\"; l.onload = () => { document.removeEventListener('securitypolicyviolation', onV); if (vio) reject(new Error('CSP blocked style')); else resolve('link'); }; l.onerror = () => { document.removeEventListener('securitypolicyviolation', onV); reject(new Error('Failed to load stylesheet or blocked by CSP')); }; document.head.appendChild(l); })") catch return PlaywrightError.OutOfMemory;
        } else {
            const body: []const u8 = if (opts.path.len > 0) blk: {
                if (!exists(opts.path)) return PlaywrightError.ProtocolError;
                break :blk readFileSync(opts.path);
            } else opts.content;
            js_buf.appendSlice(_.allocator, "new Promise((resolve, reject) => { let vio = false; const onV = () => { vio = true; }; document.addEventListener('securitypolicyviolation', onV, { once: true }); const s = document.createElement('style'); s.textContent = \"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &js_buf, body);
            js_buf.appendSlice(_.allocator, "\"; document.head.appendChild(s); setTimeout(() => { document.removeEventListener('securitypolicyviolation', onV); if (vio) reject(new Error('CSP blocked inline style')); else resolve('style'); }, 0); })") catch return PlaywrightError.OutOfMemory;
        }
        const res = _.evaluate(js_buf.items)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        return res;
    }

    static fn unescapeBindingPayload(alloc: std.mem.Allocator, raw: []const u8): []u8 {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] == '\\' && i + 1 < raw.len) {
                i += 1;
                const c = raw[i];
                if (c == 'n') {
                    out.appendByte('\n') catch break;
                } else if (c == 'r') {
                    out.appendByte('\r') catch break;
                } else if (c == 't') {
                    out.appendByte('\t') catch break;
                } else {
                    out.appendByte(c) catch break;
                }
            } else {
                out.appendByte(raw[i]) catch break;
            }
        }
        return out.toOwnedSlice() catch "";
    }

    static fn onCdpRuntimeBindingCalled(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        const bname = CdpFrameScanner.extractTopLevelField(ev.params_json, "name", true) orelse return;
        const raw_payload = CdpFrameScanner.extractTopLevelField(ev.params_json, "payload", true) orelse "";
        const alloc = self.allocator;
        const unesc = Page.unescapeBindingPayload(alloc, raw_payload);
        defer if (unesc.len > 0) unsafe { alloc.free(unesc); }

        // Check if payload is wrapped Promise envelope: {"seq":N,"args":[...]}
        let seq_str: []const u8 = "";
        let args_str: []const u8 = unesc;
        if (unesc.len >= 2 && unesc[0] == '{') {
            if (s := CdpFrameScanner.extractTopLevelField(unesc, "seq", false)) {
                seq_str = s;
                if (a := CdpFrameScanner.extractTopLevelField(unesc, "args", false)) {
                    args_str = a;
                }
            }
        }

        const ret_opt = self.invokeExposedBinding(bname, args_str);
        if (seq_str.len > 0 && self.endpoint.state == CdpConnectionState.Connected && self.endpoint.transport_fn != null) {
            let js_buf: std.ArrayList(u8) = .empty;
            defer js_buf.deinit(alloc);
            const ret_val = ret_opt orelse "";
            js_buf.appendSlice(alloc, "window.__pwBindResolve && window.__pwBindResolve(") catch return;
            js_buf.appendSlice(alloc, seq_str) catch return;
            js_buf.appendSlice(alloc, ", true, (()=>{ try { return JSON.parse(\"") catch return;
            Page.appendJsonEscapedStr(alloc, &js_buf, ret_val);
            js_buf.appendSlice(alloc, "\"); } catch(_) { return \"") catch return;
            Page.appendJsonEscapedStr(alloc, &js_buf, ret_val);
            js_buf.appendSlice(alloc, "\"; } })())") catch return;

            let pbuf: std.ArrayList(u8) = .empty;
            defer pbuf.deinit(alloc);
            pbuf.appendSlice(alloc, "{\"expression\":\"") catch return;
            Page.appendJsonEscapedStr(alloc, &pbuf, js_buf.items);
            pbuf.appendSlice(alloc, "\",\"returnByValue\":true}") catch return;
            const fbuf = unsafe { alloc.alloc(u8, pbuf.items.len + 256) } catch return;
            defer { unsafe { alloc.free(fbuf); } }
            const _c = self.endpoint.sendCommand(self.session_id, "Runtime.evaluate", pbuf.items, fbuf) catch 0;
            * = _c;
        }
    }

    pub fn exposeBinding(*_, name: []const u8, callback: ExposedBindingFn, ctx: usize): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const stored_name = _.intern(name)?;
        _.exposed_bindings.append(_.allocator, ExposedBindingEntry{
            name: stored_name,
            callback: callback,
            ctx: ctx,
        }) catch return PlaywrightError.OutOfMemory;
        if (!_.binding_listener_registered && _.endpoint.state == CdpConnectionState.Connected) {
            _.binding_listener_registered = true;
            _.endpoint.onEvent("Runtime.bindingCalled", _.session_id, Page.onCdpRuntimeBindingCalled, unsafe { @intFromPtr(_) }) catch {};
            if (_.endpoint.transport_fn != null) {
                const _re = _.sendCdp("Runtime.enable", "{}") catch "";
                * = _re;
            }
        }
        let params_buf: [256]u8 = undefined;
        let frame_buf: [512]u8 = undefined;
        const p = std.fmt.bufPrint(&params_buf, "{{\"name\":\"{s}\"}}", .{stored_name}) catch return PlaywrightError.BufferTooSmall;
        const bind_cid = _.endpoint.sendCommand(_.session_id, "Runtime.addBinding", p, &frame_buf) catch return PlaywrightError.ProtocolError;
        const got_live_resp = _.endpoint.takeResponse(bind_cid) != null;
        if (got_live_resp && _.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null) {
            let wbuf: [1536]u8 = undefined;
            const wrapper = std.fmt.bufPrint(
                &wbuf,
                "(() => {{ const raw = window['{s}']; if (!raw || raw.__pwWrapped) return; window.__pwBindSeq = window.__pwBindSeq || 0; window.__pwBindPending = window.__pwBindPending || Object.create(null); window.__pwBindResolve = window.__pwBindResolve || ((seq, ok, val) => {{ const p = window.__pwBindPending[seq]; if (!p) return; delete window.__pwBindPending[seq]; if (ok) p.resolve(val); else p.reject(new Error(String(val))); }}); const fn = function(...args) {{ const seq = ++window.__pwBindSeq; return new Promise((resolve, reject) => {{ window.__pwBindPending[seq] = {{ resolve, reject }}; raw(JSON.stringify({{ seq, args }})); }}); }}; fn.__pwWrapped = true; window['{s}'] = fn; }})()",
                .{ stored_name, stored_name },
            ) catch return PlaywrightError.BufferTooSmall;
            * = _.evaluate(wrapper) catch "";
            * = _.addInitScript(wrapper) catch {};
        }
    }

    pub fn exposeFunction(*_, name: []const u8, callback: ExposedBindingFn, ctx: usize): void!PlaywrightError {
        return _.exposeBinding(name, callback, ctx);
    }

    pub fn invokeExposedBinding(*_, name: []const u8, args_json: []const u8): ([]const u8)? {
        for (entry of _.exposed_bindings.items) {
            if (std.mem.eql(u8, entry.name, name)) {
                return entry.callback(entry.ctx, args_json);
            }
        }
        return null;
    }

    pub fn goto(*_, target_url: []const u8, opts: GotoOptions): Response!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (target_url.len == 0) return PlaywrightError.InvalidUrl;
        if (_.endpoint.transport_fn != null) {
            _.ensurePageEventListeners();
        }

        let nav_url: []const u8 = target_url;
        if (_.routes.items.len > 0 && !(_.fetch_enabled && _.endpoint.transport_fn != null)) {
            let rt = Route{
                request: Request{
                    url: target_url,
                    method: "GET",
                    resource_type: "document",
                    is_navigation_request: true,
                },
            };
            if (_.dispatchRoute(&rt)) {
                if (rt.action == RouteAction.Aborted) {
                    return PlaywrightError.ProtocolError;
                }
                if (rt.action == RouteAction.Fulfilled) {
                    _.setUrlInternal(target_url);
                    _.current_title_len = 0;
                    if (rt.fulfill_body.len > 0) {
                        _.setContent(rt.fulfill_body) catch {};
                    }
                    let fulfilled_req_ptr: (*Request)? = null;
                    const freq_opt = unsafe { _.allocator.create(Request) } catch null;
                    if (freq_opt != null) {
                        let rq = freq_opt.?;
                        rq.* = Request{
                            url: _.cachedUrl(),
                            method: "GET",
                            resource_type: "document",
                            is_navigation_request: true,
                            request_sizes: .{
                                response_body_size: rt.fulfill_body.len as i64,
                                response_headers_size: rt.fulfill_headers_json.len as i64,
                            },
                        };
                        _.recorded_requests.append(_.allocator, rq) catch {
                            unsafe { _.allocator.destroy(rq); }
                        };
                        if (_.recorded_requests.items.len > 0) {
                            fulfilled_req_ptr = _.recorded_requests.items[_.recorded_requests.items.len - 1];
                        }
                    }
                    return Response{
                        url: _.cachedUrl(),
                        status: rt.fulfill_status,
                        status_text: "OK",
                        headers_json: rt.fulfill_headers_json,
                        body_bytes: rt.fulfill_body,
                        ok: rt.fulfill_status >= 200 && rt.fulfill_status < 300,
                        request_ptr: fulfilled_req_ptr,
                    };
                }
                if (rt.action == RouteAction.Continued && rt.override_url.len > 0) {
                    nav_url = rt.override_url;
                }
            }
        }

        let params_buf: [1536]u8 = undefined;
        const req = PageDomain.navigate(
            _.endpoint.next_id,
            _.session_id,
            PageNavigateParams{
                url: nav_url,
                referrer: opts.referer,
                transition_type: "",
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;

        _.workers_list.clearRetainingCapacity();
        const prev_req_count = _.recorded_requests.items.len;
        const prev_resp_count = _.recorded_responses.items.len;
        let prev_url_buf: [1024]u8 = undefined;
        let prev_url_len: usize = 0;
        {
            const pu = _.cachedUrl();
            prev_url_len = if (pu.len <= prev_url_buf.len) pu.len else prev_url_buf.len;
            if (prev_url_len > 0) @memcpy(prev_url_buf[0..prev_url_len], pu[0..prev_url_len]);
        }
        const nav_res = _.sendCdp(req.method, req.params_json)?;
        if (err_txt := CdpFrameScanner.extractTopLevelField(nav_res, "errorText", true)) {
            if (err_txt.len > 0) {
                return PlaywrightError.ProtocolError;
            }
        }

        // Look up real HTTP status / headers / final URL captured during this navigation
        let out_status: i32 = 200;
        let out_status_text: []const u8 = "OK";
        let out_headers: []const u8 = "{}";
        let out_body: []const u8 = "";
        let final_url: []const u8 = nav_url;
        let matched_resp: (*Response)? = null;
        if (_.recorded_responses.items.len > prev_resp_count) {
            let ri: usize = _.recorded_responses.items.len;
            while (ri > prev_resp_count) {
                ri -= 1;
                const rec_r = _.recorded_responses.items[ri];
                if (rec_r.url.len > 0) {
                    out_status = rec_r.status;
                    out_status_text = rec_r.status_text;
                    out_headers = rec_r.headers_json;
                    out_body = rec_r.body_bytes;
                    final_url = rec_r.url;
                    matched_resp = rec_r;
                    break;
                }
            }
        } else if (_.endpoint.transport_fn != null) {
            const cur = _.cachedUrl();
            if (cur.len > 0 && !std.mem.eql(u8, cur, prev_url_buf[0..prev_url_len])) {
                final_url = cur;
            }
        }
        _.setUrlInternal(final_url);
        _.current_title_len = 0;
        if (_.endpoint.transport_fn != null && std.mem.eql(u8, opts.wait_until, "networkidle")) {
            _.waitForLoadStateWithTimeout("networkidle", opts.timeout_ms) catch |we| {
                if (we == PlaywrightError.Timeout) return PlaywrightError.Timeout;
            };
        }

        const duped = unsafe { _.allocator.dupe(u8, final_url) } catch return PlaywrightError.OutOfMemory;
        _.history.append(_.allocator, duped) catch {
            unsafe { _.allocator.free(duped); }
            return PlaywrightError.OutOfMemory;
        };
        _.history_idx = _.history.items.len - 1;

        // Ensure navigation request is recorded and linked (even for data:/about:blank URLs)
        let matched_req: (*Request)? = null;
        let rqi: usize = _.recorded_requests.items.len;
        while (rqi > prev_req_count) {
            rqi -= 1;
            const rq = _.recorded_requests.items[rqi];
            if (std.mem.eql(u8, rq.url, final_url) || std.mem.eql(u8, rq.url, nav_url)) {
                matched_req = rq;
                break;
            }
        }
        if (matched_req == null && _.recorded_requests.items.len > prev_req_count) {
            matched_req = _.recorded_requests.items[_.recorded_requests.items.len - 1];
        }
        if (matched_req == null) {
            const nrq_opt = unsafe { _.allocator.create(Request) } catch null;
            if (nrq_opt != null) {
                let rq = nrq_opt.?;
                const u_s = _.intern(final_url) catch _.cachedUrl();
                rq.* = Request{
                    url: u_s,
                    method: "GET",
                    resource_type: "document",
                    is_navigation_request: true,
                };
                _.recorded_requests.append(_.allocator, rq) catch {
                    unsafe { _.allocator.destroy(rq); }
                };
                if (_.recorded_requests.items.len > 0) {
                    matched_req = _.recorded_requests.items[_.recorded_requests.items.len - 1];
                }
            }
        }

        let out_resp = Response{
            url: _.cachedUrl(),
            status: out_status,
            status_text: out_status_text,
            headers_json: out_headers,
            body_bytes: out_body,
            ok: out_status >= 200 && out_status < 300,
            request_ptr: matched_req,
        };

        if (matched_resp == null) {
            const nrp_opt = unsafe { _.allocator.create(Response) } catch null;
            if (nrp_opt != null) {
                let rp = nrp_opt.?;
                rp.* = out_resp;
                _.recorded_responses.append(_.allocator, rp) catch {
                    unsafe { _.allocator.destroy(rp); }
                };
                if (_.recorded_responses.items.len > 0) {
                    matched_resp = _.recorded_responses.items[_.recorded_responses.items.len - 1];
                }
            }
        } else {
            let mr = matched_resp.?;
            if (mr.request_ptr == null) {
                mr.request_ptr = matched_req;
            }
        }

        if (_.endpoint.transport_fn != null && out_body.len == 0) {
            if (rq := matched_req) {
                if (rq.cdp_request_id.len > 0) {
                    let rb_pbuf: [256]u8 = undefined;
                    if (rb_params := std.fmt.bufPrint(&rb_pbuf, "{{\"requestId\":\"{s}\"}}", .{rq.cdp_request_id}) catch null) {
                        const rb_res = _.sendCdp("Network.getResponseBody", rb_params) catch "";
                        if (raw_b := CdpFrameScanner.extractTopLevelField(rb_res, "body", true)) {
                            const is_b64 = if (bf := CdpFrameScanner.extractTopLevelField(rb_res, "base64Encoded", false)) std.mem.eql(u8, bf, "true") else false;
                            if (is_b64 && raw_b.len > 0) {
                                if (dec_len := std.base64.standard.Decoder.calcSizeForSlice(raw_b) catch null) {
                                    if (dec_buf := unsafe { _.allocator.alloc(u8, dec_len) } catch null) {
                                        let dec_ok = true;
                                        std.base64.standard.Decoder.decode(dec_buf, raw_b) catch {
                                            dec_ok = false;
                                        };
                                        if (dec_ok) {
                                            _.owned_strings.append(_.allocator, dec_buf) catch {};
                                            out_body = dec_buf;
                                        } else {
                                            unsafe { _.allocator.free(dec_buf); }
                                        }
                                    }
                                }
                            } else if (raw_b.len > 0) {
                                const unesc_b = Page.unescapeBindingPayload(_.allocator, raw_b);
                                if (unesc_b.len > 0) {
                                    _.owned_strings.append(_.allocator, unesc_b) catch {};
                                    out_body = unesc_b;
                                }
                            }
                            if (out_body.len > 0) {
                                out_resp.body_bytes = out_body;
                                if (mr := matched_resp) {
                                    mr.body_bytes = out_body;
                                }
                                rq.request_sizes.response_body_size = out_body.len as i64;
                            }
                        }
                    }
                }
            }
        }

        if (rq := matched_req) {
            if (rq.response_ptr == null) {
                rq.response_ptr = matched_resp;
            }
            if (rq.request_sizes.response_headers_size == 0 && out_headers.len > 0) {
                rq.request_sizes.response_headers_size = out_headers.len as i64;
            }
            if (rq.request_sizes.response_body_size == 0) {
                if (out_body.len > 0) {
                    rq.request_sizes.response_body_size = out_body.len as i64;
                } else if (cl_str := findHeaderInJson(out_headers, "content-length")) {
                    if (cl_val := CdpFrameScanner.parseFastI64(cl_str)) {
                        if (cl_val > 0) rq.request_sizes.response_body_size = cl_val;
                    }
                } else if (std.mem.startsWith(u8, nav_url, "data:")) {
                    if (comma := std.mem.indexOfScalar(u8, nav_url, ',')) {
                        if (nav_url.len > comma + 1) {
                            rq.request_sizes.response_body_size = (nav_url.len - comma - 1) as i64;
                        }
                    }
                }
            }
        }

        return out_resp;
    }

    pub fn reload(*_): Response!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        * = _.sendCdp("Page.reload", "{}")?;
        return Response{
            url: _.cachedUrl(),
            status: 200,
            status_text: "OK",
            ok: true,
        };
    }

    fn navigateHistoryDelta(*_, delta: i64): Response?!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const hist_res = _.sendCdp("Page.getNavigationHistory", "{}") catch "{}";
        if (cur_str := CdpFrameScanner.extractTopLevelField(hist_res, "currentIndex", false)) {
            if (cur_idx := CdpFrameScanner.parseFastI64(cur_str)) {
                const target_idx = cur_idx + delta;
                if (target_idx < 0) return null;
                if (entries_arr := CdpFrameScanner.extractTopLevelField(hist_res, "entries", false)) {
                    if (entries_arr.len >= 2 && entries_arr[0] == '[') {
                        let idx: i64 = 0;
                        let i: usize = 1;
                        while (i < entries_arr.len) {
                            while (i < entries_arr.len && entries_arr[i] != '{' && entries_arr[i] != ']') : (i += 1) {}
                            if (i >= entries_arr.len || entries_arr[i] == ']') break;
                            const obj_start = i;
                            let depth: usize = 0;
                            let in_str = false;
                            let esc = false;
                            while (i < entries_arr.len) : (i += 1) {
                                const ch = entries_arr[i];
                                if (in_str) {
                                    if (esc) {
                                        esc = false;
                                    } else if (ch == '\\') {
                                        esc = true;
                                    } else if (ch == '"') {
                                        in_str = false;
                                    }
                                } else {
                                    if (ch == '"') {
                                        in_str = true;
                                    } else if (ch == '{') {
                                        depth += 1;
                                    } else if (ch == '}') {
                                        if (depth > 0) depth -= 1;
                                        if (depth == 0) {
                                            i += 1;
                                            break;
                                        }
                                    }
                                }
                            }
                            if (idx == target_idx) {
                                const entry_obj = entries_arr[obj_start..i];
                                if (id_str := CdpFrameScanner.extractTopLevelField(entry_obj, "id", false)) {
                                    if (entry_id := CdpFrameScanner.parseFastI64(id_str)) {
                                        let pbuf: [64]u8 = undefined;
                                        const params = std.fmt.bufPrint(&pbuf, "{{\"entryId\":{d}}}", .{entry_id}) catch return PlaywrightError.BufferTooSmall;
                                        const _nav = _.sendCdp("Page.navigateToHistoryEntry", params)?;
                                        * = _nav;
                                        if (u := CdpFrameScanner.extractTopLevelField(entry_obj, "url", true)) {
                                            _.setUrlInternal(u);
                                        }
                                        _.current_title_len = 0;
                                        return Response{
                                            url: _.cachedUrl(),
                                            status: 200,
                                            status_text: "OK",
                                            ok: true,
                                        };
                                    }
                                }
                                return null;
                            }
                            idx += 1;
                        }
                        return null;
                    }
                }
            }
        }

        // Offline mock fallback using local history list
        if (delta < 0) {
            if (_.history.items.len == 0 || _.history_idx == 0) return null;
            _.history_idx -= 1;
        } else {
            if (_.history_idx + 1 >= _.history.items.len) return null;
            _.history_idx += 1;
        }
        _.setUrlInternal(_.history.items[_.history_idx]);
        const _fb = _.sendCdp("Page.navigateToHistoryEntry", "{}")?;
        * = _fb;
        return Response{
            url: _.cachedUrl(),
            status: 200,
            status_text: "OK",
            ok: true,
        };
    }

    pub fn goBack(*_): Response?!PlaywrightError {
        return _.navigateHistoryDelta(-1);
    }

    pub fn goForward(*_): Response?!PlaywrightError {
        return _.navigateHistoryDelta(1);
    }

    static fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void!PlaywrightError {
        const hex = "0123456789abcdef";
        for (b of s) {
            if (b == '"' || b == '\\') {
                out.append(alloc, '\\') catch return PlaywrightError.OutOfMemory;
                out.append(alloc, b) catch return PlaywrightError.OutOfMemory;
            } else if (b == '\n') {
                out.appendSlice(alloc, "\\n") catch return PlaywrightError.OutOfMemory;
            } else if (b == '\r') {
                out.appendSlice(alloc, "\\r") catch return PlaywrightError.OutOfMemory;
            } else if (b == '\t') {
                out.appendSlice(alloc, "\\t") catch return PlaywrightError.OutOfMemory;
            } else if (b < 0x20) {
                out.appendSlice(alloc, "\\u00") catch return PlaywrightError.OutOfMemory;
                out.append(alloc, hex[(b >> 4) & 0x0f]) catch return PlaywrightError.OutOfMemory;
                out.append(alloc, hex[b & 0x0f]) catch return PlaywrightError.OutOfMemory;
            } else {
                out.append(alloc, b) catch return PlaywrightError.OutOfMemory;
            }
        }
    }

    pub fn setContent(*_, html: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (_.endpoint.transport_fn != null) {
            _.ensurePageEventListeners();
        }
        _.html_content.clearRetainingCapacity();
        _.html_content.appendSlice(_.allocator, html) catch return PlaywrightError.OutOfMemory;
        _.current_title_len = 0;

        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(_.allocator);
        buf.appendSlice(_.allocator, "{\"frameId\":\"") catch return PlaywrightError.OutOfMemory;
        Page.appendJsonEscaped(_.allocator, &buf, _.target_id)?;
        buf.appendSlice(_.allocator, "\",\"html\":\"") catch return PlaywrightError.OutOfMemory;
        Page.appendJsonEscaped(_.allocator, &buf, html)?;
        buf.appendSlice(_.allocator, "\"}") catch return PlaywrightError.OutOfMemory;

        const _res = _.sendCdp("Page.setDocumentContent", buf.items)?;
        * = _res;
    }

    pub fn content(): []const u8 {
        return _.html_content.items;
    }

    pub fn evaluate(*_, expression: []const u8): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (_.endpoint.transport_fn != null && _.endpoint.total_received > 0) {
            _.ensurePageEventListeners();
        }
        if (expression.len <= 1024) {
            let params_buf: [2048]u8 = undefined;
            const req = RuntimeDomain.evaluate(
                _.endpoint.next_id,
                _.session_id,
                RuntimeEvaluateParams{
                    expression: expression,
                    return_by_value: true,
                    await_promise: true,
                },
                &params_buf,
            ) catch return PlaywrightError.BufferTooSmall;
            return _.sendCdp(req.method, req.params_json);
        }
        const dyn_params = unsafe { _.allocator.alloc(u8, expression.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { _.allocator.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expression,
                return_by_value: true,
                await_promise: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        return _.sendCdp(req.method, req.params_json);
    }

    pub fn evaluateHandle(*_, expression: []const u8): JSHandle!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (_.endpoint.transport_fn != null && _.endpoint.total_received > 0) {
            _.ensurePageEventListeners();
        }
        const trimmed = std.mem.trim(u8, expression, " \t\r\n");
        const is_fn_expr = std.mem.startsWith(u8, trimmed, "() =>")
            || std.mem.startsWith(u8, trimmed, "()=>")
            || std.mem.startsWith(u8, trimmed, "async () =>")
            || std.mem.startsWith(u8, trimmed, "async ()=>")
            || std.mem.startsWith(u8, trimmed, "function(")
            || std.mem.startsWith(u8, trimmed, "function (")
            || std.mem.startsWith(u8, trimmed, "async function(")
            || std.mem.startsWith(u8, trimmed, "async function (");
        let wrapped_buf = OwnedBytes.init(_.allocator);
        let eval_expr: []const u8 = expression;
        if (is_fn_expr) {
            wrapped_buf.appendSlice("(() => { const __fn = (") catch return PlaywrightError.OutOfMemory;
            wrapped_buf.appendSlice(expression) catch return PlaywrightError.OutOfMemory;
            wrapped_buf.appendSlice("); return typeof __fn === 'function' ? __fn() : __fn; })()") catch return PlaywrightError.OutOfMemory;
            eval_expr = wrapped_buf.items;
        }
        const dyn_params = unsafe { _.allocator.alloc(u8, eval_expr.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { _.allocator.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: eval_expr,
                return_by_value: false,
                await_promise: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.sendCdp(req.method, req.params_json)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
        }
        return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, "{\"type\":\"undefined\"}");
    }

    pub fn evaluateWithHandle(*_, expression: []const u8, handle: JSHandle): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (_.endpoint.transport_fn != null && _.endpoint.total_received > 0) {
            _.ensurePageEventListeners();
        }
        if (handle.disposed) return PlaywrightError.ProtocolError;

        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(_.allocator);

        const oid = handle.objectId();
        let res: []const u8 = "";
        if (oid.len == 0) {
            const prim_raw = handle.primitiveJson();
            const prim_expr = if (prim_raw.len > 0) prim_raw else "undefined";
            let expr_buf = OwnedBytes.init(_.allocator);
            expr_buf.appendSlice("(() => { const __arg = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(prim_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice("); const __fn = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(expression) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice("); return typeof __fn === 'function' ? __fn(__arg) : __fn; })()") catch return PlaywrightError.OutOfMemory;

            pbuf.appendSlice(_.allocator, "{\"expression\":\"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &pbuf, expr_buf.items);
            pbuf.appendSlice(_.allocator, "\",\"returnByValue\":true,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            res = _.sendCdp("Runtime.evaluate", pbuf.items)?;
        } else {
            pbuf.appendSlice(_.allocator, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &pbuf, oid);
            pbuf.appendSlice(_.allocator, "\",\"functionDeclaration\":\"function(arg) { const __fn = (") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &pbuf, expression);
            pbuf.appendSlice(_.allocator, "); return typeof __fn === 'function' ? __fn.call(this, arg) : __fn; }\",\"arguments\":[{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(_.allocator, &pbuf, oid);
            pbuf.appendSlice(_.allocator, "\"}],\"returnByValue\":true,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            res = _.sendCdp("Runtime.callFunctionOn", pbuf.items)?;
        }

        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        return res;
    }

    pub fn querySelector(*_, selector: []const u8): (ElementHandle?)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(selector, "return el;", &js_buf)?;
        const h = _.evaluateHandle(expr)?;
        return h.asElement();
    }

    pub fn querySelectorWithOptions(*_, selector: []const u8, opts: StrictOptions): (ElementHandle?)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (opts.strict) {
            const cnt = _.locator(selector).count()?;
            if (cnt > 1) return PlaywrightError.ProtocolError;
        }
        return _.querySelector(selector);
    }

    pub fn onRequest(*_, handler: RequestEventFn, ctx: usize) {
        _.on_request_cb = handler;
        _.on_request_ctx = ctx;
        _.enableNetworkRecording();
    }

    pub fn onRequestFinished(*_, handler: RequestEventFn, ctx: usize) {
        _.on_request_finished_cb = handler;
        _.on_request_finished_ctx = ctx;
        _.enableNetworkRecording();
    }

    pub fn onFrameAttached(*_, handler: FrameEventFn, ctx: usize) {
        _.on_frame_attached_cb = handler;
        _.on_frame_attached_ctx = ctx;
    }

    static fn extractEvalValue(alloc: std.mem.Allocator, res: []const u8): ([]u8)!PlaywrightError {
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return Page.unescapeEvalJsonStr(alloc, val);
            }
            if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return unsafe { alloc.dupe(u8, raw_val) } catch return PlaywrightError.OutOfMemory;
            }
            if (st := CdpFrameScanner.extractTopLevelField(result_obj, "subtype", true)) {
                if (std.mem.eql(u8, st, "null")) {
                    return unsafe { alloc.dupe(u8, "null") } catch return PlaywrightError.OutOfMemory;
                }
            }
            if (tp := CdpFrameScanner.extractTopLevelField(result_obj, "type", true)) {
                if (std.mem.eql(u8, tp, "undefined")) {
                    return unsafe { alloc.dupe(u8, "undefined") } catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return unsafe { alloc.dupe(u8, res) } catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluateWithHandles(*_, alloc: std.mem.Allocator, expression: []const u8, handles: []const JSHandle): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (handles.len == 0) {
            const raw = _.evaluate(expression)?;
            return Page.extractEvalValue(alloc, raw);
        }
        let obj_id: []const u8 = "";
        for (h of handles) {
            if (h.object_id_len > 0) {
                obj_id = h.objectId();
                break;
            }
        }
        if (obj_id.len > 0) {
            if (handles.len == 1) {
                const raw = _.evaluateWithHandle(expression, handles[0])?;
                return Page.extractEvalValue(alloc, raw);
            }
            let pbuf: std.ArrayList(u8) = .empty;
            defer pbuf.deinit(alloc);
            pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(alloc, &pbuf, obj_id);
            pbuf.appendSlice(alloc, "\",\"functionDeclaration\":\"function(...args) { const __fn = (") catch return PlaywrightError.OutOfMemory;
            Page.appendJsonEscapedStr(alloc, &pbuf, expression);
            pbuf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn(...args) : __fn; }\",\"arguments\":[") catch return PlaywrightError.OutOfMemory;
            let i: usize = 0;
            while (i < handles.len) : (i += 1) {
                if (i > 0) pbuf.append(alloc, ',') catch return PlaywrightError.OutOfMemory;
                if (handles[i].object_id_len > 0) {
                    pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
                    Page.appendJsonEscapedStr(alloc, &pbuf, handles[i].objectId());
                    pbuf.appendSlice(alloc, "\"}") catch return PlaywrightError.OutOfMemory;
                } else {
                    const pj = handles[i].primitiveJson();
                    if (pj.len == 0 || std.mem.eql(u8, pj, "undefined")) {
                        pbuf.appendSlice(alloc, "{\"unserializableValue\":\"undefined\"}") catch return PlaywrightError.OutOfMemory;
                    } else {
                        pbuf.appendSlice(alloc, "{\"value\":") catch return PlaywrightError.OutOfMemory;
                        pbuf.appendSlice(alloc, pj) catch return PlaywrightError.OutOfMemory;
                        pbuf.append(alloc, '}') catch return PlaywrightError.OutOfMemory;
                    }
                }
            }
            pbuf.appendSlice(alloc, "],\"returnByValue\":true,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            const res = _.sendCdp("Runtime.callFunctionOn", pbuf.items)?;
            return Page.extractEvalValue(alloc, res);
        }
        // All primitive handles: invoke expression directly with primitive arguments
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "((...args) => { const __fn = (") catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(alloc, expression) catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn(...args) : __fn; })(") catch return PlaywrightError.OutOfMemory;
        let i: usize = 0;
        while (i < handles.len) : (i += 1) {
            if (i > 0) js_buf.append(alloc, ',') catch return PlaywrightError.OutOfMemory;
            const pj = handles[i].primitiveJson();
            js_buf.appendSlice(alloc, if (pj.len > 0) pj else "undefined") catch return PlaywrightError.OutOfMemory;
        }
        js_buf.append(alloc, ')') catch return PlaywrightError.OutOfMemory;
        const raw = _.evaluate(js_buf.items)?;
        return Page.extractEvalValue(alloc, raw);
    }

    pub fn evaluateWithJsonArg(*_, alloc: std.mem.Allocator, expression: []const u8, json_arg: []const u8): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        _.ensurePageEventListeners();
        let js_buf = OwnedBytes.init(alloc);
        js_buf.appendSlice("(async () => { const __arg = ") catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(if (json_arg.len > 0) json_arg else "undefined") catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice("; const __fn = (") catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(expression) catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice("); const __v = await (typeof __fn === 'function' ? __fn(__arg) : __fn); return typeof __v === 'string' ? __v : JSON.stringify(__v); })()") catch return PlaywrightError.OutOfMemory;
        const raw = _.evaluate(js_buf.items)?;
        return Page.extractEvalValue(alloc, raw);
    }

    pub fn querySelectorAll(*_, alloc: std.mem.Allocator, selector: []const u8): ([]ElementHandle)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(selector, "return els;", &js_buf)?;
        const arr_handle = _.evaluateHandle(expr)?;
        const props = arr_handle.getProperties(alloc)?;
        defer {
            for (p of props) {
                unsafe { alloc.free(p.name); }
            }
            unsafe { alloc.free(props); }
        }
        let out: std.ArrayList(ElementHandle) = .empty;
        errdefer out.deinit(alloc);
        for (p of props) {
            if (el := p.value.asElement()) {
                out.append(alloc, el) catch return PlaywrightError.OutOfMemory;
            }
        }
        return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
    }

    pub fn evalOnSelector(*_, alloc: std.mem.Allocator, selector: []const u8, expression: []const u8): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector).first();
        return loc.evaluate(alloc, expression);
    }

    pub fn evalOnSelectorAll(*_, alloc: std.mem.Allocator, selector: []const u8, expression: []const u8): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.evaluateAll(alloc, expression);
    }

    pub fn locator(selector: []const u8): Locator {
        return Locator.init(_.endpoint, _.session_id, selector, _.default_timeout_ms);
    }

    pub fn getByRole(role: []const u8, opts: ByRoleOptions): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileRole(role, opts, &buf) catch role;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn getByText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileText(text, exact, &buf) catch text;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn getByLabel(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileLabel(text, exact, &buf) catch text;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn getByPlaceholder(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compilePlaceholder(text, exact, &buf) catch text;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn getByAltText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileAltText(text, exact, &buf) catch text;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn getByTitle(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTitle(text, exact, &buf) catch text;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn getByTestId(test_id: []const u8): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTestId(test_id, &buf) catch test_id;
        return Locator.init(_.endpoint, _.session_id, compiled, _.default_timeout_ms);
    }

    pub fn click(*_, selector: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        _.ensurePageEventListeners();
        if (_.locator_handlers.items.len > 0) {
            * = _.runLocatorHandlersChecked()?;
        }
        const loc = _.locator(selector);
        loc.click()?;
    }

    pub fn clickWithOptions(*_, selector: []const u8, opts: ClickOptions): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        _.ensurePageEventListeners();
        if (!opts.force && _.locator_handlers.items.len > 0) {
            * = _.runLocatorHandlersChecked()?;
        }
        if (hook := opts.before_pointer_action_hook) {
            hook(opts.hook_ctx);
        }
        const prev_url = _.cachedUrl();
        const loc = _.locator(selector);
        const _rep = loc.clickWithOptions(ActionabilityOptions{
            timeout_ms: opts.timeout_ms,
            force: opts.force,
            strict: opts.strict,
            after_pointer_action_hook: opts.after_pointer_action_hook,
            hook_ctx: opts.hook_ctx,
        })?;
        * = _rep;
        if (!opts.no_wait_after && _.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null) {
            const _hb = _.sendCdp("Runtime.evaluate", "{\"expression\":\"window.location.href\",\"returnByValue\":true}") catch "";
            let nav_url: []const u8 = _.cachedUrl();
            if (robj := CdpFrameScanner.extractTopLevelField(_hb, "result", false)) {
                if (hv := CdpFrameScanner.extractTopLevelField(robj, "value", true)) {
                    if (hv.len > 0) {
                        nav_url = hv;
                        if (!std.mem.eql(u8, hv, prev_url)) {
                            _.setUrlInternal(hv);
                        }
                    }
                }
            }
            if (nav_url.len > 0 && !std.mem.eql(u8, nav_url, prev_url) && std.mem.indexOf(u8, getGlobalCallLog(), "navigated to \"") == null) {
                let nbuf: [512]u8 = undefined;
                if (nline := std.fmt.bufPrint(&nbuf, "navigated to \"{s}\"", .{nav_url}) catch null) {
                    recordCallLogLine(nline);
                }
            }
        }
    }

    pub fn lastCallLog(): []const u8 {
        return getGlobalCallLog();
    }

    pub fn dblclick(*_, selector: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.dblclick()?;
    }

    pub fn hover(*_, selector: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        if (_.endpoint.transport_fn != null) {
            if (bbox := loc.boundingBox() catch null) {
                if (bbox.width > 0.0 && bbox.height > 0.0) {
                    const cx = bbox.x + bbox.width / 2.0;
                    const cy = bbox.y + bbox.height / 2.0;
                    let m = _.mouse();
                    m.move(cx, cy)?;
                    return;
                }
            }
        }
        loc.hover()?;
    }

    pub fn hoverWithOptions(*_, selector: []const u8, opts: StrictOptions): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.hoverWithOptions(ActionabilityOptions{
            timeout_ms: opts.timeout_ms,
            strict: opts.strict,
        })?;
    }

    pub fn tap(*_, selector: []const u8): void!PlaywrightError {
        * = _.evalSelectorAction(selector, "if (!el) return false; el.dispatchEvent(new Event('touchstart', {bubbles:true})); el.dispatchEvent(new Event('touchend', {bubbles:true})); el.click(); return true;")?;
    }

    pub fn fill(*_, selector: []const u8, value: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.fill(value)?;
    }

    pub fn fillWithOptions(*_, selector: []const u8, value: []const u8, opts: StrictOptions): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.fillWithOptions(value, opts)?;
    }

    pub fn typeText(*_, selector: []const u8, text: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.waitFor(.{ timeout_ms: _.default_timeout_ms })?;
        const _fres = _.evalSelectorAction(selector, "if (!el) return false; if (typeof el.focus === 'function') el.focus(); if (typeof el.setSelectionRange === 'function' && typeof el.value === 'string') { const n = el.value.length; try { el.setSelectionRange(n, n); } catch(_) {} } return true;")?;
        * = _fres;
        _.keyboard().typeText(text)?;
    }

    pub fn keyboard(*_): PageKeyboard {
        return PageKeyboard.initWithModifiers(_.endpoint, _.session_id, &_.keyboard_modifiers);
    }

    pub fn mouse(*_): PageMouse {
        return PageMouse.initWithState(_.endpoint, _.session_id, &_.keyboard_modifiers, &_.mouse_x, &_.mouse_y);
    }

    pub fn frameLocator(*_, selector: []const u8): FrameLocator {
        return FrameLocator.init(_.endpoint, _.session_id, selector, _.default_timeout_ms);
    }

    pub fn press(*_, selector: []const u8, key: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const _fres = _.evalSelectorAction(selector, "if (!el) return false; if (typeof el.focus === 'function') el.focus(); return true;") catch "";
        * = _fres;
        const loc = _.locator(selector);
        loc.press(key)?;
    }

    pub fn check(*_, selector: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.check()?;
    }

    pub fn uncheck(*_, selector: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.uncheck()?;
    }

    pub fn selectOption(*_, selector: []const u8, value: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.selectOption(value)?;
    }

    pub fn focus(*_, selector: []const u8): void!PlaywrightError {
        * = _.evalSelectorAction(selector, "if (!el) return false; el.focus(); return true;")?;
    }

    pub fn dispatchEvent(*_, selector: []const u8, event_type: []const u8, event_init_json: []const u8): void!PlaywrightError {
        let action_buf: [512]u8 = undefined;
        const init_arg = if (event_init_json.len > 0) event_init_json else "{}";
        const action = std.fmt.bufPrint(
            &action_buf,
            "if (!el) return false; el.dispatchEvent(new CustomEvent('{s}', {s})); return true;",
            .{ event_type, init_arg },
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evalSelectorAction(selector, action)?;
        * = res;
    }

    pub fn dispatchEventWithOptions(
        *_,
        selector: []const u8,
        event_type: []const u8,
        event_init_json: []const u8,
        opts: StrictOptions,
    ): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.dispatchEventWithOptions(event_type, event_init_json, opts)?;
    }

    pub fn dragAndDrop(*_, source_selector: []const u8, target_selector: []const u8): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (source_selector.len == 0 || target_selector.len == 0) return PlaywrightError.InvalidSelector;
        let js_buf: [2048]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &js_buf,
            "(() => {{ const s = document.querySelector('{s}'); const t = document.querySelector('{s}'); if (!s || !t) return false; const dt = new DataTransfer(); s.dispatchEvent(new DragEvent('dragstart', {{bubbles:true,cancelable:true,dataTransfer:dt}})); t.dispatchEvent(new DragEvent('dragenter', {{bubbles:true,cancelable:true,dataTransfer:dt}})); t.dispatchEvent(new DragEvent('dragover', {{bubbles:true,cancelable:true,dataTransfer:dt}})); t.dispatchEvent(new DragEvent('drop', {{bubbles:true,cancelable:true,dataTransfer:dt}})); s.dispatchEvent(new DragEvent('dragend', {{bubbles:true,cancelable:true,dataTransfer:dt}})); return true; }})()",
            .{ source_selector, target_selector },
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evaluate(expr)?;
        * = res;
    }

    pub fn drop(*_, source_selector: []const u8, target_selector: []const u8): void!PlaywrightError {
        return _.dragAndDrop(source_selector, target_selector);
    }

    pub fn innerHTML(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction(selector, "return el ? (el.innerHTML || '') : '';")?;
        return Page.extractEvalString(alloc, res);
    }

    pub fn innerText(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.innerText(alloc);
    }

    pub fn textContent(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.textContent(alloc);
    }

    pub fn textContentWithOptions(
        *_,
        alloc: std.mem.Allocator,
        selector: []const u8,
        opts: StrictOptions,
    ): ([]u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.textContentWithOptions(alloc, opts);
    }

    pub fn inputValue(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction(selector, "return el ? (el.value || '') : '';")?;
        return Page.extractEvalString(alloc, res);
    }

    pub fn getAttribute(*_, alloc: std.mem.Allocator, selector: []const u8, attr_name: []const u8): (([]u8)?)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.getAttribute(alloc, attr_name);
    }

    pub fn getAttributeWithOptions(
        *_,
        alloc: std.mem.Allocator,
        selector: []const u8,
        attr_name: []const u8,
        opts: StrictOptions,
    ): (([]u8)?)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.getAttributeWithOptions(alloc, attr_name, opts);
    }

    pub fn isChecked(*_, selector: []const u8): bool!PlaywrightError {
        const res = _.evalSelectorAction(selector, "if (!el || el.nodeType !== 1) throw new Error('Not an element'); const tag = (el.tagName || '').toUpperCase(); const tp = (el.type || '').toLowerCase(); if (tag === 'INPUT' && (tp === 'checkbox' || tp === 'radio')) return Boolean(el.checked); if (tag === 'OPTION') return Boolean(el.selected); const aria = el.getAttribute && el.getAttribute('aria-checked'); if (aria === 'true' || aria === 'false' || aria === 'mixed') return aria === 'true'; const role = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); if (role === 'checkbox' || role === 'radio' || role === 'switch' || role === 'menuitemcheckbox' || role === 'menuitemradio' || role === 'option' || role === 'treeitem') return aria === 'true'; throw new Error('Not a checkbox or radio button');")?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        return Page.extractEvalBool(res, false);
    }

    pub fn isDisabled(*_, selector: []const u8): bool!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.isDisabled();
    }

    pub fn isEditable(*_, selector: []const u8): bool!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.isEditable();
    }

    pub fn isEnabled(*_, selector: []const u8): bool!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.isEnabled();
    }

    pub fn isHidden(*_, selector: []const u8): bool!PlaywrightError {
        const visible = _.isVisible(selector)?;
        return !visible;
    }

    pub fn isVisible(*_, selector: []const u8): bool!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.isVisibleWithStrict(false);
    }

    pub fn waitForSelector(*_, selector: []const u8, opts: WaitForOptions): Locator!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.waitFor(WaitForOptions{
            state: opts.state,
            timeout_ms: opts.timeout_ms,
            strict: opts.strict orelse false,
        })?;
        return loc;
    }

    pub fn emitEvent(*_, event_name: []const u8, payload: []const u8): void!PlaywrightError {
        const n = _.intern(event_name)?;
        const p = _.intern(payload)?;
        _.pending_events.append(_.allocator, PageEventRecord{
            name: n,
            payload: p,
        }) catch return PlaywrightError.OutOfMemory;
    }

    static fn onCdpFrameNavigated(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        if (frame_obj := CdpFrameScanner.extractTopLevelField(ev.params_json, "frame", false)) {
            const has_parent = CdpFrameScanner.extractTopLevelField(frame_obj, "parentId", true) != null;
            if (!has_parent) {
                self.workers_list.clearRetainingCapacity();
                if (new_url := CdpFrameScanner.extractTopLevelField(frame_obj, "url", true)) {
                    if (new_url.len > 0) {
                        self.setUrlInternal(new_url);
                        let nbuf: [512]u8 = undefined;
                        if (nline := std.fmt.bufPrint(&nbuf, "navigated to \"{s}\"", .{new_url}) catch null) {
                            recordCallLogLine(nline);
                        }
                    }
                }
            }
        }
        self.emitEvent("framenavigated", ev.params_json) catch {};
    }

    static fn onCdpNavigatedWithinDocument(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        if (new_url := CdpFrameScanner.extractTopLevelField(ev.params_json, "url", true)) {
            if (new_url.len > 0) {
                self.setUrlInternal(new_url);
                let nbuf: [512]u8 = undefined;
                if (nline := std.fmt.bufPrint(&nbuf, "navigated to \"{s}\"", .{new_url}) catch null) {
                    recordCallLogLine(nline);
                }
            }
        }
        self.emitEvent("framenavigated", ev.params_json) catch {};
    }

    static fn onCdpLoadEventFired(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        self.emitEvent("load", ev.params_json) catch {};
    }

    static fn onCdpDomContentLoaded(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        self.emitEvent("domcontentloaded", ev.params_json) catch {};
    }

    static fn onCdpConsoleApiCalled(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        self.emitEvent("console", ev.params_json) catch {};
    }

    static fn onCdpPopupEvent(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        self.emitEvent("popup", ev.params_json) catch {};
    }

    static fn onCdpFileChooserOpened(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        self.emitEvent("filechooser", ev.params_json) catch {};
    }

    static fn onCdpTargetAttached(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        const sid = CdpFrameScanner.extractTopLevelField(ev.params_json, "sessionId", true) orelse "";
        if (tinfo := CdpFrameScanner.extractTopLevelField(ev.params_json, "targetInfo", false)) {
            const ttype = CdpFrameScanner.extractTopLevelField(tinfo, "type", true) orelse "";
            if (std.mem.eql(u8, ttype, "worker") || std.mem.eql(u8, ttype, "service_worker") || std.mem.eql(u8, ttype, "shared_worker")) {
                const turl = CdpFrameScanner.extractTopLevelField(tinfo, "url", true) orelse "";
                const tid = CdpFrameScanner.extractTopLevelField(tinfo, "targetId", true) orelse "";
                const u_int = self.intern(turl) catch "";
                const tid_int = self.intern(tid) catch "";
                const sid_int = self.intern(sid) catch "";
                if (sid.len > 0 && !self.endpoint.hasActiveSession(sid)) {
                    self.endpoint.createSession(sid, ttype, tid, self.session_id) catch {};
                    if (sid_int.len > 0) {
                        self.endpoint.onEvent("Runtime.consoleAPICalled", sid_int, Page.onCdpConsoleApiCalled, ctx) catch {};
                        if (self.fetch_enabled) {
                            self.endpoint.onEvent("Fetch.requestPaused", sid_int, Page.onFetchRequestPaused, ctx) catch {};
                        }
                    }
                    if (self.endpoint.transport_fn != null) {
                        let wfbuf: [512]u8 = undefined;
                        const _wr = self.endpoint.sendCommand(sid, "Runtime.enable", "{}", &wfbuf) catch 0;
                        * = _wr;
                        if (self.fetch_enabled) {
                            let wfbuf2: [512]u8 = undefined;
                            const _wf = self.endpoint.sendCommand(sid, "Fetch.enable", "{\"patterns\":[{\"urlPattern\":\"*\"}]}", &wfbuf2) catch 0;
                            * = _wf;
                        }
                    }
                }
                self.workers_list.append(self.allocator, WorkerInfo{
                    url: u_int,
                    target_id: tid_int,
                    session_id: sid_int,
                    endpoint: self.endpoint,
                }) catch {};
                self.emitEvent("worker", ev.params_json) catch {};
            }
        }
    }

    static fn onCdpTargetDetached(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.closed) return;
        const sid = CdpFrameScanner.extractTopLevelField(ev.params_json, "sessionId", true) orelse "";
        const tid = CdpFrameScanner.extractTopLevelField(ev.params_json, "targetId", true) orelse "";
        let i: usize = 0;
        while (i < self.workers_list.items.len) {
            const w = self.workers_list.items[i];
            const match_sid = sid.len > 0 && std.mem.eql(u8, w.session_id, sid);
            const match_tid = tid.len > 0 && std.mem.eql(u8, w.target_id, tid);
            if (match_sid || match_tid) {
                * = self.workers_list.orderedRemove(i);
                self.emitEvent("workerclosed", ev.params_json) catch {};
            } else {
                i += 1;
            }
        }
    }

    fn ensurePageEventListeners(*_) {
        if (_.page_events_subscribed || _.endpoint.state != CdpConnectionState.Connected) return;
        _.page_events_subscribed = true;
        const self_ptr = unsafe { @intFromPtr(_) };
        _.endpoint.onEvent("Page.frameNavigated", _.session_id, Page.onCdpFrameNavigated, self_ptr) catch {};
        _.endpoint.onEvent("Page.navigatedWithinDocument", _.session_id, Page.onCdpNavigatedWithinDocument, self_ptr) catch {};
        _.endpoint.onEvent("Page.loadEventFired", _.session_id, Page.onCdpLoadEventFired, self_ptr) catch {};
        _.endpoint.onEvent("Page.domContentEventFired", _.session_id, Page.onCdpDomContentLoaded, self_ptr) catch {};
        _.endpoint.onEvent("Runtime.consoleAPICalled", _.session_id, Page.onCdpConsoleApiCalled, self_ptr) catch {};
        _.endpoint.onEvent("Page.windowOpen", _.session_id, Page.onCdpPopupEvent, self_ptr) catch {};
        _.endpoint.onEvent("Target.targetCreated", "", Page.onCdpPopupEvent, self_ptr) catch {};
        _.endpoint.onEvent("Page.fileChooserOpened", _.session_id, Page.onCdpFileChooserOpened, self_ptr) catch {};
        _.endpoint.onEvent("Target.attachedToTarget", "", Page.onCdpTargetAttached, self_ptr) catch {};
        _.endpoint.onEvent("Target.detachedFromTarget", "", Page.onCdpTargetDetached, self_ptr) catch {};
        if (_.endpoint.transport_fn != null) {
            const _p = _.sendCdp("Page.enable", "{}") catch "";
            * = _p;
            const _r = _.sendCdp("Runtime.enable", "{}") catch "";
            * = _r;
            const _fc = _.sendCdp("Page.setInterceptFileChooserDialog", "{\"enabled\":true}") catch "";
            * = _fc;
            const _ta = _.sendCdp("Target.setAutoAttach", "{\"autoAttach\":true,\"waitForDebuggerOnStart\":false,\"flatten\":true}") catch "";
            * = _ta;
        }
    }

    fn takePendingEvent(*_, event_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.pending_events.items.len) {
            if (std.mem.eql(u8, _.pending_events.items[i].name, event_name)) {
                const payload = _.pending_events.items[i].payload;
                * = _.pending_events.orderedRemove(i);
                return payload;
            }
            i += 1;
        }
        return null;
    }

    pub fn waitForEvent(*_, event_name: []const u8, timeout_ms: u32): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (payload := _.takePendingEvent(event_name)) {
            return payload;
        }
        if (_.endpoint.state != CdpConnectionState.Connected || _.endpoint.transport_fn == null) {
            return PlaywrightError.Timeout;
        }

        _.ensurePageEventListeners();
        let initial_url_buf: [1024]u8 = undefined;
        let initial_url_len: usize = 0;
        const is_nav_event = std.mem.eql(u8, event_name, "framenavigated");
        if (is_nav_event) {
            const cur = _.url();
            const n = if (cur.len <= initial_url_buf.len) cur.len else initial_url_buf.len;
            if (n > 0) @memcpy(initial_url_buf[0..n], cur[0..n]);
            initial_url_len = n;
        }

        let elapsed_ms: u32 = 0;
        while (true) {
            if (payload := _.takePendingEvent(event_name)) {
                return payload;
            }
            // Pump CDP receive loop via lightweight heartbeat command so queued browser events
            // (Page.frameNavigated / Page.loadEventFired / Runtime.consoleAPICalled / popup) dispatch.
            const _hb = _.sendCdp("Runtime.evaluate", "{\"expression\":\"0\"}") catch "";
            * = _hb;
            if (payload := _.takePendingEvent(event_name)) {
                return payload;
            }
            if (is_nav_event) {
                const cur_now = _.url();
                if (!std.mem.eql(u8, cur_now, initial_url_buf[0..initial_url_len])) {
                    return _.intern(cur_now);
                }
            }
            if (elapsed_ms >= timeout_ms) {
                return PlaywrightError.Timeout;
            }
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 20) rem else 20;
            pageSleepMs(step);
            elapsed_ms += step;
        }
    }

    pub fn waitForNavigation(*_, timeout_ms: u32): ([]const u8)!PlaywrightError {
        return _.waitForNavigationWithOptions(WaitForNavigationOptions{ timeout_ms: timeout_ms });
    }

    pub fn waitForNavigationWithOptions(*_, opts: WaitForNavigationOptions): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const ev_name: []const u8 = if (std.mem.eql(u8, opts.wait_until, "domcontentloaded"))
            "domcontentloaded"
        else if (std.mem.eql(u8, opts.wait_until, "load"))
            "framenavigated"
        else
            "framenavigated";
        const payload = _.waitForEvent(ev_name, opts.timeout_ms)?;
        _.syncFramesFromCdp();
        return payload;
    }

    static fn isEvalResultTruthy(res_json: []const u8): bool {
        if (result_obj := CdpFrameScanner.extractTopLevelField(res_json, "result", false)) {
            if (rtype := CdpFrameScanner.extractTopLevelField(result_obj, "type", true)) {
                if (std.mem.eql(u8, rtype, "undefined")) return false;
                if (std.mem.eql(u8, rtype, "object")) {
                    if (sub := CdpFrameScanner.extractTopLevelField(result_obj, "subtype", true)) {
                        if (std.mem.eql(u8, sub, "null")) return false;
                    }
                    return true;
                }
                if (std.mem.eql(u8, rtype, "boolean")) {
                    if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                        return std.mem.eql(u8, val, "true");
                    }
                    return false;
                }
                if (std.mem.eql(u8, rtype, "number")) {
                    if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                        return !std.mem.eql(u8, val, "0") && !std.mem.eql(u8, val, "-0") && !std.mem.eql(u8, val, "0.0");
                    }
                    if (unser := CdpFrameScanner.extractTopLevelField(result_obj, "unserializableValue", true)) {
                        if (std.mem.eql(u8, unser, "NaN")) return false;
                    }
                    return true;
                }
                if (std.mem.eql(u8, rtype, "string")) {
                    if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                        return val.len > 0;
                    }
                    return false;
                }
            }
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                if (std.mem.eql(u8, val, "false") || std.mem.eql(u8, val, "null") || std.mem.eql(u8, val, "0") || std.mem.eql(u8, val, "\"\"")) {
                    return false;
                }
            }
        }
        return true;
    }

    pub fn waitForFunction(*_, expression: []const u8, timeout_ms: u32): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        if (_.endpoint.transport_fn == null) {
            return _.evaluate(expression);
        }

        let elapsed_ms: u32 = 0;
        while (true) {
            const res = _.evaluate(expression)?;
            if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (Page.isEvalResultTruthy(res)) {
                return res;
            }
            if (elapsed_ms >= timeout_ms) {
                return PlaywrightError.Timeout;
            }
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 25) rem else 25;
            pageSleepMs(step);
            elapsed_ms += step;
        }
    }

    pub fn waitForLoadState(*_, state: []const u8): void!PlaywrightError {
        return _.waitForLoadStateWithTimeout(state, _.default_navigation_timeout_ms);
    }

    pub fn waitForLoadStateWithTimeout(*_, state: []const u8, timeout_ms: u32): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const target = if (state.len > 0) state else "load";
        const valid = std.mem.eql(u8, target, "load")
            || std.mem.eql(u8, target, "domcontentloaded")
            || std.mem.eql(u8, target, "networkidle");
        if (!valid) {
            return PlaywrightError.ProtocolError;
        }
        const pred: []const u8 = if (std.mem.eql(u8, target, "domcontentloaded"))
            "document.readyState === 'interactive' || document.readyState === 'complete'"
        else
            "document.readyState === 'complete'";
        const _res = _.waitForFunction(pred, timeout_ms)?;
        * = _res;
        if (std.mem.eql(u8, target, "networkidle") && _.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null) {
            _.enableNetworkRecording();
            const quiet_target_ms: u32 = if (timeout_ms < 1000) 200 else 500;
            let quiet_ms: u32 = 0;
            let elapsed_ms: u32 = 0;
            while (quiet_ms < quiet_target_ms) {
                const _hb = _.sendCdp("Runtime.evaluate", "{\"expression\":\"0\"}") catch "";
                * = _hb;
                if (_.inflight_requests <= 0) {
                    const step: u32 = 25;
                    pageSleepMs(step);
                    quiet_ms += step;
                    elapsed_ms += step;
                } else {
                    quiet_ms = 0;
                    if (elapsed_ms >= timeout_ms) return PlaywrightError.Timeout;
                    const rem = timeout_ms - elapsed_ms;
                    const step: u32 = if (rem < 25) rem else 25;
                    pageSleepMs(step);
                    elapsed_ms += step;
                }
            }
        }
    }

    pub fn recordRequest(*_, req: Request): void!PlaywrightError {
        let rq = unsafe { _.allocator.create(Request) } catch return PlaywrightError.OutOfMemory;
        rq.* = req;
        _.recorded_requests.append(_.allocator, rq) catch {
            unsafe { _.allocator.destroy(rq); }
            return PlaywrightError.OutOfMemory;
        };
    }

    pub fn recordResponse(*_, resp: Response): void!PlaywrightError {
        let rp = unsafe { _.allocator.create(Response) } catch return PlaywrightError.OutOfMemory;
        rp.* = resp;
        _.recorded_responses.append(_.allocator, rp) catch {
            unsafe { _.allocator.destroy(rp); }
            return PlaywrightError.OutOfMemory;
        };
    }

    pub fn waitForRequest(*_, url_pattern: []const u8, timeout_ms: u32): Request!PlaywrightError {
        * = timeout_ms;
        if (_.closed) return PlaywrightError.PageClosed;
        let i: usize = _.recorded_requests.items.len;
        while (i > 0) {
            i -= 1;
            const req = _.recorded_requests.items[i];
            if (UrlMatcher.matches(url_pattern, req.url)) {
                return req.*;
            }
        }
        return PlaywrightError.Timeout;
    }

    pub fn waitForRequestWithPredicate(*_, pred: RequestPredicateFn, ctx: usize, timeout_ms: u32): Request!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let i: usize = _.recorded_requests.items.len;
        while (i > 0) {
            i -= 1;
            const req = _.recorded_requests.items[i].*;
            if (pred(ctx, req)) return req;
        }
        if (_.endpoint.state != CdpConnectionState.Connected || _.endpoint.transport_fn == null) {
            return PlaywrightError.Timeout;
        }
        _.enableNetworkRecording();
        let elapsed_ms: u32 = 0;
        while (true) {
            const _hb = _.sendCdp("Runtime.evaluate", "{\"expression\":\"0\"}") catch "";
            * = _hb;
            let k: usize = _.recorded_requests.items.len;
            while (k > 0) {
                k -= 1;
                const req = _.recorded_requests.items[k].*;
                if (pred(ctx, req)) return req;
            }
            if (elapsed_ms >= timeout_ms) return PlaywrightError.Timeout;
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 25) rem else 25;
            pageSleepMs(step);
            elapsed_ms += step;
        }
    }

    pub fn waitForResponse(*_, url_pattern: []const u8, timeout_ms: u32): Response!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let i: usize = _.recorded_responses.items.len;
        while (i > 0) {
            i -= 1;
            const resp = _.recorded_responses.items[i];
            if (UrlMatcher.matches(url_pattern, resp.url)) {
                return resp.*;
            }
        }
        if (_.endpoint.state != CdpConnectionState.Connected || _.endpoint.transport_fn == null) {
            return PlaywrightError.Timeout;
        }
        _.enableNetworkRecording();
        let elapsed_ms: u32 = 0;
        while (true) {
            const _hb = _.sendCdp("Runtime.evaluate", "{\"expression\":\"0\"}") catch "";
            * = _hb;
            let k: usize = _.recorded_responses.items.len;
            while (k > 0) {
                k -= 1;
                const resp = _.recorded_responses.items[k];
                if (UrlMatcher.matches(url_pattern, resp.url)) {
                    return resp.*;
                }
            }
            if (elapsed_ms >= timeout_ms) {
                return PlaywrightError.Timeout;
            }
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 25) rem else 25;
            pageSleepMs(step);
            elapsed_ms += step;
        }
    }

    pub fn waitForResponseWithPredicate(*_, pred: ResponsePredicateFn, ctx: usize, timeout_ms: u32): Response!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let i: usize = _.recorded_responses.items.len;
        while (i > 0) {
            i -= 1;
            const resp = _.recorded_responses.items[i];
            if (pred(ctx, resp.*)) {
                return resp.*;
            }
        }
        if (_.endpoint.state != CdpConnectionState.Connected || _.endpoint.transport_fn == null) {
            return PlaywrightError.Timeout;
        }
        _.enableNetworkRecording();
        let elapsed_ms: u32 = 0;
        while (true) {
            const _hb = _.sendCdp("Runtime.evaluate", "{\"expression\":\"0\"}") catch "";
            * = _hb;
            let k: usize = _.recorded_responses.items.len;
            while (k > 0) {
                k -= 1;
                const resp = _.recorded_responses.items[k];
                if (pred(ctx, resp.*)) {
                    return resp.*;
                }
            }
            if (elapsed_ms >= timeout_ms) {
                return PlaywrightError.Timeout;
            }
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 25) rem else 25;
            pageSleepMs(step);
            elapsed_ms += step;
        }
    }

    pub fn waitForURL(*_, url_pattern: []const u8, timeout_ms: u32): void!PlaywrightError {
        * = timeout_ms;
        if (_.closed) return PlaywrightError.PageClosed;
        if (!UrlMatcher.matches(url_pattern, _.url())) {
            return PlaywrightError.Timeout;
        }
    }

    pub fn waitForTimeout(*_, timeout_ms: u32): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (timeout_ms > 0) {
            const ts: std.os.linux.timespec = .{
                sec: (timeout_ms / 1000) as isize,
                nsec: ((timeout_ms % 1000) as isize) * 1_000_000,
            };
            const r = std.os.linux.nanosleep(&ts, null);
            * = r;
        }
    }

    static fn parseJsonNumericI64(raw: []const u8): i64 {
        if (v := CdpFrameScanner.parseFastI64(raw)) {
            return v;
        }
        if (fv := std.fmt.parseFloat(f64, raw) catch null) {
            if (fv > 0.0) return @intFromFloat(fv);
        }
        return 0;
    }

    fn findRecordedRequest(*_, req_id: []const u8, req_url: []const u8): (*Request)? {
        if (req_id.len > 0) {
            let i: usize = _.recorded_requests.items.len;
            while (i > 0) {
                i -= 1;
                const rq = _.recorded_requests.items[i];
                if (rq.cdp_request_id.len > 0 && std.mem.eql(u8, rq.cdp_request_id, req_id)) {
                    return rq;
                }
            }
        }
        if (req_url.len > 0) {
            let i: usize = _.recorded_requests.items.len;
            while (i > 0) {
                i -= 1;
                const rq = _.recorded_requests.items[i];
                if (std.mem.eql(u8, rq.url, req_url)) {
                    return rq;
                }
            }
        }
        return null;
    }

    static fn onNetworkRequestWillBeSent(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        let req_url: []const u8 = "";
        let req_method: []const u8 = "GET";
        let req_headers: []const u8 = "{}";
        let req_post: []const u8 = "";
        if (req_obj := CdpFrameScanner.extractTopLevelField(ev.params_json, "request", false)) {
            req_url = CdpFrameScanner.extractTopLevelField(req_obj, "url", true) orelse "";
            req_method = CdpFrameScanner.extractTopLevelField(req_obj, "method", true) orelse "GET";
            req_headers = CdpFrameScanner.extractTopLevelField(req_obj, "headers", false) orelse "{}";
            req_post = CdpFrameScanner.extractTopLevelField(req_obj, "postData", true) orelse "";
        }
        const rtype = CdpFrameScanner.extractTopLevelField(ev.params_json, "type", true) orelse "other";
        const req_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "requestId", true) orelse "";
        const frame_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "frameId", true) orelse "";
        if (req_url.len == 0) return;
        const u_s = page_ptr.intern(req_url) catch return;
        const m_s = page_ptr.intern(req_method) catch return;
        const h_s = page_ptr.intern(req_headers) catch return;
        const p_s = page_ptr.intern(req_post) catch return;
        const t_s = page_ptr.intern(rtype) catch return;
        const id_s = page_ptr.intern(req_id) catch "";
        const fid_s = page_ptr.intern(frame_id) catch "";
        let rq = unsafe { page_ptr.allocator.create(Request) } catch return;
        rq.* = Request{
            url: u_s,
            method: m_s,
            headers_json: h_s,
            post_data: p_s,
            resource_type: t_s,
            frame_id: fid_s,
            cdp_request_id: id_s,
            is_navigation_request: std.mem.eql(u8, t_s, "Document"),
            request_sizes: .{
                request_body_size: p_s.len as i64,
                request_headers_size: if (h_s.len > 2) h_s.len as i64 else 0,
            },
        };
        if (CdpFrameScanner.extractTopLevelField(ev.params_json, "redirectResponse", false) != null && id_s.len > 0) {
            if (prev_rq := page_ptr.findRecordedRequest(id_s, "")) {
                prev_rq.redirected_to = rq;
                rq.redirected_from = prev_rq;
            }
        }
        page_ptr.recorded_requests.append(page_ptr.allocator, rq) catch {
            unsafe { page_ptr.allocator.destroy(rq); }
            return;
        };
        page_ptr.inflight_requests += 1;
        if (cb := page_ptr.on_request_cb) {
            cb(page_ptr.on_request_ctx, rq);
        }
    }

    static fn onNetworkResponseReceived(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        const req_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "requestId", true) orelse "";
        if (resp_obj := CdpFrameScanner.extractTopLevelField(ev.params_json, "response", false)) {
            const resp_url = CdpFrameScanner.extractTopLevelField(resp_obj, "url", true) orelse "";
            if (resp_url.len == 0) return;
            let status_code: i32 = 200;
            if (st_str := CdpFrameScanner.extractTopLevelField(resp_obj, "status", false)) {
                if (st_val := CdpFrameScanner.parseFastI64(st_str)) {
                    status_code = st_val as i32;
                }
            }
            const st_txt = CdpFrameScanner.extractTopLevelField(resp_obj, "statusText", true) orelse "OK";
            const hdrs = CdpFrameScanner.extractTopLevelField(resp_obj, "headers", false) orelse "{}";
            const hdrs_text = CdpFrameScanner.extractTopLevelField(resp_obj, "headersText", true) orelse "";
            let enc_len: i64 = 0;
            if (el_str := CdpFrameScanner.extractTopLevelField(resp_obj, "encodedDataLength", false)) {
                enc_len = Page.parseJsonNumericI64(el_str);
            }
            if (enc_len == 0) {
                if (cl_str := findHeaderInJson(hdrs, "content-length")) {
                    const cl_val = Page.parseJsonNumericI64(cl_str);
                    if (cl_val > 0) enc_len = cl_val;
                }
            }
            const resp_hdrs_size: i64 = if (hdrs_text.len > 0) hdrs_text.len as i64 else hdrs.len as i64;

            const u_s = page_ptr.intern(resp_url) catch return;
            const s_s = page_ptr.intern(st_txt) catch return;
            const h_s = page_ptr.intern(hdrs) catch return;
            const matched_req = page_ptr.findRecordedRequest(req_id, resp_url);

            let rp = unsafe { page_ptr.allocator.create(Response) } catch return;
            rp.* = Response{
                url: u_s,
                status: status_code,
                status_text: s_s,
                headers_json: h_s,
                ok: status_code >= 200 && status_code < 300,
                request_ptr: matched_req,
            };
            page_ptr.recorded_responses.append(page_ptr.allocator, rp) catch {
                unsafe { page_ptr.allocator.destroy(rp); }
                return;
            };
            if (rq := matched_req) {
                rq.response_ptr = rp;
                if (resp_hdrs_size > 0) {
                    rq.request_sizes.response_headers_size = resp_hdrs_size;
                }
                if (enc_len > 0 && rq.request_sizes.response_body_size < enc_len) {
                    rq.request_sizes.response_body_size = enc_len;
                }
            }
        }
    }

    static fn onNetworkLoadingFailed(ctx: usize, ev: CdpEvent) {
        * = ev;
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        if (page_ptr.inflight_requests > 0) page_ptr.inflight_requests -= 1;
    }

    static fn onNetworkLoadingFinished(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        if (page_ptr.inflight_requests > 0) page_ptr.inflight_requests -= 1;
        const req_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "requestId", true) orelse "";
        if (req_id.len == 0) return;
        let enc_len: i64 = 0;
        if (el_str := CdpFrameScanner.extractTopLevelField(ev.params_json, "encodedDataLength", false)) {
            enc_len = Page.parseJsonNumericI64(el_str);
        }
        if (rq := page_ptr.findRecordedRequest(req_id, "")) {
            if (rq.request_sizes.response_headers_size == 0) {
                if (rp := rq.response_ptr) {
                    if (rp.headers_json.len > 0) {
                        rq.request_sizes.response_headers_size = rp.headers_json.len as i64;
                    }
                }
            }
            if (enc_len > 0 && rq.request_sizes.response_body_size == 0) {
                const body_est: i64 = if (enc_len > rq.request_sizes.response_headers_size)
                    enc_len - rq.request_sizes.response_headers_size
                else
                    enc_len;
                rq.request_sizes.response_body_size = body_est;
            }
            if (cb := page_ptr.on_request_finished_cb) {
                cb(page_ptr.on_request_finished_ctx, rq);
            }
        }
    }

    fn lookupFrameContextId(*_, frame_id: []const u8): i64 {
        if (frame_id.len == 0) return 0;
        let i: usize = _.frame_contexts.items.len;
        while (i > 0) {
            i -= 1;
            const entry = _.frame_contexts.items[i];
            if (std.mem.eql(u8, entry.frame_id, frame_id)) {
                return entry.context_id;
            }
        }
        return 0;
    }

    static fn onRuntimeExecutionContextCreated(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        if (ctx_obj := CdpFrameScanner.extractTopLevelField(ev.params_json, "context", false)) {
            const id_str = CdpFrameScanner.extractTopLevelField(ctx_obj, "id", false) orelse return;
            const cid = CdpFrameScanner.parseFastI64(id_str) orelse return;
            if (cid <= 0) return;
            if (aux := CdpFrameScanner.extractTopLevelField(ctx_obj, "auxData", false)) {
                const is_def = CdpFrameScanner.extractTopLevelField(aux, "isDefault", false) orelse "";
                if (!std.mem.eql(u8, is_def, "true")) return;
                const fid = CdpFrameScanner.extractTopLevelField(aux, "frameId", true) orelse return;
                if (fid.len == 0) return;

                let updated = false;
                for (*entry of page_ptr.frame_contexts.items) {
                    if (std.mem.eql(u8, entry.frame_id, fid)) {
                        entry.context_id = cid;
                        updated = true;
                        break;
                    }
                }
                if (!updated) {
                    const fid_s = page_ptr.intern(fid) catch return;
                    page_ptr.frame_contexts.append(page_ptr.allocator, FrameContextEntry{
                        frame_id: fid_s,
                        context_id: cid,
                    }) catch {};
                }
                if (mf := page_ptr.main_frame_ptr) {
                    if (f := mf.findById(fid)) {
                        f.setExecutionContextId(cid);
                    }
                }
            }
        }
    }

    static fn onRuntimeExecutionContextDestroyed(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        const id_str = CdpFrameScanner.extractTopLevelField(ev.params_json, "executionContextId", false) orelse return;
        const cid = CdpFrameScanner.parseFastI64(id_str) orelse return;
        let i: usize = page_ptr.frame_contexts.items.len;
        while (i > 0) {
            i -= 1;
            if (page_ptr.frame_contexts.items[i].context_id == cid) {
                const fid = page_ptr.frame_contexts.items[i].frame_id;
                * = page_ptr.frame_contexts.orderedRemove(i);
                if (mf := page_ptr.main_frame_ptr) {
                    if (f := mf.findById(fid)) {
                        if (f.execution_context_id == cid) {
                            f.setExecutionContextId(0);
                        }
                    }
                }
            }
        }
    }

    static fn onRuntimeExecutionContextsCleared(ctx: usize, ev: CdpEvent) {
        * = ev;
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        page_ptr.frame_contexts.clearRetainingCapacity();
    }

    pub fn enableRuntimeContextTracking(*_) {
        if (_.runtime_listener_registered || _.closed || _.endpoint.state != CdpConnectionState.Connected) return;
        _.runtime_listener_registered = true;
        _.endpoint.onEvent("Runtime.executionContextCreated", _.session_id, Page.onRuntimeExecutionContextCreated, unsafe { @intFromPtr(_) }) catch {};
        _.endpoint.onEvent("Runtime.executionContextDestroyed", _.session_id, Page.onRuntimeExecutionContextDestroyed, unsafe { @intFromPtr(_) }) catch {};
        _.endpoint.onEvent("Runtime.executionContextsCleared", _.session_id, Page.onRuntimeExecutionContextsCleared, unsafe { @intFromPtr(_) }) catch {};
        const _re = _.sendCdp("Runtime.enable", "{}") catch "";
        * = _re;
    }

    pub fn enableNetworkRecording(*_) {
        if (_.network_listener_registered || _.closed || _.endpoint.state != CdpConnectionState.Connected) return;
        _.network_listener_registered = true;
        _.endpoint.onEvent("Network.requestWillBeSent", _.session_id, Page.onNetworkRequestWillBeSent, unsafe { @intFromPtr(_) }) catch {};
        _.endpoint.onEvent("Network.responseReceived", _.session_id, Page.onNetworkResponseReceived, unsafe { @intFromPtr(_) }) catch {};
        _.endpoint.onEvent("Network.loadingFinished", _.session_id, Page.onNetworkLoadingFinished, unsafe { @intFromPtr(_) }) catch {};
        _.endpoint.onEvent("Network.loadingFailed", _.session_id, Page.onNetworkLoadingFailed, unsafe { @intFromPtr(_) }) catch {};
        const _ne = _.sendCdp("Network.enable", "{}") catch "";
        * = _ne;
        _.enableRuntimeContextTracking();
    }

    static fn appendJsonEscapedStr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8) {
        for (b of s) {
            if (b == '"' || b == '\\') {
                out.append(alloc, '\\') catch return;
                out.append(alloc, b) catch return;
            } else if (b == '\n') {
                out.appendSlice(alloc, "\\n") catch return;
            } else if (b == '\r') {
                out.appendSlice(alloc, "\\r") catch return;
            } else if (b == '\t') {
                out.appendSlice(alloc, "\\t") catch return;
            } else if (b < 0x20) {
                const hex = "0123456789abcdef";
                out.appendSlice(alloc, "\\u00") catch return;
                out.append(alloc, hex[(b >> 4) & 0x0f]) catch return;
                out.append(alloc, hex[b & 0x0f]) catch return;
            } else {
                out.append(alloc, b) catch return;
            }
        }
    }

    static fn appendHeadersJsonAsCdpEntries(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        headers_json: []const u8,
        default_content_type: []const u8,
    ): bool {
        let count: usize = 0;
        let has_ct = false;
        let i: usize = 0;
        while (i < headers_json.len) {
            while (i < headers_json.len && headers_json[i] != '"') : (i += 1) {}
            if (i >= headers_json.len) break;
            i += 1;
            const k_start = i;
            while (i < headers_json.len && headers_json[i] != '"') : (i += 1) {
                if (headers_json[i] == '\\' && i + 1 < headers_json.len) i += 1;
            }
            if (i >= headers_json.len) break;
            const key = headers_json[k_start..i];
            i += 1;
            while (i < headers_json.len && headers_json[i] != ':') : (i += 1) {}
            if (i >= headers_json.len) break;
            i += 1;
            while (i < headers_json.len && (headers_json[i] == ' ' || headers_json[i] == '\t' || headers_json[i] == '\r' || headers_json[i] == '\n')) : (i += 1) {}
            if (i >= headers_json.len || headers_json[i] != '"') continue;
            i += 1;
            const v_start = i;
            while (i < headers_json.len && headers_json[i] != '"') : (i += 1) {
                if (headers_json[i] == '\\' && i + 1 < headers_json.len) i += 1;
            }
            if (i >= headers_json.len) break;
            const val = headers_json[v_start..i];
            i += 1;

            if (key.len > 0) {
                if (std.ascii.eqlIgnoreCase(key, "content-type")) has_ct = true;
                if (count > 0) out.append(alloc, ',') catch return false;
                out.appendSlice(alloc, "{\"name\":\"") catch return false;
                Page.appendJsonEscapedStr(alloc, out, key);
                out.appendSlice(alloc, "\",\"value\":\"") catch return false;
                Page.appendJsonEscapedStr(alloc, out, val);
                out.appendSlice(alloc, "\"}") catch return false;
                count += 1;
            }
        }
        if (!has_ct && default_content_type.len > 0) {
            if (count > 0) out.append(alloc, ',') catch return false;
            out.appendSlice(alloc, "{\"name\":\"Content-Type\",\"value\":\"") catch return false;
            Page.appendJsonEscapedStr(alloc, out, default_content_type);
            out.appendSlice(alloc, "\"}") catch return false;
            count += 1;
        }
        return count > 0;
    }

    static fn onFetchRequestPaused(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        const req_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "requestId", true) orelse return;
        let req_url: []const u8 = "";
        let req_method: []const u8 = "GET";
        let req_headers: []const u8 = "{}";
        let req_post: []const u8 = "";
        if (req_obj := CdpFrameScanner.extractTopLevelField(ev.params_json, "request", false)) {
            req_url = CdpFrameScanner.extractTopLevelField(req_obj, "url", true) orelse "";
            req_method = CdpFrameScanner.extractTopLevelField(req_obj, "method", true) orelse "GET";
            req_headers = CdpFrameScanner.extractTopLevelField(req_obj, "headers", false) orelse "{}";
            req_post = CdpFrameScanner.extractTopLevelField(req_obj, "postData", true) orelse "";
        }
        const rtype_raw = CdpFrameScanner.extractTopLevelField(ev.params_json, "resourceType", true) orelse "other";
        let rtype_buf: [64]u8 = undefined;
        const rtype_len = if (rtype_raw.len <= rtype_buf.len) rtype_raw.len else rtype_buf.len;
        let rti: usize = 0;
        while (rti < rtype_len) : (rti += 1) {
            rtype_buf[rti] = std.ascii.toLower(rtype_raw[rti]);
        }
        const rtype_lower = rtype_buf[0..rtype_len];
        const is_nav_req = std.ascii.eqlIgnoreCase(rtype_raw, "document");
        let rt = Route{
            request: Request{
                url: req_url,
                method: req_method,
                headers_json: req_headers,
                post_data: req_post,
                resource_type: rtype_lower,
                is_navigation_request: is_nav_req,
            },
        };
        const handled = page_ptr.dispatchRoute(&rt);
        const target_sid: []const u8 = if (ev.session_id.len > 0) ev.session_id else page_ptr.session_id;
        const alloc = page_ptr.allocator;
        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);

        if (handled && rt.action == RouteAction.Aborted) {
            pbuf.appendSlice(alloc, "{\"requestId\":\"") catch return;
            Page.appendJsonEscapedStr(alloc, &pbuf, req_id);
            pbuf.appendSlice(alloc, "\",\"errorReason\":\"Failed\"}") catch return;
            const fbuf = unsafe { alloc.alloc(u8, pbuf.items.len + 256) } catch return;
            defer { unsafe { alloc.free(fbuf); } }
            const _c1 = page_ptr.endpoint.sendCommand(target_sid, "Fetch.failRequest", pbuf.items, fbuf) catch 0;
            * = _c1;
        } else if (handled && rt.action == RouteAction.Fulfilled) {
            let status_buf: [32]u8 = undefined;
            const status_s = std.fmt.bufPrint(&status_buf, "{d}", .{rt.fulfill_status}) catch "200";
            pbuf.appendSlice(alloc, "{\"requestId\":\"") catch return;
            Page.appendJsonEscapedStr(alloc, &pbuf, req_id);
            pbuf.appendSlice(alloc, "\",\"responseCode\":") catch return;
            pbuf.appendSlice(alloc, status_s) catch return;

            let hdrs_buf: std.ArrayList(u8) = .empty;
            defer hdrs_buf.deinit(alloc);
            if (Page.appendHeadersJsonAsCdpEntries(alloc, &hdrs_buf, rt.fulfill_headers_json, rt.fulfill_content_type)) {
                pbuf.appendSlice(alloc, ",\"responseHeaders\":[") catch return;
                pbuf.appendSlice(alloc, hdrs_buf.items) catch return;
                pbuf.append(alloc, ']') catch return;
            }

            if (rt.fulfill_body.len > 0) {
                const b64_len = std.base64.standard.Encoder.calcSize(rt.fulfill_body.len);
                const b64_buf = unsafe { alloc.alloc(u8, b64_len) } catch return;
                defer { unsafe { alloc.free(b64_buf); } }
                const encoded = std.base64.standard.Encoder.encode(b64_buf, rt.fulfill_body);
                pbuf.appendSlice(alloc, ",\"body\":\"") catch return;
                pbuf.appendSlice(alloc, encoded) catch return;
                pbuf.append(alloc, '"') catch return;
            } else {
                pbuf.appendSlice(alloc, ",\"body\":\"\"") catch return;
            }
            pbuf.append(alloc, '}') catch return;

            const fbuf = unsafe { alloc.alloc(u8, pbuf.items.len + 256) } catch return;
            defer { unsafe { alloc.free(fbuf); } }
            const _c2 = page_ptr.endpoint.sendCommand(target_sid, "Fetch.fulfillRequest", pbuf.items, fbuf) catch 0;
            * = _c2;
        } else {
            pbuf.appendSlice(alloc, "{\"requestId\":\"") catch return;
            Page.appendJsonEscapedStr(alloc, &pbuf, req_id);
            pbuf.append(alloc, '"') catch return;
            if ((handled && rt.action == RouteAction.Continued) || rt.override_url.len > 0 || rt.override_method.len > 0 || rt.override_headers_json.len > 2 || rt.override_post_data.len > 0) {
                if (rt.override_url.len > 0) {
                    pbuf.appendSlice(alloc, ",\"url\":\"") catch return;
                    Page.appendJsonEscapedStr(alloc, &pbuf, rt.override_url);
                    pbuf.append(alloc, '"') catch return;
                }
                if (rt.override_method.len > 0) {
                    pbuf.appendSlice(alloc, ",\"method\":\"") catch return;
                    Page.appendJsonEscapedStr(alloc, &pbuf, rt.override_method);
                    pbuf.append(alloc, '"') catch return;
                }
                if (rt.override_headers_json.len > 2) {
                    let chdrs_buf: std.ArrayList(u8) = .empty;
                    defer chdrs_buf.deinit(alloc);
                    if (Page.appendHeadersJsonAsCdpEntries(alloc, &chdrs_buf, rt.override_headers_json, "")) {
                        pbuf.appendSlice(alloc, ",\"headers\":[") catch return;
                        pbuf.appendSlice(alloc, chdrs_buf.items) catch return;
                        pbuf.append(alloc, ']') catch return;
                    }
                }
                if (rt.override_post_data.len > 0) {
                    const b64_len = std.base64.standard.Encoder.calcSize(rt.override_post_data.len);
                    const b64_buf = unsafe { alloc.alloc(u8, b64_len) } catch return;
                    defer { unsafe { alloc.free(b64_buf); } }
                    const encoded = std.base64.standard.Encoder.encode(b64_buf, rt.override_post_data);
                    pbuf.appendSlice(alloc, ",\"postData\":\"") catch return;
                    pbuf.appendSlice(alloc, encoded) catch return;
                    pbuf.append(alloc, '"') catch return;
                }
            }
            pbuf.append(alloc, '}') catch return;

            const fbuf = unsafe { alloc.alloc(u8, pbuf.items.len + 256) } catch return;
            defer { unsafe { alloc.free(fbuf); } }
            const _c3 = page_ptr.endpoint.sendCommand(target_sid, "Fetch.continueRequest", pbuf.items, fbuf) catch 0;
            * = _c3;
        }
    }

    static fn onJavaScriptDialogOpening(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        const page_ptr: *Page = unsafe { @ptrFromInt(ctx) };
        if (page_ptr.closed) return;
        const dtype = CdpFrameScanner.extractTopLevelField(ev.params_json, "type", true) orelse "alert";
        const msg = CdpFrameScanner.extractTopLevelField(ev.params_json, "message", true) orelse "";
        const def_prompt = CdpFrameScanner.extractTopLevelField(ev.params_json, "defaultPrompt", true) orelse "";
        let dlg = Dialog{
            endpoint: page_ptr.endpoint,
            session_id: page_ptr.session_id,
            dialog_type: dtype,
            message: msg,
            default_value: def_prompt,
            handled: false,
        };
        if (handler := page_ptr.dialog_handler) {
            handler(page_ptr.dialog_ctx, &dlg);
        } else {
            dlg.dismiss() catch {};
        }
    }

    pub fn enableAutoDialogDismiss(*_) {
        if (_.dialog_listener_registered || _.closed || _.endpoint.state != CdpConnectionState.Connected) return;
        _.dialog_listener_registered = true;
        _.endpoint.onEvent("Page.javascriptDialogOpening", _.session_id, Page.onJavaScriptDialogOpening, unsafe { @intFromPtr(_) }) catch {};
        const _pe = _.sendCdp("Page.enable", "{}") catch "";
        * = _pe;
    }

    pub fn onDialog(*_, handler: DialogHandlerFn, ctx: usize) {
        _.dialog_handler = handler;
        _.dialog_ctx = ctx;
        _.enableAutoDialogDismiss();
    }

    pub fn route(*_, pattern: []const u8, handler: RouteHandlerFn, ctx: usize): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        if (!UrlMatcher.validatePattern(pattern)) return PlaywrightError.InvalidUrl;
        const pat = _.intern(pattern)?;
        _.routes.append(_.allocator, RouteEntry{
            pattern: pat,
            handler: handler,
            ctx: ctx,
            times: -1,
        }) catch return PlaywrightError.OutOfMemory;

        if (!_.fetch_enabled && _.endpoint.state == CdpConnectionState.Connected) {
            _.fetch_enabled = true;
            const self_ctx = unsafe { @intFromPtr(_) };
            _.endpoint.onEvent("Fetch.requestPaused", _.session_id, Page.onFetchRequestPaused, self_ctx) catch {};
            const _fen = _.sendCdp("Fetch.enable", "{\"patterns\":[{\"urlPattern\":\"*\"}]}") catch "";
            * = _fen;
            for (w of _.workers_list.items) {
                if (w.session_id.len > 0) {
                    _.endpoint.onEvent("Fetch.requestPaused", w.session_id, Page.onFetchRequestPaused, self_ctx) catch {};
                    if (_.endpoint.transport_fn != null) {
                        let wfbuf: [512]u8 = undefined;
                        const _wfen = _.endpoint.sendCommand(w.session_id, "Fetch.enable", "{\"patterns\":[{\"urlPattern\":\"*\"}]}", &wfbuf) catch 0;
                        * = _wfen;
                    }
                }
            }
        }
    }

    pub fn unroute(*_, pattern: []const u8) {
        let i: usize = _.routes.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.routes.items[i].pattern, pattern)) {
                * = _.routes.orderedRemove(i);
            }
        }
    }

    pub fn dispatchRoute(*_, r: *Route): bool {
        let i: usize = _.routes.items.len;
        while (i > 0) {
            i -= 1;
            const entry = _.routes.items[i];
            if (UrlMatcher.matches(entry.pattern, r.request.url)) {
                entry.handler(entry.ctx, r);
                if (r.action == RouteAction.Fallback) {
                    r.action = RouteAction.Pending;
                    continue;
                }
                if (r.isHandled()) return true;
            }
        }
        return false;
    }

    pub fn addLocatorHandler(*_, loc: Locator, handler: LocatorHandlerFn, ctx: usize): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const sel_copy = _.intern(loc.selector())?;
        _.locator_handlers.append(_.allocator, LocatorHandlerEntry{
            selector: sel_copy,
            handler: handler,
            ctx: ctx,
        }) catch return PlaywrightError.OutOfMemory;
    }

    pub fn addLocatorHandlerWithOptions(*_, loc: Locator, handler: LocatorHandlerFn, ctx: usize, opts: AddLocatorHandlerOptions): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const sel_copy = _.intern(loc.selector())?;
        _.locator_handlers.append(_.allocator, LocatorHandlerEntry{
            selector: sel_copy,
            handler: handler,
            ctx: ctx,
            remaining_times: opts.times,
            no_wait_after: opts.no_wait_after,
            timeout_ms: opts.timeout_ms,
        }) catch return PlaywrightError.OutOfMemory;
    }

    pub fn removeLocatorHandler(*_, loc: Locator) {
        const target = loc.selector();
        let i: usize = 0;
        while (i < _.locator_handlers.items.len) {
            if (std.mem.eql(u8, _.locator_handlers.items[i].selector, target)) {
                * = _.locator_handlers.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn locatorHandlerCount(): usize {
        return _.locator_handlers.items.len;
    }

    pub fn runLocatorHandlersChecked(*_): usize!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let triggered: usize = 0;
        let i: usize = 0;
        const is_live = _.endpoint.transport_fn != null && _.endpoint.total_received > 0;
        while (i < _.locator_handlers.items.len) {
            const entry = _.locator_handlers.items[i];
            let loc = _.locator(entry.selector);
            const matched = if (is_live) (loc.isVisible() catch false) else ((loc.count() catch 0) > 0);
            if (matched) {
                entry.handler(entry.ctx, &loc);
                triggered += 1;
                if (entry.remaining_times > 0) {
                    if (entry.remaining_times <= 1) {
                        * = _.locator_handlers.orderedRemove(i);
                        if (!entry.no_wait_after && is_live) {
                            loc.waitFor(WaitForOptions{
                                state: WaitForState.Hidden,
                                timeout_ms: entry.timeout_ms,
                                strict: false,
                            })?;
                        }
                        continue;
                    } else {
                        _.locator_handlers.items[i].remaining_times -= 1;
                    }
                }
                if (!entry.no_wait_after && is_live) {
                    loc.waitFor(WaitForOptions{
                        state: WaitForState.Hidden,
                        timeout_ms: entry.timeout_ms,
                        strict: false,
                    })?;
                }
            }
            i += 1;
        }
        return triggered;
    }

    pub fn runLocatorHandlers(*_): usize {
        if (_.closed) return 0;
        let triggered: usize = 0;
        let i: usize = 0;
        const is_live = _.endpoint.transport_fn != null && _.endpoint.total_received > 0;
        while (i < _.locator_handlers.items.len) {
            const entry = _.locator_handlers.items[i];
            let loc = _.locator(entry.selector);
            const matched = if (is_live) (loc.isVisible() catch false) else ((loc.count() catch 0) > 0);
            if (matched) {
                entry.handler(entry.ctx, &loc);
                triggered += 1;
                if (entry.remaining_times > 0) {
                    if (entry.remaining_times <= 1) {
                        * = _.locator_handlers.orderedRemove(i);
                        if (!entry.no_wait_after && is_live) {
                            loc.waitFor(WaitForOptions{
                                state: WaitForState.Hidden,
                                timeout_ms: entry.timeout_ms,
                                strict: false,
                            }) catch {};
                        }
                        continue;
                    } else {
                        _.locator_handlers.items[i].remaining_times -= 1;
                    }
                }
                if (!entry.no_wait_after && is_live) {
                    loc.waitFor(WaitForOptions{
                        state: WaitForState.Hidden,
                        timeout_ms: entry.timeout_ms,
                        strict: false,
                    }) catch {};
                }
            }
            i += 1;
        }
        return triggered;
    }

    pub fn ariaSnapshot(*_, alloc: std.mem.Allocator): AriaSnapshot!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const res = _.sendCdp("Accessibility.getFullAXTree", "{}")?;

        let snap = AriaSnapshot.init(alloc);
        errdefer snap.deinit();
        if (nodes_arr := CdpFrameScanner.extractTopLevelField(res, "nodes", false)) {
            parseCdpAxNodesIntoSnapshot(alloc, &snap, nodes_arr, 0)?;
        }
        return snap;
    }

    pub fn ariaSnapshotWithOptions(*_, alloc: std.mem.Allocator, opts: AriaSnapshotOptions): ([]u8)!PlaywrightError {
        let snap = _.ariaSnapshot(alloc)?;
        defer snap.deinit();
        let refs: std.ArrayList(AriaRefMapping) = .empty;
        defer refs.deinit(alloc);
        const is_ai = std.mem.eql(u8, opts.mode, "ai");
        const yaml = formatAriaSnapshotWithOptions(alloc, &snap, opts, if (is_ai) &refs else null)?;
        if (is_ai && refs.items.len > 0 && _.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null) {
            * = _.evaluate("window.__pwAriaRefs = Object.create(null); true") catch "";
            for (rm of refs.items) {
                let rpbuf: [128]u8 = undefined;
                const rparams = std.fmt.bufPrint(&rpbuf, "{{\"backendNodeId\":{d}}}", .{rm.backend_dom_node_id}) catch continue;
                const rres = _.sendCdp("DOM.resolveNode", rparams) catch continue;
                if (obj := CdpFrameScanner.extractTopLevelField(rres, "object", false)) {
                    if (oid := CdpFrameScanner.extractTopLevelField(obj, "objectId", true)) {
                        let cbuf: [512]u8 = undefined;
                        const cparams = std.fmt.bufPrint(
                            &cbuf,
                            "{{\"objectId\":\"{s}\",\"functionDeclaration\":\"function() {{ window.__pwAriaRefs['e{d}'] = this; return true; }}\",\"returnByValue\":true}}",
                            .{ oid, rm.ref_idx },
                        ) catch continue;
                        * = _.sendCdp("Runtime.callFunctionOn", cparams) catch "";
                        let relbuf: [256]u8 = undefined;
                        const relp = std.fmt.bufPrint(&relbuf, "{{\"objectId\":\"{s}\"}}", .{oid}) catch "";
                        if (relp.len > 0) {
                            * = _.sendCdp("Runtime.releaseObject", relp) catch "";
                        }
                    }
                }
            }
        }
        return yaml;
    }

    pub fn screenshot(*_, opts: ScreenshotOptions): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const fmt = if (opts.format.len > 0) opts.format else "png";
        const beyond: []const u8 = if (opts.full_page) "true" else "false";
        let params_buf: [512]u8 = undefined;
        let pos: usize = 0;
        const head = std.fmt.bufPrint(
            &params_buf,
            "{{\"format\":\"{s}\",\"fromSurface\":true,\"captureBeyondViewport\":{s}",
            .{ fmt, beyond },
        ) catch return PlaywrightError.BufferTooSmall;
        pos += head.len;
        if (std.mem.eql(u8, fmt, "jpeg") || std.mem.eql(u8, fmt, "webp")) {
            const q = std.fmt.bufPrint(params_buf[pos..], ",\"quality\":{d}", .{opts.quality}) catch return PlaywrightError.BufferTooSmall;
            pos += q.len;
        }
        if (clip := opts.clip) {
            const sc = if (clip.scale > 0.0) clip.scale else 1.0;
            const cp = std.fmt.bufPrint(
                params_buf[pos..],
                ",\"clip\":{{\"x\":{d:.2},\"y\":{d:.2},\"width\":{d:.2},\"height\":{d:.2},\"scale\":{d:.2}}}",
                .{ clip.x, clip.y, clip.width, clip.height, sc },
            ) catch return PlaywrightError.BufferTooSmall;
            pos += cp.len;
        }
        if (pos >= params_buf.len) return PlaywrightError.BufferTooSmall;
        params_buf[pos] = '}';
        pos += 1;
        const pjson = params_buf[0..pos];

        let res = _.sendCdp("Page.captureScreenshot", pjson) catch |e| blk: {
            if (e == PlaywrightError.ProtocolError) {
                * = _.evaluate("new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)))") catch "";
                break :blk _.sendCdp("Page.captureScreenshot", pjson)?;
            }
            return e;
        };
        if (b64 := CdpFrameScanner.extractTopLevelField(res, "data", true)) {
            if (opts.path.len > 0) {
                saveBase64ScreenshotFile(opts.path, b64)?;
            }
            return b64;
        }
        return res;
    }

    pub fn pdf(*_, opts: PdfOptions): ([]const u8)!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        let params_buf: [256]u8 = undefined;
        const req = PageDomain.printToPDF(
            _.endpoint.next_id,
            _.session_id,
            PagePrintToPdfParams{
                landscape: opts.landscape,
                print_background: opts.print_background,
                scale: opts.scale,
                paper_width: opts.width,
                paper_height: opts.height,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        return _.sendCdp(req.method, req.params_json);
    }

    pub fn clock(*_): Clock {
        return Clock.init(_.endpoint, _.session_id);
    }

    pub fn coverage(*_): Coverage {
        return Coverage.init(_.allocator, _.endpoint, _.session_id);
    }

    static fn syncFrameTreeNode(page_ptr: *Page, parent: *Frame, node_json: []const u8) {
        let active_ids = ManagedVec<[]const u8>.init(parent.allocator);

        if (children_arr := CdpFrameScanner.extractTopLevelField(node_json, "childFrames", false)) {
            if (children_arr.len >= 2 && children_arr[0] == '[') {
                let i: usize = 1;
                while (i < children_arr.len) {
                    while (i < children_arr.len && children_arr[i] != '{' && children_arr[i] != ']') : (i += 1) {}
                    if (i >= children_arr.len || children_arr[i] == ']') break;
                    const obj_start = i;
                    let depth: usize = 0;
                    let in_str = false;
                    let esc = false;
                    while (i < children_arr.len) : (i += 1) {
                        const ch = children_arr[i];
                        if (in_str) {
                            if (esc) {
                                esc = false;
                            } else if (ch == '\\') {
                                esc = true;
                            } else if (ch == '"') {
                                in_str = false;
                            }
                        } else {
                            if (ch == '"') {
                                in_str = true;
                            } else if (ch == '{') {
                                depth += 1;
                            } else if (ch == '}') {
                                if (depth > 0) depth -= 1;
                                if (depth == 0) {
                                    i += 1;
                                    break;
                                }
                            }
                        }
                    }
                    const child_node = children_arr[obj_start..i];
                    if (frame_obj := CdpFrameScanner.extractTopLevelField(child_node, "frame", false)) {
                        const fid = CdpFrameScanner.extractTopLevelField(frame_obj, "id", true) orelse "";
                        const fname = CdpFrameScanner.extractTopLevelField(frame_obj, "name", true) orelse "";
                        const furl = CdpFrameScanner.extractTopLevelField(frame_obj, "url", true) orelse "about:blank";
                        if (fid.len > 0) {
                            active_ids.push(fid) catch {};
                            const cached_cid = page_ptr.lookupFrameContextId(fid);
                            if (existing := parent.findById(fid)) {
                                if (fname.len > 0) {
                                    existing.setName(fname) catch {};
                                }
                                if (furl.len > 0) {
                                    existing.setUrl(furl) catch {};
                                }
                                if (cached_cid > 0) {
                                    existing.setExecutionContextId(cached_cid);
                                }
                                Page.syncFrameTreeNode(page_ptr, existing, child_node);
                            } else {
                                const added = parent.addChildFrame(fid, fname, furl) catch continue;
                                if (cached_cid > 0) {
                                    added.setExecutionContextId(cached_cid);
                                }
                                Page.syncFrameTreeNode(page_ptr, added, child_node);
                            }
                        }
                    }
                }
            }
        }

        // Prune any previously attached child frames missing from the latest Page.getFrameTree
        // and mark them (plus their descendants) as detached while keeping pointers valid.
        let ci: usize = parent.child_frames.items.len;
        while (ci > 0) {
            ci -= 1;
            const child = parent.child_frames.items[ci];
            let still_present = false;
            for (aid of active_ids.items) {
                if (std.mem.eql(u8, child.frame_id, aid)) {
                    still_present = true;
                    break;
                }
            }
            if (!still_present) {
                parent.detachChildAt(ci);
            }
        }
    }

    fn syncFramesFromCdp(*_) {
        if (_.closed || _.endpoint.state != CdpConnectionState.Connected) return;
        _.enableRuntimeContextTracking();
        const mf = _.mainFrame() catch return;
        const res = _.sendCdp("Page.getFrameTree", "{}") catch return;
        if (ft := CdpFrameScanner.extractTopLevelField(res, "frameTree", false)) {
            if (frame_obj := CdpFrameScanner.extractTopLevelField(ft, "frame", false)) {
                if (fname := CdpFrameScanner.extractTopLevelField(frame_obj, "name", true)) {
                    if (fname.len > 0) mf.setName(fname) catch {};
                }
                if (furl := CdpFrameScanner.extractTopLevelField(frame_obj, "url", true)) {
                    if (furl.len > 0) mf.setUrl(furl) catch {};
                }
            }
            Page.syncFrameTreeNode(_, mf, ft);
        }
    }

    pub fn mainFrame(*_): (*Frame)!PlaywrightError {
        if (mf := _.main_frame_ptr) {
            return mf;
        }
        let mf = unsafe { _.allocator.create(Frame) } catch return PlaywrightError.OutOfMemory;
        mf.* = Frame.init(_.allocator, _.endpoint, _.session_id, _.target_id, "", _.cachedUrl(), null);
        mf.default_timeout_ms = _.default_timeout_ms;
        mf.page_handle = unsafe { @intFromPtr(_) };
        _.main_frame_ptr = mf;
        return mf;
    }

    pub fn frames(*_, alloc: std.mem.Allocator): ([]*Frame)!PlaywrightError {
        _.syncFramesFromCdp();
        const mf = _.mainFrame()?;
        let out: std.ArrayList(*Frame) = .empty;
        errdefer out.deinit(alloc);
        mf.collectFrames(&out)?;
        return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
    }

    pub fn frameByName(*_, target_name: []const u8): (*Frame)? {
        _.syncFramesFromCdp();
        const mf = _.mainFrame() catch return null;
        return mf.frameByName(target_name);
    }

    pub fn frameByUrl(*_, url_pattern: []const u8): (*Frame)? {
        _.syncFramesFromCdp();
        const mf = _.mainFrame() catch return null;
        return mf.frameByUrl(url_pattern);
    }

    pub fn routeWebSocket(*_, pattern: []const u8, handler: WebSocketRouteHandlerFn, ctx: usize): void!PlaywrightError {
        if (_.closed) return PlaywrightError.PageClosed;
        const pat = _.intern(pattern)?;
        _.ws_routes.append(_.allocator, WebSocketRouteEntry{
            pattern: pat,
            handler: handler,
            ctx: ctx,
        }) catch return PlaywrightError.OutOfMemory;
    }

    pub fn unrouteWebSocket(*_, pattern: []const u8) {
        let i: usize = _.ws_routes.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.ws_routes.items[i].pattern, pattern)) {
                * = _.ws_routes.orderedRemove(i);
            }
        }
    }

    pub fn dispatchWebSocketRoute(*_, ws_route: *WebSocketRoute): bool {
        let i: usize = _.ws_routes.items.len;
        while (i > 0) {
            i -= 1;
            const entry = _.ws_routes.items[i];
            if (UrlMatcher.matches(entry.pattern, ws_route.url)) {
                entry.handler(entry.ctx, ws_route);
                return true;
            }
        }
        return false;
    }

    pub fn video(*_): (*Video)!PlaywrightError {
        if (vp := _.video_ptr) {
            return vp;
        }
        let vp = unsafe { _.allocator.create(Video) } catch return PlaywrightError.OutOfMemory;
        vp.* = Video.init(_.allocator, _.endpoint, _.session_id, "");
        _.video_ptr = vp;
        return vp;
    }

    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        if (_.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null && _.endpoint.total_received > 0) {
            const prev_timeout = _.endpoint.command_timeout_ms;
            _.endpoint.command_timeout_ms = 500;
            defer _.endpoint.command_timeout_ms = prev_timeout;
            // Dismiss any pending modal JS dialog (e.g., unhandled alert) before closing target
            let dfbuf: [256]u8 = undefined;
            if (_.session_id.len > 0) {
                const dcid = _.endpoint.sendCommand(_.session_id, "Page.handleJavaScriptDialog", "{\"accept\":false}", &dfbuf) catch 0;
                if (dcid > 0) {
                    * = _.endpoint.takeResponse(dcid);
                }
            }
            if (_.target_id.len > 0) {
                let pbuf: [256]u8 = undefined;
                let fbuf: [512]u8 = undefined;
                if (params := std.fmt.bufPrint(&pbuf, "{{\"targetId\":\"{s}\"}}", .{_.target_id}) catch null) {
                    const cid = _.endpoint.sendCommand("", "Target.closeTarget", params, &fbuf) catch 0;
                    if (cid > 0) {
                        * = _.endpoint.takeResponse(cid);
                    }
                }
            }
        }
        * = _.endpoint.detachSession(_.session_id);
    }
}


pub struct PageAssertions {
    pub page: *Page = undefined,
    pub negated: bool = false,
    pub timeout_ms: u32 = 5000,

    pub static fn init(page: *Page): PageAssertions {
        return PageAssertions{
            page: page,
            negated: false,
            timeout_ms: 5000,
        };
    }

    pub fn not(): PageAssertions {
        let next = _.*;
        next.negated = !next.negated;
        return next;
    }

    pub fn withTimeout(timeout_ms: u32): PageAssertions {
        let next = _.*;
        next.timeout_ms = timeout_ms;
        return next;
    }

    fn matchesGoal(actual: bool): bool {
        return if (_.negated) !actual else actual;
    }

    pub fn toHaveTitle(expected: []const u8): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const actual = _.page.title();
            const eq = std.mem.eql(u8, actual, expected);
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            pageSleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveURL(expected: []const u8): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const actual = _.page.url();
            const eq = std.mem.eql(u8, actual, expected) || UrlMatcher.matches(expected, actual);
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            pageSleepMs(step);
            elapsed += step;
        }
    }
}

pub fn expectPage(page: *Page): PageAssertions {
    return PageAssertions.init(page);
}
