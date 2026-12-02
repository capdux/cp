// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/cdp/Page.ts | Synced: 2026-11-28
// ============================================================================
// packages/puppeteer/src/page.cp — Page API Implementation
// Composes CDPSession, Frame, Keyboard, Mouse, Touchscreen, Cookies & Network
// ============================================================================

const std = @import("std");
import {
    CdpFrameScanner,
    CdpEndpoint,
    CdpEvent,
    CdpConnectionState,
    PageCaptureScreenshotParams,
    PagePrintToPdfParams,
    PageDomain,
    NetworkEnableParams,
    NetworkDomain,
} from "cap:cdp";
import {
    PuppeteerError,
    Viewport,
    GoToOptions,
    ScreenshotOptions,
    PdfOptions,
    ClickOptions,
    TypeOptions,
    WaitForSelectorOptions,
    AccessibilitySnapshotOptions,
    AccessibilitySnapshot,
    Cookie,
    CookieParam,
    HttpHeader,
    EvaluateResult,
    MediaFeature,
    GeolocationOptions,
    NetworkConditions,
    Credentials,
    PageMetrics,
    WebWorkerInfo,
    WaitForNetworkIdleOptions,
    mapCdpError,
} from "./types";
import { CDPSession } from "./cdp_session";
import { Keyboard, Mouse, Touchscreen } from "./input";
import { ElementHandle, PuppeteerLocator } from "./handles";
import { Frame } from "./frame";
import { Device } from "./devices";
import { WaitForFunctionOptions } from "./selectors";
import { PuppeteerEventEmitter, EventHandlerFn } from "./events";
import { TimeoutSettings, FileChooser } from "./extras";
import { HTTPRequest, HTTPResponse } from "./network";
import { Tracing } from "./tracing";
import { Coverage } from "./coverage";

const PptrTimespec = extern struct {
    tv_sec: isize = 0,
    tv_nsec: isize = 0,
};

pub struct Page {
    session: CDPSession = .{},
    main_frame: Frame = .{},
    kb: Keyboard = .{},
    mouse_ctrl: Mouse = .{},
    touch_ctrl: Touchscreen = .{},
    tracing_ctrl: Tracing = .{},
    coverage_ctrl: Coverage = .{},
    current_viewport: Viewport = .{},
    extra_headers: [16]HttpHeader = undefined,
    extra_headers_len: usize = 0,
    request_interception_enabled: bool = false,
    cookies_store: [32]Cookie = undefined,
    cookies_len: usize = 0,
    cookie_text_buf: [4096]u8 = undefined,
    cookie_text_len: usize = 0,
    timeout_settings: TimeoutSettings = .{},
    emitter: PuppeteerEventEmitter = .{},
    js_enabled: bool = true,
    bypass_service_worker: bool = false,
    bypass_csp: bool = false,
    cache_enabled: bool = true,
    offline_mode_enabled: bool = false,
    drag_interception_enabled: bool = false,
    has_credentials: bool = false,
    auth_credentials: Credentials = .{},
    exposed_functions: [16][]const u8 = undefined,
    exposed_functions_len: usize = 0,
    workers_list: [8]WebWorkerInfo = undefined,
    workers_len: usize = 0,
    frame_ptrs: [17]*Frame = undefined,
    child_frame_pool: [16]Frame = undefined,
    child_frame_id_buf: [16][128]u8 = undefined,
    child_frame_url_buf: [16][512]u8 = undefined,
    child_frame_name_buf: [16][128]u8 = undefined,
    child_frame_pool_len: usize = 0,
    recorded_requests: [16]HTTPRequest = undefined,
    recorded_requests_len: usize = 0,
    recorded_responses: [16]HTTPResponse = undefined,
    recorded_responses_len: usize = 0,
    inflight_requests: u32 = 0,
    dialog_subscribed: bool = false,
    console_subscribed: bool = false,
    fetch_auth_subscribed: bool = false,
    closed: bool = false,

    pub static fn init(
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        target_id: []const u8,
    ): Page {
        let p = Page{
            session: CDPSession.init(endpoint, session_id, "page", target_id, ""),
            closed: false,
        };
        p.main_frame = Frame.init(&p.session, target_id, "");
        p.kb = Keyboard.init(&p.session);
        p.mouse_ctrl = Mouse.init(&p.session);
        p.touch_ctrl = Touchscreen.init(&p.session);
        p.tracing_ctrl = Tracing.init(&p.session);
        p.coverage_ctrl = Coverage.init(&p.session);
        return p;
    }

    /// Rebind internal self-referential pointers after Page struct has been moved into final storage.
    pub fn bindSelf(*_) {
        _.main_frame.session = &_.session;
        _.kb.session = &_.session;
        _.mouse_ctrl.session = &_.session;
        _.mouse_ctrl.keyboard = &_.kb;
        _.touch_ctrl.session = &_.session;
        _.tracing_ctrl.session = &_.session;
        _.coverage_ctrl.bindSession(&_.session);
    }

    pub fn deinit(*_) {
        if (_.closed) return;
        _.closed = true;
        _.main_frame.detached_flag = true;
        _.session.detach() catch {};
    }

    ~init() {
        _.deinit();
    }

    pub fn isClosed(): bool {
        return _.closed || _.session.detached();
    }

    pub fn mainFrame(*_): *Frame {
        _.bindSelf();
        return &_.main_frame;
    }

    pub fn keyboard(*_): *Keyboard {
        _.bindSelf();
        return &_.kb;
    }

    pub fn mouse(*_): *Mouse {
        _.bindSelf();
        _.mouse_ctrl.x = _.session.mouse_x;
        _.mouse_ctrl.y = _.session.mouse_y;
        return &_.mouse_ctrl;
    }

    pub fn touchscreen(*_): *Touchscreen {
        _.bindSelf();
        return &_.touch_ctrl;
    }

    pub fn createCDPSession(*_, child_session_id: []const u8): CDPSession!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const sid = if (child_session_id.len > 0) child_session_id else _.session.id();
        if (sid.len > 0 && !_.session.endpoint.hasActiveSession(sid)) {
            _.session.endpoint.createSession(sid, "page", _.session.targetId(), _.session.id()) catch |e| {
                return mapCdpError(e);
            };
        }
        return CDPSession.init(_.session.endpoint, sid, "page", _.session.targetId(), _.session.id());
    }

    pub fn url(): []const u8 {
        return _.main_frame.url();
    }

    pub fn title(*_, out_buf: []u8): ([]const u8)!PuppeteerError {
        _.bindSelf();
        return _.main_frame.title(out_buf);
    }

    pub fn content(*_, out_buf: []u8): ([]const u8)!PuppeteerError {
        _.bindSelf();
        return _.main_frame.content(out_buf);
    }

    pub fn setContent(*_, html: []const u8): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.setContent(html);
    }

    pub fn goto(*_, target_url: []const u8, options: GoToOptions): (HTTPResponse?)!PuppeteerError {
        _.bindSelf();
        _.main_frame.goto(target_url, options)?;
        const final_url = _.main_frame.url();
        if (std.mem.eql(u8, final_url, "about:blank") || std.mem.eql(u8, target_url, "about:blank")) {
            return null;
        }
        let i: usize = _.recorded_responses_len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.recorded_responses[i].url(), final_url)
                || std.mem.eql(u8, _.recorded_responses[i].url(), target_url))
            {
                return _.recorded_responses[i];
            }
        }
        return HTTPResponse{
            url_str: if (final_url.len > 0) final_url else target_url,
            status_code: 200,
            status_text_str: "OK",
        };
    }

    fn navigateHistory(*_, delta: i32): void!PuppeteerError {
        _.bindSelf();
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const is_live = _.session.endpoint.transport_fn != null;
        if (is_live) {
            let fbuf: [512]u8 = undefined;
            const req_id = _.session.send("Page.getNavigationHistory", "{}", &fbuf) catch 0;
            if (req_id > 0) {
                if (resp := _.session.endpoint.takeResponse(req_id)) {
                    if (!resp.is_error && resp.result_json.len > 0) {
                        if (idx_str := CdpFrameScanner.extractTopLevelField(resp.result_json, "currentIndex", false)) {
                            const cur_idx = std.fmt.parseInt(i32, idx_str, 10) catch -1;
                            const target_idx = cur_idx + delta;
                            if (cur_idx >= 0 && target_idx >= 0) {
                                if (arr := CdpFrameScanner.extractTopLevelField(resp.result_json, "entries", false)) {
                                    if (arr.len >= 2 && arr[0] == '[') {
                                        let i: usize = 1;
                                        let entry_pos: i32 = 0;
                                        while (i < arr.len) {
                                            while (i < arr.len && arr[i] != '{' && arr[i] != ']') : (i += 1) {}
                                            if (i >= arr.len || arr[i] == ']') break;
                                            const obj_start = i;
                                            let depth: usize = 0;
                                            let in_str = false;
                                            let esc = false;
                                            while (i < arr.len) : (i += 1) {
                                                const ch = arr[i];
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
                                            if (entry_pos == target_idx) {
                                                const entry_obj = arr[obj_start..i];
                                                const eid_str = CdpFrameScanner.extractTopLevelField(entry_obj, "id", false) orelse "";
                                                const eurl = CdpFrameScanner.extractTopLevelField(entry_obj, "url", true) orelse "";
                                                if (eid_str.len > 0) {
                                                    let pbuf: [128]u8 = undefined;
                                                    const params = std.fmt.bufPrint(&pbuf, "{{\"entryId\":{s}}}", .{eid_str}) catch return PuppeteerError.BufferTooSmall;
                                                    const nav_id = _.session.send("Page.navigateToHistoryEntry", params, &fbuf)?;
                                                    const _nav_resp = _.session.endpoint.takeResponse(nav_id);
                                                    * = _nav_resp;
                                                    if (eurl.len > 0) {
                                                        _.main_frame.setUrl(eurl);
                                                    }
                                                    const _synced = _.main_frame.syncUrlFromRuntime();
                                                    * = _synced;
                                                    return;
                                                }
                                            }
                                            entry_pos += 1;
                                        }
                                        return;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        let buf: [128]u8 = undefined;
        const js = if (delta < 0) "history.back()" else "history.forward()";
        const _ign = _.evaluate(js, &buf)?;
        * = _ign;
        if (is_live) {
            const _synced2 = _.main_frame.syncUrlFromRuntime();
            * = _synced2;
        }
    }

    pub fn goBack(*_): void!PuppeteerError {
        return _.navigateHistory(-1);
    }

    pub fn goForward(*_): void!PuppeteerError {
        return _.navigateHistory(1);
    }

    pub fn reload(*_, ignore_cache: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [128]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = if (ignore_cache) "{\"ignoreCache\":true}" else "{\"ignoreCache\":false}";
        * = pbuf;
        const _ign_3 = _.session.send("Page.reload", params, &fbuf)?;
        * = _ign_3;
    }

    pub fn evaluate(*_, expression: []const u8, out_buf: []u8): EvaluateResult!PuppeteerError {
        _.bindSelf();
        return _.main_frame.evaluate(expression, out_buf);
    }

    pub fn evaluateOnNewDocument(*_, script: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let fbuf: [2560]u8 = undefined;
        const en_id = _.session.send("Page.enable", "{}", &fbuf)?;
        const _en_resp = _.session.endpoint.takeResponse(en_id);
        * = _en_resp;

        let pbuf: [2048]u8 = undefined;
        let pos: usize = 0;
        const prefix = "{\"source\":\"";
        @memcpy(pbuf[0..prefix.len], prefix);
        pos = prefix.len;
        for (b of script) {
            if (b == '"' || b == '\\') {
                if (pos + 2 > pbuf.len - 2) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = '\\';
                pbuf[pos + 1] = b;
                pos += 2;
            } else if (b == '\n') {
                if (pos + 2 > pbuf.len - 2) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = '\\';
                pbuf[pos + 1] = 'n';
                pos += 2;
            } else if (b == '\r') {
                if (pos + 2 > pbuf.len - 2) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = '\\';
                pbuf[pos + 1] = 'r';
                pos += 2;
            } else if (b == '\t') {
                if (pos + 2 > pbuf.len - 2) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = '\\';
                pbuf[pos + 1] = 't';
                pos += 2;
            } else {
                if (pos + 1 > pbuf.len - 2) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = b;
                pos += 1;
            }
        }
        pbuf[pos] = '"';
        pbuf[pos + 1] = '}';
        pos += 2;

        const req_id = _.session.send("Page.addScriptToEvaluateOnNewDocument", pbuf[0..pos], &fbuf)?;
        const _resp = _.session.endpoint.takeResponse(req_id);
        * = _resp;
    }

    pub fn setViewport(*_, vp: Viewport): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.current_viewport = vp;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const mob_str: []const u8 = if (vp.is_mobile) "true" else "false";
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"width\":{d},\"height\":{d},\"deviceScaleFactor\":{d:.2},\"mobile\":{s}}}",
            .{ vp.width, vp.height, vp.device_scale_factor, mob_str },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_5 = _.session.send("Emulation.setDeviceMetricsOverride", params, &fbuf)?;
        * = _ign_5;
        const touch_params = if (vp.has_touch) "{\"enabled\":true}" else "{\"enabled\":false}";
        const _ign_6 = _.session.send("Emulation.setTouchEmulationEnabled", touch_params, &fbuf)?;
        * = _ign_6;
    }

    pub fn viewport(): Viewport {
        return _.current_viewport;
    }

    pub fn emulate(*_, device: Device): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.setViewport(device.viewport)?;
        if (device.user_agent.len > 0) {
            _.setUserAgent(device.user_agent)?;
        }
    }

    pub fn screenshot(*_, options: ScreenshotOptions, out_buf: []u8): ([]const u8)!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const fmt = if (options.format.len > 0) options.format else "png";
        const from_surf: []const u8 = if (options.from_surface) "true" else "false";
        const beyond: []const u8 = if (options.full_page || options.capture_beyond_viewport) "true" else "false";
        let pos: usize = 0;
        const head = std.fmt.bufPrint(
            &pbuf,
            "{{\"format\":\"{s}\",\"fromSurface\":{s},\"captureBeyondViewport\":{s}",
            .{ fmt, from_surf, beyond },
        ) catch return PuppeteerError.BufferTooSmall;
        pos += head.len;
        if (std.mem.eql(u8, fmt, "jpeg") || std.mem.eql(u8, fmt, "webp")) {
            const q_part = std.fmt.bufPrint(pbuf[pos..], ",\"quality\":{d}", .{options.quality}) catch return PuppeteerError.BufferTooSmall;
            pos += q_part.len;
        }
        if (clip := options.clip) {
            const sc = if (clip.scale > 0.0) clip.scale else 1.0;
            const c_part = std.fmt.bufPrint(
                pbuf[pos..],
                ",\"clip\":{{\"x\":{d:.2},\"y\":{d:.2},\"width\":{d:.2},\"height\":{d:.2},\"scale\":{d:.2}}}",
                .{ clip.x, clip.y, clip.width, clip.height, sc },
            ) catch return PuppeteerError.BufferTooSmall;
            pos += c_part.len;
        }
        if (pos >= pbuf.len) return PuppeteerError.BufferTooSmall;
        pbuf[pos] = '}';
        pos += 1;

        const req_id = _.session.send("Page.captureScreenshot", pbuf[0..pos], &fbuf)?;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            const data = CdpFrameScanner.extractTopLevelField(resp.result_json, "data", true) orelse "";
            const n = if (data.len <= out_buf.len) data.len else out_buf.len;
            if (n > 0) @memcpy(out_buf[0..n], data[0..n]);
            return out_buf[0..n];
        }
        return out_buf[0..0];
    }

    pub fn pdf(*_, options: PdfOptions, out_buf: []u8): ([]const u8)!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const req = PageDomain.printToPDF(
            _.session.endpoint.allocateId(),
            _.session.id(),
            PagePrintToPdfParams{
                landscape: options.landscape,
                print_background: options.print_background,
                scale: options.scale,
                paper_width: options.paper_width,
                paper_height: options.paper_height,
            },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const req_id = _.session.send(req.method, req.params_json, &fbuf)?;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            const data = CdpFrameScanner.extractTopLevelField(resp.result_json, "data", true) orelse "";
            const n = if (data.len <= out_buf.len) data.len else out_buf.len;
            if (n > 0) @memcpy(out_buf[0..n], data[0..n]);
            return out_buf[0..n];
        }
        return out_buf[0..0];
    }

    pub fn querySelector(*_, selector: []const u8): ElementHandle!PuppeteerError {
        _.bindSelf();
        return _.main_frame.querySelector(selector);
    }

    pub fn querySelectorAll(*_, selector: []const u8, out_handles: []ElementHandle): usize!PuppeteerError {
        _.bindSelf();
        return _.main_frame.querySelectorAll(selector, out_handles);
    }

    pub fn waitForSelector(*_, selector: []const u8, options: WaitForSelectorOptions): ElementHandle!PuppeteerError {
        _.bindSelf();
        return _.main_frame.waitForSelector(selector, options);
    }

    pub fn waitForFunction(*_, expression: []const u8, options: WaitForFunctionOptions, out_buf: []u8): EvaluateResult!PuppeteerError {
        _.bindSelf();
        return _.main_frame.waitForFunction(expression, options, out_buf);
    }

    pub fn click(*_, selector: []const u8, options: ClickOptions): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.click(selector, options);
    }

    pub fn typeText(*_, selector: []const u8, text: []const u8, options: TypeOptions): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.typeText(selector, text, options);
    }

    pub fn focus(*_, selector: []const u8): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.focus(selector);
    }

    pub fn hover(*_, selector: []const u8): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.hover(selector);
    }

    pub fn tap(*_, selector: []const u8): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.tap(selector);
    }

    pub fn setExtraHttpHeaders(*_, headers: []const HttpHeader): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const count = if (headers.len <= 16) headers.len else 16;
        let i: usize = 0;
        while (i < count) {
            _.extra_headers[i] = headers[i];
            i += 1;
        }
        _.extra_headers_len = count;

        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const net_req = NetworkDomain.enable(
            _.session.endpoint.allocateId(),
            _.session.id(),
            NetworkEnableParams{},
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const _ign_7 = _.session.send(net_req.method, net_req.params_json, &fbuf)?;
        * = _ign_7;

        let hbuf: [2048]u8 = undefined;
        let pos: usize = 0;
        const prefix = "{\"headers\":{";
        @memcpy(hbuf[0..prefix.len], prefix);
        pos += prefix.len;
        let k: usize = 0;
        while (k < count) {
            if (k > 0) {
                hbuf[pos] = ',';
                pos += 1;
            }
            const entry = std.fmt.bufPrint(
                hbuf[pos..],
                "\"{s}\":\"{s}\"",
                .{ headers[k].name, headers[k].value },
            ) catch return PuppeteerError.BufferTooSmall;
            pos += entry.len;
            k += 1;
        }
        const suffix = "}}";
        if (pos + suffix.len > hbuf.len) return PuppeteerError.BufferTooSmall;
        @memcpy(hbuf[pos .. pos + suffix.len], suffix);
        pos += suffix.len;
        const _ign_8 = _.session.send("Network.setExtraHTTPHeaders", hbuf[0..pos], &fbuf)?;
        * = _ign_8;
    }

    pub fn setRequestInterception(*_, enabled: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.request_interception_enabled = enabled;
        let fbuf: [512]u8 = undefined;
        if (enabled) {
            const _ign_9 = _.session.send("Fetch.enable", "{\"patterns\":[{\"urlPattern\":\"*\"}]}", &fbuf)?;
            * = _ign_9;
        } else {
            const _ign_10 = _.session.send("Fetch.disable", "{}", &fbuf)?;
            * = _ign_10;
        }
    }

    pub fn setUserAgent(*_, user_agent: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"userAgent\":\"{s}\"}}",
            .{user_agent},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_11 = _.session.send("Emulation.setUserAgentOverride", params, &fbuf)?;
        * = _ign_11;
    }

    fn copyCookieStr(*_, s: []const u8): []const u8 {
        if (s.len == 0) return "";
        if (_.cookie_text_len + s.len > _.cookie_text_buf.len) return "";
        const start = _.cookie_text_len;
        @memcpy(_.cookie_text_buf[start .. start + s.len], s);
        _.cookie_text_len += s.len;
        return _.cookie_text_buf[start .. start + s.len];
    }

    pub fn setCookie(*_, cookie_list: []const CookieParam): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        for (c of cookie_list) {
            let pos: usize = 0;
            const nv = std.fmt.bufPrint(&pbuf, "{{\"name\":\"{s}\",\"value\":\"{s}\"", .{ c.name, c.value }) catch return PuppeteerError.BufferTooSmall;
            pos += nv.len;
            if (c.url.len > 0) {
                const u_part = std.fmt.bufPrint(pbuf[pos..], ",\"url\":\"{s}\"", .{c.url}) catch return PuppeteerError.BufferTooSmall;
                pos += u_part.len;
            }
            if (c.domain.len > 0) {
                const d_part = std.fmt.bufPrint(pbuf[pos..], ",\"domain\":\"{s}\"", .{c.domain}) catch return PuppeteerError.BufferTooSmall;
                pos += d_part.len;
            }
            if (c.path.len > 0) {
                const p_part = std.fmt.bufPrint(pbuf[pos..], ",\"path\":\"{s}\"", .{c.path}) catch return PuppeteerError.BufferTooSmall;
                pos += p_part.len;
            }
            if (c.same_site.len > 0) {
                const ss_part = std.fmt.bufPrint(pbuf[pos..], ",\"sameSite\":\"{s}\"", .{c.same_site}) catch return PuppeteerError.BufferTooSmall;
                pos += ss_part.len;
            }
            if (c.expires > 0.0) {
                const exp_part = std.fmt.bufPrint(pbuf[pos..], ",\"expires\":{d:.0}", .{c.expires}) catch return PuppeteerError.BufferTooSmall;
                pos += exp_part.len;
            }
            const tail = std.fmt.bufPrint(
                pbuf[pos..],
                ",\"httpOnly\":{s},\"secure\":{s}}}",
                .{ if (c.http_only) "true" else "false", if (c.secure) "true" else "false" },
            ) catch return PuppeteerError.BufferTooSmall;
            pos += tail.len;
            const _ign_12 = _.session.send("Network.setCookie", pbuf[0..pos], &fbuf)?;
            * = _ign_12;
            if (_.cookies_len < 32) {
                _.cookies_store[_.cookies_len] = Cookie{
                    name: c.name,
                    value: c.value,
                    domain: c.domain,
                    path: c.path,
                    http_only: c.http_only,
                    secure: c.secure,
                    same_site: c.same_site,
                    expires: c.expires,
                };
                _.cookies_len += 1;
            }
        }
    }

    pub fn cookies(*_): []const Cookie {
        if (!_.isClosed() && _.session.endpoint.state == CdpConnectionState.Connected && _.session.endpoint.transport_fn != null) {
            let fbuf: [512]u8 = undefined;
            const cmd_id = _.session.send("Network.getCookies", "{}", &fbuf) catch 0;
            if (cmd_id > 0) {
                if (resp := _.session.endpoint.takeResponse(cmd_id)) {
                    if (!resp.is_error && resp.result_json.len > 0) {
                        if (arr := CdpFrameScanner.extractTopLevelField(resp.result_json, "cookies", false)) {
                            if (arr.len >= 2 && arr[0] == '[') {
                                _.cookies_len = 0;
                                _.cookie_text_len = 0;
                                let i: usize = 1;
                                while (i < arr.len && _.cookies_len < 32) {
                                    while (i < arr.len && arr[i] != '{' && arr[i] != ']') : (i += 1) {}
                                    if (i >= arr.len || arr[i] == ']') break;
                                    const obj_start = i;
                                    let depth: usize = 0;
                                    let in_str = false;
                                    let esc = false;
                                    while (i < arr.len) : (i += 1) {
                                        const ch = arr[i];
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
                                    const cobj = arr[obj_start..i];
                                    const cname = CdpFrameScanner.extractTopLevelField(cobj, "name", true) orelse "";
                                    const cval = CdpFrameScanner.extractTopLevelField(cobj, "value", true) orelse "";
                                    const cdom = CdpFrameScanner.extractTopLevelField(cobj, "domain", true) orelse "";
                                    const cpath = CdpFrameScanner.extractTopLevelField(cobj, "path", true) orelse "/";
                                    const cho = CdpFrameScanner.extractTopLevelField(cobj, "httpOnly", false) orelse "false";
                                    const csec = CdpFrameScanner.extractTopLevelField(cobj, "secure", false) orelse "false";
                                    const css = CdpFrameScanner.extractTopLevelField(cobj, "sameSite", true) orelse "Lax";
                                    if (cname.len > 0) {
                                        _.cookies_store[_.cookies_len] = Cookie{
                                            name: _.copyCookieStr(cname),
                                            value: _.copyCookieStr(cval),
                                            domain: _.copyCookieStr(cdom),
                                            path: _.copyCookieStr(cpath),
                                            http_only: std.mem.eql(u8, cho, "true"),
                                            secure: std.mem.eql(u8, csec, "true"),
                                            same_site: _.copyCookieStr(css),
                                            expires: -1.0,
                                        };
                                        _.cookies_len += 1;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return _.cookies_store[0.._.cookies_len];
    }

    pub fn deleteCookie(*_, name: []const u8, domain: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"name\":\"{s}\",\"domain\":\"{s}\"}}",
            .{ name, domain },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_13 = _.session.send("Network.deleteCookies", params, &fbuf)?;
        * = _ign_13;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.cookies_len) {
            if (!std.mem.eql(u8, _.cookies_store[read_idx].name, name)) {
                _.cookies_store[write_idx] = _.cookies_store[read_idx];
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.cookies_len = write_idx;
    }

    pub fn accessibilitySnapshot(*_, options: AccessibilitySnapshotOptions): AccessibilitySnapshot!PuppeteerError {
        _.bindSelf();
        return _.main_frame.accessibilitySnapshot(options);
    }

    pub fn tracing(*_): *Tracing {
        _.bindSelf();
        return &_.tracing_ctrl;
    }

    pub fn coverage(*_): *Coverage {
        _.bindSelf();
        return &_.coverage_ctrl;
    }

    pub fn setDefaultTimeout(*_, timeout_ms: u32) {
        _.timeout_settings.setDefaultTimeout(timeout_ms);
    }

    pub fn setDefaultNavigationTimeout(*_, timeout_ms: u32) {
        _.timeout_settings.setDefaultNavigationTimeout(timeout_ms);
    }

    pub fn getDefaultTimeout(): u32 {
        return _.timeout_settings.timeout();
    }

    pub fn getDefaultNavigationTimeout(): u32 {
        return _.timeout_settings.navigationTimeout();
    }

    static fn onCdpDialogOpening(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.isClosed()) return;
        * = self.emitter.emit("dialog", ev.params_json);
    }

    fn ensureDialogListener(*_) {
        if (_.dialog_subscribed || _.isClosed()) return;
        if (_.session.endpoint.state != CdpConnectionState.Connected) return;
        _.dialog_subscribed = true;
        _.session.on("Page.javascriptDialogOpening", Page.onCdpDialogOpening, unsafe { @intFromPtr(_) }) catch {};
        if (_.session.endpoint.transport_fn != null) {
            let fbuf: [256]u8 = undefined;
            const _c = _.session.send("Page.enable", "{}", &fbuf) catch 0;
            * = _c;
        }
    }

    static fn onCdpConsoleApiCalled(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.isClosed()) return;
        * = self.emitter.emit("console", ev.params_json);
    }

    fn ensureConsoleListener(*_) {
        if (_.console_subscribed || _.isClosed() || _.session.endpoint.state != CdpConnectionState.Connected) return;
        _.console_subscribed = true;
        _.session.on("Runtime.consoleAPICalled", Page.onCdpConsoleApiCalled, unsafe { @intFromPtr(_) }) catch {};
        if (_.session.endpoint.transport_fn != null) {
            let fbuf: [256]u8 = undefined;
            const _c = _.session.send("Runtime.enable", "{}", &fbuf) catch 0;
            * = _c;
        }
    }

    pub fn on(*_, event_name: []const u8, handler: EventHandlerFn, ctx: usize): bool {
        if (std.mem.eql(u8, event_name, "dialog")) {
            _.ensureDialogListener();
        } else if (std.mem.eql(u8, event_name, "console")) {
            _.ensureConsoleListener();
        }
        return _.emitter.on(event_name, handler, ctx);
    }

    pub fn once(*_, event_name: []const u8, handler: EventHandlerFn, ctx: usize): bool {
        if (std.mem.eql(u8, event_name, "dialog")) {
            _.ensureDialogListener();
        } else if (std.mem.eql(u8, event_name, "console")) {
            _.ensureConsoleListener();
        }
        return _.emitter.once(event_name, handler, ctx);
    }

    pub fn off(*_, event_name: []const u8, handler: EventHandlerFn) {
        _.emitter.off(event_name, handler);
    }

    pub fn emit(*_, event_name: []const u8, payload: []const u8): bool {
        return _.emitter.emit(event_name, payload);
    }

    // --- Emulation & Environment ---

    pub fn emulateMediaType(*_, media_type: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"media\":\"{s}\"}}", .{media_type}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setEmulatedMedia", params, &fbuf)?;
        * = _ign;
    }

    pub fn emulateLocale(*_, locale: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"locale\":\"{s}\"}}", .{locale}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setLocaleOverride", params, &fbuf)?;
        * = _ign;
    }

    pub fn emulateFocusedPage(*_, enabled: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [128]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"enabled\":{s}}}", .{if (enabled) "true" else "false"}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setFocusEmulationEnabled", params, &fbuf)?;
        * = _ign;
    }

    pub fn emulateIdleState(*_, is_user_active: bool, is_screen_unlocked: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [128]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"isUserActive\":{s},\"isScreenUnlocked\":{s}}}",
            .{
                if (is_user_active) "true" else "false",
                if (is_screen_unlocked) "true" else "false",
            },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setIdleOverride", params, &fbuf)?;
        * = _ign;
    }

    pub fn clearIdleStateOverride(*_): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let fbuf: [512]u8 = undefined;
        const _ign = _.session.send("Emulation.clearIdleOverride", "{}", &fbuf)?;
        * = _ign;
    }

    pub fn emulateMediaFeatures(*_, features: []const MediaFeature): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        let pos: usize = 0;
        const prefix = "{\"features\":[";
        @memcpy(pbuf[0..prefix.len], prefix);
        pos = prefix.len;
        let i: usize = 0;
        while (i < features.len) {
            if (i > 0) {
                if (pos >= pbuf.len) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = ',';
                pos += 1;
            }
            const item = std.fmt.bufPrint(
                pbuf[pos..],
                "{{\"name\":\"{s}\",\"value\":\"{s}\"}}",
                .{ features[i].name, features[i].value },
            ) catch return PuppeteerError.BufferTooSmall;
            pos += item.len;
            i += 1;
        }
        const suffix = "]}";
        if (pos + suffix.len > pbuf.len) return PuppeteerError.BufferTooSmall;
        @memcpy(pbuf[pos .. pos + suffix.len], suffix);
        pos += suffix.len;
        const _ign = _.session.send("Emulation.setEmulatedMedia", pbuf[0..pos], &fbuf)?;
        * = _ign;
    }

    pub fn emulateTimezone(*_, timezone_id: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"timezoneId\":\"{s}\"}}", .{timezone_id}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setTimezoneOverride", params, &fbuf)?;
        * = _ign;
    }

    pub fn emulateVisionDeficiency(*_, vision_type: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const vtype = if (vision_type.len > 0) vision_type else "none";
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"type\":\"{s}\"}}", .{vtype}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setEmulatedVisionDeficiency", params, &fbuf)?;
        * = _ign;
    }

    pub fn emulateCPUThrottling(*_, factor: f64): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const rate = if (factor < 1.0) 1.0 else factor;
        let pbuf: [128]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"rate\":{d:.2}}}", .{rate}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setCPUThrottlingRate", params, &fbuf)?;
        * = _ign;
    }

    pub fn emulateNetworkConditions(*_, conditions: NetworkConditions): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.offline_mode_enabled = conditions.offline;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const off_str: []const u8 = if (conditions.offline) "true" else "false";
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"offline\":{s},\"latency\":{d:.2},\"downloadThroughput\":{d:.2},\"uploadThroughput\":{d:.2}}}",
            .{ off_str, conditions.latency, conditions.download_throughput, conditions.upload_throughput },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Network.emulateNetworkConditions", params, &fbuf)?;
        * = _ign;
    }

    pub fn setGeolocation(*_, options: GeolocationOptions): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        if (options.latitude < -90.0 || options.latitude > 90.0 || options.longitude < -180.0 || options.longitude > 180.0) {
            return PuppeteerError.InvalidArgument;
        }
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"latitude\":{d:.6},\"longitude\":{d:.6},\"accuracy\":{d:.2}}}",
            .{ options.latitude, options.longitude, options.accuracy },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Emulation.setGeolocationOverride", params, &fbuf)?;
        * = _ign;
    }

    pub fn setOfflineMode(*_, enabled: bool): void!PuppeteerError {
        return _.emulateNetworkConditions(NetworkConditions{
            offline: enabled,
            download_throughput: -1.0,
            upload_throughput: -1.0,
            latency: 0.0,
        });
    }

    pub fn setCacheEnabled(*_, enabled: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.cache_enabled = enabled;
        let fbuf: [512]u8 = undefined;
        const params = if (enabled) "{\"cacheDisabled\":false}" else "{\"cacheDisabled\":true}";
        const _ign = _.session.send("Network.setCacheDisabled", params, &fbuf)?;
        * = _ign;
    }

    pub fn setBypassCSP(*_, enabled: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.bypass_csp = enabled;
        let fbuf: [512]u8 = undefined;
        const params = if (enabled) "{\"enabled\":true}" else "{\"enabled\":false}";
        const _ign = _.session.send("Page.setBypassCSP", params, &fbuf)?;
        * = _ign;
    }

    pub fn setJavaScriptEnabled(*_, enabled: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.js_enabled = enabled;
        let fbuf: [512]u8 = undefined;
        const params = if (enabled) "{\"value\":false}" else "{\"value\":true}";
        const _ign = _.session.send("Emulation.setScriptExecutionDisabled", params, &fbuf)?;
        * = _ign;
    }

    pub fn isJavaScriptEnabled(): bool {
        return _.js_enabled;
    }

    pub fn setBypassServiceWorker(*_, bypass: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.bypass_service_worker = bypass;
        let fbuf: [512]u8 = undefined;
        const params = if (bypass) "{\"bypass\":true}" else "{\"bypass\":false}";
        const _ign = _.session.send("Network.setBypassServiceWorker", params, &fbuf)?;
        * = _ign;
    }

    pub fn isServiceWorkerBypassed(): bool {
        return _.bypass_service_worker;
    }

    pub fn setDragInterception(*_, enabled: bool): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        _.drag_interception_enabled = enabled;
        let fbuf: [512]u8 = undefined;
        const params = if (enabled) "{\"enabled\":true}" else "{\"enabled\":false}";
        const _ign = _.session.send("Input.setInterceptDrags", params, &fbuf)?;
        * = _ign;
    }

    pub fn isDragInterceptionEnabled(): bool {
        return _.drag_interception_enabled;
    }

    static fn onCdpFetchRequestPaused(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.isClosed()) return;
        const req_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "requestId", true) orelse return;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"requestId\":\"{s}\"}}", .{req_id}) catch return;
        const _ign = self.session.send("Fetch.continueRequest", params, &fbuf) catch 0;
        * = _ign;
    }

    static fn onCdpFetchAuthRequired(ctx: usize, ev: CdpEvent) {
        if (ctx == 0) return;
        let self: *Page = unsafe { @ptrFromInt(ctx) };
        if (self.isClosed()) return;
        const req_id = CdpFrameScanner.extractTopLevelField(ev.params_json, "requestId", true) orelse return;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const params = if (self.has_credentials)
            std.fmt.bufPrint(
                &pbuf,
                "{{\"requestId\":\"{s}\",\"authChallengeResponse\":{{\"response\":\"ProvideCredentials\",\"username\":\"{s}\",\"password\":\"{s}\"}}}}",
                .{ req_id, self.auth_credentials.username, self.auth_credentials.password },
            ) catch return
        else
            std.fmt.bufPrint(
                &pbuf,
                "{{\"requestId\":\"{s}\",\"authChallengeResponse\":{{\"response\":\"CancelAuth\"}}}}",
                .{req_id},
            ) catch return;
        const _ign = self.session.send("Fetch.continueWithAuth", params, &fbuf) catch 0;
        * = _ign;
    }

    pub fn authenticate(*_, credentials: Credentials?): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let fbuf: [512]u8 = undefined;
        if (creds := credentials) {
            _.has_credentials = true;
            _.auth_credentials = creds;
            if (!_.fetch_auth_subscribed && _.session.endpoint.state == CdpConnectionState.Connected) {
                _.fetch_auth_subscribed = true;
                _.session.on("Fetch.requestPaused", Page.onCdpFetchRequestPaused, unsafe { @intFromPtr(_) }) catch {};
                _.session.on("Fetch.authRequired", Page.onCdpFetchAuthRequired, unsafe { @intFromPtr(_) }) catch {};
            }
            const _ign = _.session.send("Fetch.enable", "{\"handleAuthRequests\":true}", &fbuf)?;
            * = _ign;
        } else {
            _.has_credentials = false;
            _.auth_credentials = Credentials{};
            const _ign = _.session.send("Fetch.disable", "{}", &fbuf)?;
            * = _ign;
        }
    }

    // --- Interaction, Navigation, Frames, Workers & Metrics ---

    pub fn bringToFront(*_): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let fbuf: [512]u8 = undefined;
        const _ign = _.session.send("Page.bringToFront", "{}", &fbuf)?;
        * = _ign;
    }

    pub fn evalOnSelector(
        *_,
        selector: []const u8,
        page_function: []const u8,
        out_buf: []u8,
    ): EvaluateResult!PuppeteerError {
        _.bindSelf();
        return _.main_frame.evalOnSelector(selector, page_function, out_buf);
    }

    pub fn evalOnSelectorAll(
        *_,
        selector: []const u8,
        page_function: []const u8,
        out_buf: []u8,
    ): EvaluateResult!PuppeteerError {
        _.bindSelf();
        return _.main_frame.evalOnSelectorAll(selector, page_function, out_buf);
    }

    pub fn select(
        *_,
        selector: []const u8,
        values: []const []const u8,
        out_buf: []u8,
    ): ([]const u8)!PuppeteerError {
        _.bindSelf();
        return _.main_frame.select(selector, values, out_buf);
    }

    pub fn addScriptTag(*_, url_or_content: []const u8, is_url: bool): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.addScriptTag(url_or_content, is_url);
    }

    pub fn addStyleTag(*_, url_or_content: []const u8, is_url: bool): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.addStyleTag(url_or_content, is_url);
    }

    pub fn exposeFunction(*_, name: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"name\":\"{s}\"}}", .{name}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Runtime.addBinding", params, &fbuf)?;
        * = _ign;
        if (_.exposed_functions_len < 16) {
            _.exposed_functions[_.exposed_functions_len] = name;
            _.exposed_functions_len += 1;
        }
    }

    pub fn removeExposedFunction(*_, name: []const u8): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        if (_.session.endpoint.transport_fn != null) {
            let expr_buf: [512]u8 = undefined;
            let eval_buf: [128]u8 = undefined;
            const expr = std.fmt.bufPrint(
                &expr_buf,
                "(() => {{ delete globalThis['{s}']; if (typeof window !== 'undefined') delete window['{s}']; }})()",
                .{ name, name },
            ) catch "";
            if (expr.len > 0) {
                * = _.evaluate(expr, &eval_buf) catch EvaluateResult{};
            }
        }
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(&pbuf, "{{\"name\":\"{s}\"}}", .{name}) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.session.send("Runtime.removeBinding", params, &fbuf)?;
        * = _ign;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.exposed_functions_len) {
            if (!std.mem.eql(u8, _.exposed_functions[read_idx], name)) {
                _.exposed_functions[write_idx] = _.exposed_functions[read_idx];
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.exposed_functions_len = write_idx;
    }

    pub fn metrics(*_): PageMetrics!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let fbuf: [512]u8 = undefined;
        const req_id = _.session.send("Performance.getMetrics", "{}", &fbuf)?;
        let out = PageMetrics{};
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            if (m_arr := CdpFrameScanner.extractTopLevelField(resp.result_json, "metrics", false)) {
                let i: usize = 0;
                while (i < m_arr.len) {
                    if (m_arr[i] == '{') {
                        const start = i;
                        let depth: i32 = 0;
                        let in_str = false;
                        while (i < m_arr.len) {
                            const ch = m_arr[i];
                            if (ch == '"' && (i == 0 || m_arr[i - 1] != '\\')) {
                                in_str = !in_str;
                            } else if (!in_str) {
                                if (ch == '{') depth += 1;
                                if (ch == '}') {
                                    depth -= 1;
                                    if (depth == 0) {
                                        const obj = m_arr[start .. i + 1];
                                        const mname = CdpFrameScanner.extractTopLevelField(obj, "name", true) orelse "";
                                        const mval_str = CdpFrameScanner.extractTopLevelField(obj, "value", false) orelse "0";
                                        const mval = std.fmt.parseFloat(f64, mval_str) catch 0.0;
                                        if (std.mem.eql(u8, mname, "Timestamp")) {
                                            out.timestamp = mval;
                                        } else if (std.mem.eql(u8, mname, "Documents")) {
                                            out.documents = mval;
                                        } else if (std.mem.eql(u8, mname, "Frames")) {
                                            out.frames = mval;
                                        } else if (std.mem.eql(u8, mname, "JSEventListeners")) {
                                            out.js_event_listeners = mval;
                                        } else if (std.mem.eql(u8, mname, "Nodes")) {
                                            out.nodes = mval;
                                        } else if (std.mem.eql(u8, mname, "LayoutCount")) {
                                            out.layout_count = mval;
                                        } else if (std.mem.eql(u8, mname, "RecalcStyleCount")) {
                                            out.recalc_style_count = mval;
                                        } else if (std.mem.eql(u8, mname, "LayoutDuration")) {
                                            out.layout_duration = mval;
                                        } else if (std.mem.eql(u8, mname, "RecalcStyleDuration")) {
                                            out.recalc_style_duration = mval;
                                        } else if (std.mem.eql(u8, mname, "ScriptDuration")) {
                                            out.script_duration = mval;
                                        } else if (std.mem.eql(u8, mname, "TaskDuration")) {
                                            out.task_duration = mval;
                                        } else if (std.mem.eql(u8, mname, "JSHeapUsedSize")) {
                                            out.js_heap_used_size = mval;
                                        } else if (std.mem.eql(u8, mname, "JSHeapTotalSize")) {
                                            out.js_heap_total_size = mval;
                                        }
                                        break;
                                    }
                                }
                            }
                            i += 1;
                        }
                    }
                    i += 1;
                }
            }
        }
        return out;
    }

    pub fn workers(): []const WebWorkerInfo {
        return _.workers_list[0.._.workers_len];
    }

    pub fn registerWorker(*_, info: WebWorkerInfo) {
        if (_.workers_len < 8) {
            _.workers_list[_.workers_len] = info;
            _.workers_len += 1;
        }
    }

    fn syncChildFramesFromCdp(*_) {
        if (_.session.endpoint.transport_fn == null) return;
        let fbuf: [512]u8 = undefined;
        const req_id = _.session.send("Page.getFrameTree", "{}", &fbuf) catch return;
        const resp = _.session.endpoint.takeResponse(req_id) orelse return;
        if (resp.is_error) return;
        const tree_obj = CdpFrameScanner.extractTopLevelField(resp.result_json, "frameTree", false) orelse return;
        const children_arr = CdpFrameScanner.extractTopLevelField(tree_obj, "childFrames", false) orelse return;
        if (children_arr.len < 2 || children_arr[0] != '[') return;

        _.child_frame_pool_len = 0;
        let i: usize = 1;
        while (i < children_arr.len && _.child_frame_pool_len < 16) {
            while (i < children_arr.len && children_arr[i] != '{') : (i += 1) {}
            if (i >= children_arr.len) break;
            const obj_start = i;
            let depth: usize = 0;
            let in_str = false;
            let escaped = false;
            while (i < children_arr.len) : (i += 1) {
                const ch = children_arr[i];
                if (in_str) {
                    if (escaped) {
                        escaped = false;
                    } else if (ch == '\\') {
                        escaped = true;
                    } else if (ch == '"') {
                        in_str = false;
                    }
                } else {
                    if (ch == '"') {
                        in_str = true;
                    } else if (ch == '{') {
                        depth += 1;
                    } else if (ch == '}') {
                        depth -= 1;
                        if (depth == 0) {
                            i += 1;
                            break;
                        }
                    }
                }
            }
            const entry_obj = children_arr[obj_start..i];
            if (frame_obj := CdpFrameScanner.extractTopLevelField(entry_obj, "frame", false)) {
                if (fid := CdpFrameScanner.extractTopLevelField(frame_obj, "id", true)) {
                    const idx = _.child_frame_pool_len;
                    const id_len = if (fid.len <= _.child_frame_id_buf[idx].len) fid.len else _.child_frame_id_buf[idx].len;
                    if (id_len > 0) @memcpy(_.child_frame_id_buf[idx][0..id_len], fid[0..id_len]);
                    const stored_id = _.child_frame_id_buf[idx][0..id_len];

                    let cf = Frame.init(&_.session, stored_id, _.main_frame.frame_id);
                    if (furl := CdpFrameScanner.extractTopLevelField(frame_obj, "url", true)) {
                        const ul = if (furl.len <= cf.url_buf.len) furl.len else cf.url_buf.len;
                        if (ul > 0) @memcpy(cf.url_buf[0..ul], furl[0..ul]);
                        cf.url_len = ul;
                    }
                    if (fname := CdpFrameScanner.extractTopLevelField(frame_obj, "name", true)) {
                        const nl = if (fname.len <= _.child_frame_name_buf[idx].len) fname.len else _.child_frame_name_buf[idx].len;
                        if (nl > 0) @memcpy(_.child_frame_name_buf[idx][0..nl], fname[0..nl]);
                        cf.name_str = _.child_frame_name_buf[idx][0..nl];
                    }
                    _.child_frame_pool[idx] = cf;
                    _.child_frame_pool_len += 1;
                }
            }
        }
    }

    pub fn frames(*_): []const *Frame {
        _.bindSelf();
        _.frame_ptrs[0] = &_.main_frame;
        const children = _.main_frame.childFrames();
        let count: usize = 1;
        if (children.len > 0) {
            let i: usize = 0;
            while (i < children.len && count < 17) {
                _.frame_ptrs[count] = children[i];
                count += 1;
                i += 1;
            }
        } else if (_.session.endpoint.transport_fn != null) {
            _.syncChildFramesFromCdp();
            let i: usize = 0;
            while (i < _.child_frame_pool_len && count < 17) {
                _.child_frame_pool[i].session = &_.session;
                _.frame_ptrs[count] = &_.child_frame_pool[i];
                count += 1;
                i += 1;
            }
        }
        return _.frame_ptrs[0..count];
    }

    pub fn locator(*_, selector: []const u8): PuppeteerLocator {
        _.bindSelf();
        return _.main_frame.locator(selector);
    }

    // --- Waiters ---

    pub fn waitForNavigation(*_, options: GoToOptions): void!PuppeteerError {
        _.bindSelf();
        return _.main_frame.waitForNavigation(options);
    }

    pub fn recordRequest(*_, req: HTTPRequest) {
        if (_.recorded_requests_len < 16) {
            _.recorded_requests[_.recorded_requests_len] = req;
            _.recorded_requests_len += 1;
        }
    }

    pub fn recordResponse(*_, resp: HTTPResponse) {
        if (_.recorded_responses_len < 16) {
            _.recorded_responses[_.recorded_responses_len] = resp;
            _.recorded_responses_len += 1;
        }
    }

    pub fn waitForRequest(*_, url_pattern: []const u8, timeout_ms: u32): HTTPRequest!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const _ign_t = timeout_ms;
        * = _ign_t;
        let i: usize = 0;
        while (i < _.recorded_requests_len) {
            if (url_pattern.len == 0 || std.mem.indexOf(u8, _.recorded_requests[i].url(), url_pattern) != null) {
                return _.recorded_requests[i];
            }
            i += 1;
        }
        return PuppeteerError.Timeout;
    }

    pub fn waitForResponse(*_, url_pattern: []const u8, timeout_ms: u32): HTTPResponse!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const _ign_t = timeout_ms;
        * = _ign_t;
        let i: usize = 0;
        while (i < _.recorded_responses_len) {
            if (url_pattern.len == 0 || std.mem.indexOf(u8, _.recorded_responses[i].url(), url_pattern) != null) {
                return _.recorded_responses[i];
            }
            i += 1;
        }
        return PuppeteerError.Timeout;
    }

    pub fn waitForFrame(*_, url_or_name: []const u8, timeout_ms: u32): (*Frame)!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        const _ign_t = timeout_ms;
        * = _ign_t;
        const all_frames = _.frames();
        for (f of all_frames) {
            if (url_or_name.len == 0) return f;
            if (std.mem.indexOf(u8, f.url(), url_or_name) != null || std.mem.indexOf(u8, f.name(), url_or_name) != null) {
                return f;
            }
        }
        return PuppeteerError.Timeout;
    }

    pub fn waitForNetworkIdle(*_, options: WaitForNetworkIdleOptions): void!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        if (_.inflight_requests > options.concurrency) {
            return PuppeteerError.Timeout;
        }
    }

    pub fn waitForFileChooser(*_, timeout_ms: u32): FileChooser!PuppeteerError {
        if (_.isClosed()) return PuppeteerError.SessionClosed;
        let fbuf: [512]u8 = undefined;
        const _ign_fc = _.session.send("Page.setInterceptFileChooserDialog", "{\"enabled\":true}", &fbuf)?;
        * = _ign_fc;
        _.bindSelf();

        if (_.session.endpoint.transport_fn == null) {
            const el = _.main_frame.querySelector("input[type=file]") catch ElementHandle.init(&_.session, "input[type=file]", 77, "");
            return FileChooser.init(el, false);
        }

        let elapsed_ms: u32 = 0;
        while (true) {
            if (el := _.main_frame.querySelector("input[type=file]") catch null) {
                let eval_buf: [64]u8 = undefined;
                const mul_res = _.main_frame.evaluate("Boolean(document.querySelector('input[type=file]') && document.querySelector('input[type=file]').multiple)", &eval_buf) catch EvaluateResult{};
                const is_multiple = std.mem.eql(u8, mul_res.value_json, "true");
                return FileChooser.init(el, is_multiple);
            }
            if (elapsed_ms >= timeout_ms) {
                return PuppeteerError.Timeout;
            }
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 25) rem else 25;
            const ts = PptrTimespec{
                tv_sec: (step / 1000) as isize,
                tv_nsec: ((step % 1000) as isize) * 1_000_000,
            };
            const ts_ptr: *const std.c.timespec = unsafe { @ptrCast(&ts) };
            * = std.c.nanosleep(ts_ptr, null);
            elapsed_ms += step;
        }
    }

    pub fn close(*_): void!PuppeteerError {
        if (_.closed) return;
        if (_.session.endpoint.state == .Connected) {
            let fbuf: [512]u8 = undefined;
            const _ign_14 = _.session.send("Page.close", "{}", &fbuf) catch 0;
            * = _ign_14;
        }
        _.deinit();
    }
}
