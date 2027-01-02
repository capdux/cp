// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/cdp/Browser.ts & BrowserContext.ts | Synced: 2026-11-28
// ============================================================================
// packages/puppeteer/src/browser.cp — Browser & BrowserContext
// Manages CdpEndpoint lifecycle, multi-context isolation, Page creation & RAII
// ============================================================================

const std = @import("std");
import { ManagedVec, OwnedStr } from "cap:col";
import {
    CdpConnectionState,
    CdpEndpoint,
    CdpSendTransportFn,
    CdpBrowserLauncher,
    CdpFrameScanner,
    CdpNativeWsTransport,
} from "cap:cdp";
import {
    PuppeteerError,
    BrowserContextOptions,
    TargetType,
    TargetInfo,
    Cookie,
    CookieParam,
    WaitForTargetOptions,
    DebugInfo,
    mapCdpError,
} from "./types";
import { Page } from "./page";

pub struct BrowserContext {
    id_str: []const u8 = "default",
    incognito: bool = false,
    closed_flag: bool = false,
    endpoint: *CdpEndpoint = undefined,
    browser_ptr: (*Browser)? = null,
    context_pages: [32]*Page = undefined,
    context_pages_len: usize = 0,
    context_targets: [32]TargetInfo = undefined,
    context_targets_len: usize = 0,
    cookies_store: [32]Cookie = undefined,
    cookies_len: usize = 0,
    cookie_text_buf: [4096]u8 = undefined,
    cookie_text_len: usize = 0,

    pub static fn init(endpoint: *CdpEndpoint, ctx_id: []const u8, incognito: bool): BrowserContext {
        return BrowserContext{
            id_str: ctx_id,
            incognito: incognito,
            closed_flag: false,
            endpoint: endpoint,
            browser_ptr: null,
            context_pages_len: 0,
            context_targets_len: 0,
            cookies_len: 0,
            cookie_text_len: 0,
        };
    }

    fn copyCookieStr(*_, s: []const u8): []const u8 {
        if (s.len == 0) return "";
        if (_.cookie_text_len + s.len > _.cookie_text_buf.len) return "";
        const start = _.cookie_text_len;
        @memcpy(_.cookie_text_buf[start .. start + s.len], s);
        _.cookie_text_len += s.len;
        return _.cookie_text_buf[start .. start + s.len];
    }

    pub fn id(): []const u8 {
        return _.id_str;
    }

    pub fn isIncognito(): bool {
        return _.incognito;
    }

    pub fn isClosed(): bool {
        return _.closed_flag;
    }

    pub fn pages(): []const *Page {
        return _.context_pages[0.._.context_pages_len];
    }

    pub fn targets(): []const TargetInfo {
        return _.context_targets[0.._.context_targets_len];
    }

    pub fn registerPage(*_, page_ptr: *Page, target_info: TargetInfo) {
        if (_.context_pages_len < 32) {
            _.context_pages[_.context_pages_len] = page_ptr;
            _.context_pages_len += 1;
        }
        if (_.context_targets_len < 32) {
            _.context_targets[_.context_targets_len] = target_info;
            _.context_targets_len += 1;
        }
    }

    pub fn newPage(*_): (*Page)!PuppeteerError {
        if (_.closed_flag) return PuppeteerError.SessionClosed;
        if (bp := _.browser_ptr) {
            return bp.newPageInContext(_.id_str, _.incognito);
        }
        return PuppeteerError.NotConnected;
    }

    pub fn cookies(*_): []const Cookie {
        if (!_.closed_flag && _.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null) {
            let pbuf: [256]u8 = undefined;
            let fbuf: [512]u8 = undefined;
            const params: []const u8 = if (_.incognito && _.id_str.len > 0 && !std.mem.eql(u8, _.id_str, "default"))
                std.fmt.bufPrint(&pbuf, "{{\"browserContextId\":\"{s}\"}}", .{_.id_str}) catch "{}"
            else
                "{}";
            const cmd_id = _.endpoint.sendCommand("", "Storage.getCookies", params, &fbuf) catch 0;
            if (cmd_id > 0) {
                if (resp := _.endpoint.takeResponse(cmd_id)) {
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

    pub fn setCookie(*_, cookie_list: []const CookieParam): void!PuppeteerError {
        if (_.closed_flag) return PuppeteerError.SessionClosed;
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        const has_ctx = _.incognito && _.id_str.len > 0 && !std.mem.eql(u8, _.id_str, "default");
        for (c of cookie_list) {
            let pos: usize = 0;
            const head = if (has_ctx)
                std.fmt.bufPrint(&pbuf, "{{\"browserContextId\":\"{s}\",\"cookies\":[{{", .{_.id_str}) catch return PuppeteerError.BufferTooSmall
            else
                std.fmt.bufPrint(&pbuf, "{{\"cookies\":[{{", .{}) catch return PuppeteerError.BufferTooSmall;
            pos += head.len;
            const nv = std.fmt.bufPrint(pbuf[pos..], "\"name\":\"{s}\",\"value\":\"{s}\"", .{ c.name, c.value }) catch return PuppeteerError.BufferTooSmall;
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
                ",\"httpOnly\":{s},\"secure\":{s}}}]}}",
                .{ if (c.http_only) "true" else "false", if (c.secure) "true" else "false" },
            ) catch return PuppeteerError.BufferTooSmall;
            pos += tail.len;

            const _ign_sc = _.endpoint.sendCommand("", "Storage.setCookies", pbuf[0..pos], &fbuf) catch |e| {
                return mapCdpError(e);
            };
            * = _ign_sc;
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

    pub fn deleteCookie(*_, name: []const u8, domain: []const u8): void!PuppeteerError {
        if (_.closed_flag) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"name\":\"{s}\",\"domain\":\"{s}\",\"browserContextId\":\"{s}\"}}",
            .{ name, domain, _.id_str },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_dc = _.endpoint.sendCommand("", "Network.deleteCookies", params, &fbuf) catch |e| {
            return mapCdpError(e);
        };
        * = _ign_dc;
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

    pub fn overridePermissions(*_, origin: []const u8, permissions_json: []const u8): void!PuppeteerError {
        if (_.closed_flag) return PuppeteerError.SessionClosed;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"origin\":\"{s}\",\"permissions\":{s},\"browserContextId\":\"{s}\"}}",
            .{ origin, permissions_json, _.id_str },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_perm = _.endpoint.sendCommand("", "Browser.grantPermissions", params, &fbuf) catch |e| {
            return mapCdpError(e);
        };
        * = _ign_perm;
    }

    pub fn clearPermissionOverrides(*_): void!PuppeteerError {
        if (_.closed_flag) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"browserContextId\":\"{s}\"}}",
            .{_.id_str},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_clr = _.endpoint.sendCommand("", "Browser.resetPermissions", params, &fbuf) catch |e| {
            return mapCdpError(e);
        };
        * = _ign_clr;
    }

    pub fn close(*_): void!PuppeteerError {
        if (!_.incognito || std.mem.eql(u8, _.id_str, "default") || _.id_str.len == 0) {
            return PuppeteerError.InvalidArgument;
        }
        if (_.closed_flag) return;
        _.closed_flag = true;
        if (_.incognito && _.endpoint.state == CdpConnectionState.Connected) {
            let pbuf: [256]u8 = undefined;
            let fbuf: [512]u8 = undefined;
            const params = std.fmt.bufPrint(
                &pbuf,
                "{{\"browserContextId\":\"{s}\"}}",
                .{_.id_str},
            ) catch return PuppeteerError.BufferTooSmall;
            const _ign_1 = _.endpoint.sendCommand("", "Target.disposeBrowserContext", params, &fbuf) catch 0;
            * = _ign_1;
        }
    }
}

pub struct BrowserProcessInfo {
    pub pid: i64 = 0,
    pub connected: bool = false,
}

pub struct ScreenInfo {
    pub width: i32 = 1280,
    pub height: i32 = 720,
    pub avail_width: i32 = 1280,
    pub avail_height: i32 = 720,
    pub color_depth: i32 = 24,
    pub device_pixel_ratio: f64 = 1.0,
    pub is_primary: bool = true,
}

pub struct Browser {
    allocator: std.mem.Allocator = undefined,
    endpoint: *CdpEndpoint = undefined,
    ws_endpoint_buf: [512]u8 = undefined,
    ws_endpoint_len: usize = 0,
    executable_path_buf: [512]u8 = undefined,
    executable_path_len: usize = 0,
    pages_list: ManagedVec<*Page> = undefined,
    contexts_list: ManagedVec<BrowserContext> = undefined,
    targets_list: ManagedVec<TargetInfo> = undefined,
    owned_strings: ManagedVec<OwnedStr> = undefined,
    launch_args: ([][]u8)? = null,
    ws_transport: (*CdpNativeWsTransport)? = null,
    next_seq: u64 = 1,
    closed: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        ws_url: []const u8,
        executable_path: []const u8,
    ): Browser!PuppeteerError {
        let ep = unsafe { alloc.create(CdpEndpoint) } catch return PuppeteerError.OutOfMemory;
        ep.* = CdpEndpoint.init(alloc);

        let b = Browser{
            allocator: alloc,
            endpoint: ep,
            ws_endpoint_len: 0,
            executable_path_len: 0,
            pages_list: ManagedVec<*Page>.init(alloc),
            contexts_list: ManagedVec<BrowserContext>.init(alloc),
            targets_list: ManagedVec<TargetInfo>.init(alloc),
            owned_strings: ManagedVec<OwnedStr>.init(alloc),
            launch_args: null,
            next_seq: 1,
            closed: false,
        };

        const wn = if (ws_url.len <= 512) ws_url.len else 512;
        if (wn > 0) @memcpy(b.ws_endpoint_buf[0..wn], ws_url[0..wn]);
        b.ws_endpoint_len = wn;

        const en = if (executable_path.len <= 512) executable_path.len else 512;
        if (en > 0) @memcpy(b.executable_path_buf[0..en], executable_path[0..en]);
        b.executable_path_len = en;

        b.contexts_list.push(BrowserContext.init(ep, "default", false)) catch {
            ep.deinit();
            unsafe {
                alloc.destroy(ep);
            }
            return PuppeteerError.OutOfMemory;
        };
        b.targets_list.push(TargetInfo{
            target_id: "browser",
            target_type: TargetType.Browser,
            title: "Browser",
            url: "",
            attached: true,
            browser_context_id: "default",
        }) catch {};

        return b;
    }

    pub fn deinit(*_) {
        if (_.closed) return;
        _.closed = true;

        for (p of _.pages_list.items) {
            p.deinit();
            unsafe {
                _.allocator.destroy(p);
            }
        }
        _.pages_list.deinit();

        _.contexts_list.deinit();

        _.targets_list.deinit();

        let si: usize = 0;
        while (si < _.owned_strings.len) : (si += 1) {
            _.owned_strings.items[si].deinit();
        }
        _.owned_strings.deinit();

        if (args := _.launch_args) {
            CdpBrowserLauncher.freeLaunchArgs(_.allocator, args);
            _.launch_args = null;
        }

        _.endpoint.close();
        _.endpoint.deinit();
        unsafe {
            _.allocator.destroy(_.endpoint);
        }

        if (wt := _.ws_transport) {
            wt.close();
            unsafe {
                _.allocator.destroy(wt);
            }
            _.ws_transport = null;
        }
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!PuppeteerError {
        if (s.len == 0) return "";
        _.owned_strings.push(OwnedStr.init(_.allocator)) catch return PuppeteerError.OutOfMemory;
        const idx = _.owned_strings.len - 1;
        _.owned_strings.items[idx].appendSlice(s) catch {
            * = _.owned_strings.pop();
            return PuppeteerError.OutOfMemory;
        };
        return _.owned_strings.items[idx].asSlice();
    }

    pub fn setTransport(*_, cb: CdpSendTransportFn, ctx: usize) {
        _.endpoint.setTransport(cb, ctx);
        _.endpoint.markConnected();
    }

    pub fn attachNativeTransport(*_, wt: *CdpNativeWsTransport) {
        _.ws_transport = wt;
        wt.attachEndpoint(_.endpoint);
        const ws_url = wt.wsUrl();
        if (ws_url.len > 0) {
            const wn = if (ws_url.len <= 512) ws_url.len else 512;
            @memcpy(_.ws_endpoint_buf[0..wn], ws_url[0..wn]);
            _.ws_endpoint_len = wn;
        }
    }

    pub fn feedIncoming(*_, payload: []const u8): void!PuppeteerError {
        const _ign_in = _.endpoint.handleIncomingFrame(payload) catch |e| {
            return mapCdpError(e);
        };
        * = _ign_in;
    }

    pub fn wsEndpoint(): []const u8 {
        return _.ws_endpoint_buf[0.._.ws_endpoint_len];
    }

    pub fn executablePath(): []const u8 {
        return _.executable_path_buf[0.._.executable_path_len];
    }

    pub fn isConnected(): bool {
        if (_.closed) return false;
        return _.endpoint.state == CdpConnectionState.Connected;
    }

    pub fn defaultBrowserContext(*_): *BrowserContext {
        _.contexts_list.items[0].browser_ptr = _;
        return &_.contexts_list.items[0];
    }

    pub fn browserContexts(): []const BrowserContext {
        return _.contexts_list.items;
    }

    pub fn createBrowserContext(*_): BrowserContext!PuppeteerError {
        return _.createBrowserContextWithOptions(BrowserContextOptions{});
    }

    pub fn createBrowserContextWithOptions(*_, opts: BrowserContextOptions): BrowserContext!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const create_params: []const u8 = if (opts.proxy_server.len > 0)
            std.fmt.bufPrint(&pbuf, "{{\"proxyServer\":\"{s}\",\"proxyBypassList\":\"{s}\"}}", .{ opts.proxy_server, opts.proxy_bypass_list }) catch "{}"
        else
            "{}";
        const req_id = _.endpoint.sendCommand("", "Target.createBrowserContext", create_params, &fbuf) catch |e| {
            return mapCdpError(e);
        };
        let ctx_id_raw: []const u8 = "";
        if (resp := _.endpoint.takeResponse(req_id)) {
            if (!resp.is_error) {
                ctx_id_raw = CdpFrameScanner.extractTopLevelField(resp.result_json, "browserContextId", true) orelse "";
            }
        }
        let fallback_buf: [64]u8 = undefined;
        if (ctx_id_raw.len == 0) {
            ctx_id_raw = std.fmt.bufPrint(&fallback_buf, "ctx-{d}", .{_.next_seq}) catch "ctx";
            _.next_seq += 1;
        }
        const ctx_id = _.intern(ctx_id_raw)?;
        if (opts.download_behavior.len > 0 && _.endpoint.transport_fn != null) {
            let dbuf: [512]u8 = undefined;
            const dparams = if (opts.download_path.len > 0)
                std.fmt.bufPrint(&dbuf, "{{\"behavior\":\"{s}\",\"downloadPath\":\"{s}\",\"browserContextId\":\"{s}\"}}", .{ opts.download_behavior, opts.download_path, ctx_id }) catch "{}"
            else
                std.fmt.bufPrint(&dbuf, "{{\"behavior\":\"{s}\",\"browserContextId\":\"{s}\"}}", .{ opts.download_behavior, ctx_id }) catch "{}";
            const _db = _.endpoint.sendCommand("", "Browser.setDownloadBehavior", dparams, &fbuf) catch 0;
            * = _db;
        }
        let bc = BrowserContext.init(_.endpoint, ctx_id, true);
        bc.browser_ptr = _;
        _.contexts_list.push(bc) catch return PuppeteerError.OutOfMemory;
        return bc;
    }

    pub fn syncExistingTargets(*_): void!PuppeteerError {
        if (!_.isConnected() || _.endpoint.transport_fn == null) return;
        let fbuf: [512]u8 = undefined;

        // 1. Sync existing remote BrowserContexts via Target.getBrowserContexts
        const ctx_req_id = _.endpoint.sendCommand("", "Target.getBrowserContexts", "{}", &fbuf) catch 0;
        if (ctx_req_id > 0) {
            if (ctx_resp := _.endpoint.takeResponse(ctx_req_id)) {
                if (!ctx_resp.is_error && ctx_resp.result_json.len > 0) {
                    if (arr := CdpFrameScanner.extractTopLevelField(ctx_resp.result_json, "browserContextIds", false)) {
                        if (arr.len >= 2 && arr[0] == '[') {
                            let ci: usize = 1;
                            while (ci < arr.len) {
                                while (ci < arr.len && arr[ci] != '"' && arr[ci] != ']') : (ci += 1) {}
                                if (ci >= arr.len || arr[ci] == ']') break;
                                ci += 1;
                                const s_start = ci;
                                while (ci < arr.len && arr[ci] != '"') : (ci += 1) {
                                    if (arr[ci] == '\\' && ci + 1 < arr.len) ci += 1;
                                }
                                const cid_raw = arr[s_start..ci];
                                if (ci < arr.len && arr[ci] == '"') ci += 1;
                                if (cid_raw.len == 0) continue;
                                let exists = false;
                                for (ec of _.contexts_list.items) {
                                    if (std.mem.eql(u8, ec.id(), cid_raw)) {
                                        exists = true;
                                        break;
                                    }
                                }
                                if (!exists) {
                                    const cid = _.intern(cid_raw)?;
                                    let bc = BrowserContext.init(_.endpoint, cid, true);
                                    bc.browser_ptr = _;
                                    _.contexts_list.push(bc) catch return PuppeteerError.OutOfMemory;
                                }
                            }
                        }
                    }
                }
            }
        }

        // 2. Sync existing page targets via Target.getTargets
        const req_id = _.endpoint.sendCommand("", "Target.getTargets", "{}", &fbuf) catch |e| {
            return mapCdpError(e);
        };
        if (resp := _.endpoint.takeResponse(req_id)) {
            if (resp.is_error || resp.result_json.len == 0) return;
            if (arr := CdpFrameScanner.extractTopLevelField(resp.result_json, "targetInfos", false)) {
                if (arr.len < 2 || arr[0] != '[') return;
                let i: usize = 1;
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
                    const tobj = arr[obj_start..i];
                    const ttype = CdpFrameScanner.extractTopLevelField(tobj, "type", true) orelse "";
                    if (!std.mem.eql(u8, ttype, "page")) continue;
                    const tid_raw = CdpFrameScanner.extractTopLevelField(tobj, "targetId", true) orelse "";
                    if (tid_raw.len == 0) continue;
                    let already = false;
                    for (existing of _.targets_list.items) {
                        if (std.mem.eql(u8, existing.target_id, tid_raw)) {
                            already = true;
                            break;
                        }
                    }
                    if (already) continue;
                    const turl_raw = CdpFrameScanner.extractTopLevelField(tobj, "url", true) orelse "about:blank";
                    const ttitle_raw = CdpFrameScanner.extractTopLevelField(tobj, "title", true) orelse "";
                    const bcid_raw = CdpFrameScanner.extractTopLevelField(tobj, "browserContextId", true) orelse "default";
                    const tid = _.intern(tid_raw)?;
                    const turl = _.intern(turl_raw)?;
                    const ttitle = _.intern(ttitle_raw)?;

                    let apbuf: [256]u8 = undefined;
                    const attach_params = std.fmt.bufPrint(&apbuf, "{{\"targetId\":\"{s}\",\"flatten\":true}}", .{tid}) catch continue;
                    const attach_id = _.endpoint.sendCommand("", "Target.attachToTarget", attach_params, &fbuf) catch continue;
                    let sid_raw: []const u8 = "";
                    if (ar := _.endpoint.takeResponse(attach_id)) {
                        if (!ar.is_error) {
                            sid_raw = CdpFrameScanner.extractTopLevelField(ar.result_json, "sessionId", true) orelse "";
                        }
                    }
                    if (sid_raw.len == 0) continue;
                    const sid = _.intern(sid_raw)?;
                    _.endpoint.createSession(sid, "page", tid, "") catch continue;

                    let page_ptr = unsafe { _.allocator.create(Page) } catch return PuppeteerError.OutOfMemory;
                    page_ptr.* = Page.init(_.endpoint, sid, tid);
                    page_ptr.bindSelf();
                    _.pages_list.push(page_ptr) catch {
                        page_ptr.deinit();
                        unsafe {
                            _.allocator.destroy(page_ptr);
                        }
                        return PuppeteerError.OutOfMemory;
                    };
                    let owner_ctx_idx: usize = 0;
                    let owner_ctx_id: []const u8 = "default";
                    let ci_find: usize = 0;
                    while (ci_find < _.contexts_list.items.len) : (ci_find += 1) {
                        if (std.mem.eql(u8, _.contexts_list.items[ci_find].id(), bcid_raw)) {
                            owner_ctx_idx = ci_find;
                            owner_ctx_id = _.contexts_list.items[ci_find].id();
                            break;
                        }
                    }
                    const page_target = TargetInfo{
                        target_id: tid,
                        target_type: TargetType.Page,
                        title: ttitle,
                        url: turl,
                        attached: true,
                        browser_context_id: owner_ctx_id,
                    };
                    _.targets_list.push(page_target) catch {};
                    if (_.contexts_list.items.len > owner_ctx_idx) {
                        _.contexts_list.items[owner_ctx_idx].registerPage(page_ptr, page_target);
                    }
                }
            }
        }
    }

    pub fn newPage(*_): (*Page)!PuppeteerError {
        return _.newPageInContext("default", false);
    }

    pub fn newPageInContext(*_, ctx_id: []const u8, incognito: bool): (*Page)!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;

        let cpbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const create_params: []const u8 = if (incognito && ctx_id.len > 0 && !std.mem.eql(u8, ctx_id, "default"))
            std.fmt.bufPrint(&cpbuf, "{{\"url\":\"about:blank\",\"browserContextId\":\"{s}\"}}", .{ctx_id}) catch return PuppeteerError.BufferTooSmall
        else
            "{\"url\":\"about:blank\"}";
        const create_id = _.endpoint.sendCommand(
            "",
            "Target.createTarget",
            create_params,
            &fbuf,
        ) catch |e| {
            return mapCdpError(e);
        };

        let tid_raw: []const u8 = "";
        if (resp := _.endpoint.takeResponse(create_id)) {
            if (!resp.is_error) {
                tid_raw = CdpFrameScanner.extractTopLevelField(resp.result_json, "targetId", true) orelse "";
            }
        }
        let tid_fallback: [64]u8 = undefined;
        if (tid_raw.len == 0) {
            tid_raw = std.fmt.bufPrint(&tid_fallback, "target-{d}", .{_.next_seq}) catch "target";
            _.next_seq += 1;
        }
        const tid = _.intern(tid_raw)?;

        let pbuf: [256]u8 = undefined;
        const attach_params = std.fmt.bufPrint(
            &pbuf,
            "{{\"targetId\":\"{s}\",\"flatten\":true}}",
            .{tid},
        ) catch return PuppeteerError.BufferTooSmall;
        const attach_id = _.endpoint.sendCommand("", "Target.attachToTarget", attach_params, &fbuf) catch |e| {
            return mapCdpError(e);
        };

        let sid_raw: []const u8 = "";
        if (ar := _.endpoint.takeResponse(attach_id)) {
            if (!ar.is_error) {
                sid_raw = CdpFrameScanner.extractTopLevelField(ar.result_json, "sessionId", true) orelse "";
            }
        }
        let sid_fallback: [64]u8 = undefined;
        if (sid_raw.len == 0) {
            sid_raw = std.fmt.bufPrint(&sid_fallback, "session-{d}", .{_.next_seq}) catch "session";
            _.next_seq += 1;
        }
        const sid = _.intern(sid_raw)?;

        _.endpoint.createSession(sid, "page", tid, "") catch |e| {
            return mapCdpError(e);
        };

        let page_ptr = unsafe { _.allocator.create(Page) } catch return PuppeteerError.OutOfMemory;
        page_ptr.* = Page.init(_.endpoint, sid, tid);
        page_ptr.bindSelf();
        _.pages_list.push(page_ptr) catch {
            page_ptr.deinit();
            unsafe {
                _.allocator.destroy(page_ptr);
            }
            return PuppeteerError.OutOfMemory;
        };

        const page_target = TargetInfo{
            target_id: tid,
            target_type: TargetType.Page,
            title: "",
            url: "about:blank",
            attached: true,
            browser_context_id: "default",
        };
        _.targets_list.push(page_target) catch {};
        if (_.contexts_list.items.len > 0) {
            _.contexts_list.items[0].registerPage(page_ptr, page_target);
        }

        return page_ptr;
    }

    pub fn connected(): bool {
        return _.isConnected();
    }

    pub fn pages(): []*Page {
        return _.pages_list.items;
    }

    pub fn targets(): []const TargetInfo {
        return _.targets_list.items;
    }

    pub fn target(): TargetInfo {
        return _.targets_list.items[0];
    }

    pub fn waitForTarget(*_, url_or_id_substr: []const u8, options: WaitForTargetOptions): TargetInfo!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;
        const _ign_opt = options;
        * = _ign_opt;
        for (t of _.targets_list.items) {
            if (url_or_id_substr.len == 0) return t;
            if (std.mem.indexOf(u8, t.url, url_or_id_substr) != null || std.mem.indexOf(u8, t.target_id, url_or_id_substr) != null) {
                return t;
            }
        }
        return PuppeteerError.Timeout;
    }

    pub fn debugInfo(): DebugInfo {
        return DebugInfo{
            pending_protocol_errors_count: 0,
            active_sessions_count: _.pages_list.items.len,
            connected: _.isConnected(),
        };
    }

    pub fn cookies(*_): []const Cookie {
        return _.defaultBrowserContext().cookies();
    }

    pub fn setCookie(*_, cookie_list: []const CookieParam): void!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;
        return _.defaultBrowserContext().setCookie(cookie_list);
    }

    pub fn deleteCookie(*_, name: []const u8, domain: []const u8): void!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;
        return _.defaultBrowserContext().deleteCookie(name, domain);
    }

    pub fn version(*_, out_buf: []u8): ([]const u8)!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;
        let fbuf: [512]u8 = undefined;
        const req_id = _.endpoint.sendCommand("", "Browser.getVersion", "{}", &fbuf) catch |e| {
            return mapCdpError(e);
        };
        if (resp := _.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            const prod = CdpFrameScanner.extractTopLevelField(resp.result_json, "product", true) orelse "Chrome/131.0.0.0";
            const n = if (prod.len <= out_buf.len) prod.len else out_buf.len;
            if (n > 0) @memcpy(out_buf[0..n], prod[0..n]);
            return out_buf[0..n];
        }
        const fallback = "Chrome/131.0.0.0";
        const n = if (fallback.len <= out_buf.len) fallback.len else out_buf.len;
        @memcpy(out_buf[0..n], fallback[0..n]);
        return out_buf[0..n];
    }

    pub fn userAgent(*_, out_buf: []u8): ([]const u8)!PuppeteerError {
        if (!_.isConnected()) return PuppeteerError.NotConnected;
        let fbuf: [512]u8 = undefined;
        const req_id = _.endpoint.sendCommand("", "Browser.getVersion", "{}", &fbuf) catch |e| {
            return mapCdpError(e);
        };
        if (resp := _.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            const ua = CdpFrameScanner.extractTopLevelField(resp.result_json, "userAgent", true)
                orelse "Mozilla/5.0 HeadlessChrome/131.0.0.0";
            const n = if (ua.len <= out_buf.len) ua.len else out_buf.len;
            if (n > 0) @memcpy(out_buf[0..n], ua[0..n]);
            return out_buf[0..n];
        }
        const fallback = "Mozilla/5.0 HeadlessChrome/131.0.0.0";
        const n = if (fallback.len <= out_buf.len) fallback.len else out_buf.len;
        @memcpy(out_buf[0..n], fallback[0..n]);
        return out_buf[0..n];
    }

    pub fn process(): BrowserProcessInfo {
        return BrowserProcessInfo{
            pid: 0,
            connected: _.isConnected(),
        };
    }

    pub fn screens(alloc: std.mem.Allocator): ([]ScreenInfo)!PuppeteerError {
        let list = ManagedVec<ScreenInfo>.init(alloc);
        list.push(ScreenInfo{}) catch return PuppeteerError.OutOfMemory;
        return list.toOwnedSlice() catch return PuppeteerError.OutOfMemory;
    }

    pub fn disconnect(*_) {
        _.endpoint.close();
    }

    pub fn close(*_): void!PuppeteerError {
        if (_.closed) return;
        if (_.endpoint.state == CdpConnectionState.Connected) {
            let fbuf: [512]u8 = undefined;
            const _ign_2 = _.endpoint.sendCommand("", "Browser.close", "{}", &fbuf) catch 0;
            * = _ign_2;
        }
        _.deinit();
    }
}
