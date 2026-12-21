// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/frames.ts | Synced: 2026-11-28
// ============================================================================
// packages/playwright/src/frames.cp — Multi-Frame Tree & Cross-Origin Frames
// Zero-copy frame hierarchy with full DOM actions, queries, selectors, scripts,
// styles, and wait primitives backed by cap:cdp.
// ============================================================================

const std = @import("std");
import {
    CdpEndpoint,
    CdpConnectionState,
    CdpFrameScanner,
    PageDomain,
    PageNavigateParams,
    RuntimeDomain,
    RuntimeEvaluateParams,
} from "cap:cdp";
import {
    PlaywrightError,
    Response,
    UrlMatcher,
    ScriptTagOptions,
    StyleTagOptions,
} from "./network";
import {
    Locator,
    ByRoleOptions,
    WaitForOptions,
    SelectorCompiler,
} from "./locator";
import { JSHandle, ElementHandle } from "./js_handle";

pub struct Frame {
    allocator: std.mem.Allocator = undefined,
    pub endpoint: *CdpEndpoint = undefined,
    pub session_id: []const u8 = "",
    pub frame_id: []const u8 = "",
    pub frame_name: []const u8 = "",
    pub frame_url: []const u8 = "about:blank",
    pub default_timeout_ms: u32 = 30000,
    pub detached: bool = false,
    pub page_handle: usize = 0,
    pub execution_context_id: i64 = 0,

    frame_title_buf: [256]u8 = undefined,
    frame_title_len: usize = 0,
    html_content: std.ArrayList(u8) = .empty,
    parent_frame: (*Frame)? = null,
    child_frames: std.ArrayList(*Frame) = .empty,
    detached_frames: std.ArrayList(*Frame) = .empty,
    owned_strings: std.ArrayList([]u8) = .empty,

    pub static fn init(
        alloc: std.mem.Allocator,
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        frame_id: []const u8,
        init_name: []const u8,
        init_url: []const u8,
        parent: (*Frame)?,
    ): Frame {
        return Frame{
            allocator: alloc,
            endpoint: endpoint,
            session_id: session_id,
            frame_id: frame_id,
            frame_name: init_name,
            frame_url: if (init_url.len > 0) init_url else "about:blank",
            default_timeout_ms: 30000,
            detached: false,
            page_handle: 0,
            execution_context_id: 0,
            frame_title_len: 0,
            html_content: .empty,
            parent_frame: parent,
            child_frames: .empty,
            detached_frames: .empty,
            owned_strings: .empty,
        };
    }

    pub fn deinit(*_) {
        _.detached = true;
        _.html_content.deinit(_.allocator);
        _.html_content = .empty;
        for (child of _.child_frames.items) {
            child.deinit();
            unsafe { _.allocator.destroy(child); }
        }
        _.child_frames.deinit(_.allocator);
        _.child_frames = .empty;
        for (dchild of _.detached_frames.items) {
            dchild.deinit();
            unsafe { _.allocator.destroy(dchild); }
        }
        _.detached_frames.deinit(_.allocator);
        _.detached_frames = .empty;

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

    pub fn id(): []const u8 {
        return _.frame_id;
    }

    pub fn name(): []const u8 {
        return _.frame_name;
    }

    pub fn url(): []const u8 {
        return _.frame_url;
    }

    pub fn title(): []const u8 {
        return _.frame_title_buf[0.._.frame_title_len];
    }

    pub fn setTitle(*_, t: []const u8) {
        const n = if (t.len <= 256) t.len else 256;
        @memcpy(_.frame_title_buf[0..n], t[0..n]);
        _.frame_title_len = n;
    }

    pub fn content(): []const u8 {
        return _.html_content.items;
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
        if (_.detached) return PlaywrightError.PageClosed;
        _.html_content.clearRetainingCapacity();
        _.html_content.appendSlice(_.allocator, html) catch return PlaywrightError.OutOfMemory;

        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(_.allocator);
        buf.appendSlice(_.allocator, "{\"frameId\":\"") catch return PlaywrightError.OutOfMemory;
        Frame.appendJsonEscaped(_.allocator, &buf, _.frame_id)?;
        buf.appendSlice(_.allocator, "\",\"html\":\"") catch return PlaywrightError.OutOfMemory;
        Frame.appendJsonEscaped(_.allocator, &buf, html)?;
        buf.appendSlice(_.allocator, "\"}") catch return PlaywrightError.OutOfMemory;

        const _res = _.sendCdp("Page.setDocumentContent", buf.items)?;
        * = _res;
        _.execution_context_id = 0;
    }

    pub fn isDetached(): bool {
        return _.detached;
    }

    pub fn page(): usize {
        return _.page_handle;
    }

    pub fn parentFrame(): (*Frame)? {
        return _.parent_frame;
    }

    pub fn childFrames(): []*Frame {
        return _.child_frames.items;
    }

    pub fn setUrl(*_, new_url: []const u8): void!PlaywrightError {
        _.frame_url = _.intern(new_url)?;
    }

    pub fn setName(*_, new_name: []const u8): void!PlaywrightError {
        _.frame_name = _.intern(new_name)?;
    }

    pub fn addChildFrame(
        *_,
        child_frame_id: []const u8,
        child_name: []const u8,
        child_url: []const u8,
    ): (*Frame)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;

        const fid = _.intern(child_frame_id)?;
        const fname = _.intern(child_name)?;
        const furl = _.intern(if (child_url.len > 0) child_url else "about:blank")?;

        let child = unsafe { _.allocator.create(Frame) } catch return PlaywrightError.OutOfMemory;
        child.* = Frame.init(_.allocator, _.endpoint, _.session_id, fid, fname, furl, _);
        child.default_timeout_ms = _.default_timeout_ms;
        child.page_handle = _.page_handle;

        _.child_frames.append(_.allocator, child) catch {
            child.deinit();
            unsafe { _.allocator.destroy(child); }
            return PlaywrightError.OutOfMemory;
        };
        return child;
    }

    pub fn markDetached(*_) {
        _.detached = true;
        for (child of _.child_frames.items) {
            child.markDetached();
        }
    }

    pub fn detachChildAt(*_, idx: usize) {
        if (idx >= _.child_frames.items.len) return;
        const child = _.child_frames.orderedRemove(idx);
        child.markDetached();
        _.detached_frames.append(_.allocator, child) catch {};
    }

    pub fn findById(*_, target_id: []const u8): (*Frame)? {
        if (_.detached) return null;
        if (std.mem.eql(u8, _.frame_id, target_id)) return _;
        for (child of _.child_frames.items) {
            if (found := child.findById(target_id)) {
                return found;
            }
        }
        return null;
    }

    pub fn frameByName(*_, target_name: []const u8): (*Frame)? {
        if (_.detached) return null;
        if (std.mem.eql(u8, _.frame_name, target_name)) return _;
        for (child of _.child_frames.items) {
            if (found := child.frameByName(target_name)) {
                return found;
            }
        }
        return null;
    }

    pub fn frameByUrl(*_, url_pattern: []const u8): (*Frame)? {
        if (_.detached) return null;
        if (UrlMatcher.matches(url_pattern, _.frame_url)) return _;
        for (child of _.child_frames.items) {
            if (found := child.frameByUrl(url_pattern)) {
                return found;
            }
        }
        return null;
    }

    pub fn collectFrames(*_, out: *std.ArrayList(*Frame)): void!PlaywrightError {
        if (_.detached) return;
        out.append(_.allocator, _) catch return PlaywrightError.OutOfMemory;
        for (child of _.child_frames.items) {
            child.collectFrames(out)?;
        }
    }

    fn makeLocator(selector: []const u8): Locator {
        const loc = Locator.init(_.endpoint, _.session_id, selector, _.default_timeout_ms);
        const fid: []const u8 = if (_.parent_frame != null) _.frame_id else "";
        return loc.withContext(_.execution_context_id, fid);
    }

    pub fn locator(selector: []const u8): Locator {
        return _.makeLocator(selector);
    }

    pub fn getByRole(role: []const u8, opts: ByRoleOptions): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileRole(role, opts, &buf) catch role;
        return _.makeLocator(compiled);
    }

    pub fn getByText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileText(text, exact, &buf) catch text;
        return _.makeLocator(compiled);
    }

    pub fn getByLabel(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileLabel(text, exact, &buf) catch text;
        return _.makeLocator(compiled);
    }

    pub fn getByPlaceholder(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compilePlaceholder(text, exact, &buf) catch text;
        return _.makeLocator(compiled);
    }

    pub fn getByAltText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileAltText(text, exact, &buf) catch text;
        return _.makeLocator(compiled);
    }

    pub fn getByTitle(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTitle(text, exact, &buf) catch text;
        return _.makeLocator(compiled);
    }

    pub fn getByTestId(test_id: []const u8): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTestId(test_id, &buf) catch test_id;
        return _.makeLocator(compiled);
    }

    fn sendCdp(*_, method: []const u8, params_json: []const u8): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        let frame_buf: [4096]u8 = undefined;
        const cmd_id = _.endpoint.sendCommand(_.session_id, method, params_json, &frame_buf) catch |e| {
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

        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error) return PlaywrightError.ProtocolError;
            return resp.result_json;
        }
        return "{}";
    }

    fn evalSelectorAction(*_, selector: []const u8, action_js: []const u8): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        if (selector.len == 0) return PlaywrightError.InvalidSelector;
        let js_buf: [1536]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(selector, action_js, &js_buf)?;
        return _.evaluate(expr);
    }

    static fn extractEvalString(alloc: std.mem.Allocator, res: []const u8): ([]u8)!PlaywrightError {
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unsafe { alloc.dupe(u8, val) } catch return PlaywrightError.OutOfMemory;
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

    pub fn goto(*_, target_url: []const u8, referer: []const u8): Response!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        if (target_url.len == 0) return PlaywrightError.InvalidUrl;

        let params_buf: [1536]u8 = undefined;
        const req = PageDomain.navigate(
            _.endpoint.next_id,
            _.session_id,
            PageNavigateParams{
                url: target_url,
                referrer: referer,
                transition_type: "",
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;

        const nav_res = _.sendCdp(req.method, req.params_json)?;
        * = nav_res;
        _.execution_context_id = 0;
        _.setUrl(target_url)?;

        return Response{
            url: _.frame_url,
            status: 200,
            status_text: "OK",
            ok: true,
        };
    }

    pub fn setExecutionContextId(*_, ctx_id: i64) {
        _.execution_context_id = ctx_id;
    }

    fn resolveContextId(*_): i64!PlaywrightError {
        if (_.detached) return PlaywrightError.TargetNotFound;
        if (_.parent_frame == null || _.frame_id.len == 0) return 0;
        if (_.execution_context_id > 0) return _.execution_context_id;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(_.allocator);
        buf.appendSlice(_.allocator, "{\"frameId\":\"") catch return PlaywrightError.OutOfMemory;
        Frame.appendJsonEscaped(_.allocator, &buf, _.frame_id)?;
        buf.appendSlice(_.allocator, "\",\"worldName\":\"__pw_frame_world\",\"grantUniveralAccess\":false}") catch return PlaywrightError.OutOfMemory;

        const res = _.sendCdp("Page.createIsolatedWorld", buf.items) catch |e| {
            return switch (e) {
                PlaywrightError.ProtocolError => PlaywrightError.TargetNotFound,
                else => e,
            };
        };
        if (cid_str := CdpFrameScanner.extractTopLevelField(res, "executionContextId", false)) {
            if (cid := CdpFrameScanner.parseFastI64(cid_str)) {
                if (cid > 0) {
                    _.execution_context_id = cid;
                    return cid;
                }
            }
        }
        if (std.mem.eql(u8, res, "{}")) return 0;
        return PlaywrightError.TargetNotFound;
    }

    pub fn evaluate(*_, expression: []const u8): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const dyn_params = unsafe { _.allocator.alloc(u8, expression.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { _.allocator.free(dyn_params); } }

        let ctx_id = _.resolveContextId()?;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expression,
                return_by_value: true,
                await_promise: true,
                context_id: ctx_id,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        return _.sendCdp(req.method, req.params_json) catch |e| {
            if (ctx_id > 0 && e == PlaywrightError.ProtocolError) {
                _.execution_context_id = 0;
                ctx_id = _.resolveContextId()?;
                const retry_req = RuntimeDomain.evaluate(
                    _.endpoint.next_id,
                    _.session_id,
                    RuntimeEvaluateParams{
                        expression: expression,
                        return_by_value: true,
                        await_promise: true,
                        context_id: ctx_id,
                    },
                    dyn_params,
                ) catch return PlaywrightError.BufferTooSmall;
                return _.sendCdp(retry_req.method, retry_req.params_json);
            }
            return e;
        };
    }

    pub fn nonStallingRawEvaluateInExistingMainContext(
        *_,
        alloc: std.mem.Allocator,
        expression: []const u8,
    ): ([]u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const dyn_params = unsafe { _.allocator.alloc(u8, expression.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { _.allocator.free(dyn_params); } }

        const ctx_id = _.resolveContextId()?;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expression,
                return_by_value: true,
                await_promise: false,
                context_id: ctx_id,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.sendCdp(req.method, req.params_json)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unsafe { alloc.dupe(u8, val) } catch return PlaywrightError.OutOfMemory;
            }
            if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return unsafe { alloc.dupe(u8, raw_val) } catch return PlaywrightError.OutOfMemory;
            }
            if (unser := CdpFrameScanner.extractTopLevelField(result_obj, "unserializableValue", true)) {
                return unsafe { alloc.dupe(u8, unser) } catch return PlaywrightError.OutOfMemory;
            }
            if (st := CdpFrameScanner.extractTopLevelField(result_obj, "subtype", true)) {
                if (std.mem.eql(u8, st, "null")) {
                    return unsafe { alloc.dupe(u8, "null") } catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluateHandle(*_, expression: []const u8): JSHandle!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const dyn_params = unsafe { _.allocator.alloc(u8, expression.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { _.allocator.free(dyn_params); } }
        let ctx_id = _.resolveContextId()?;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expression,
                return_by_value: false,
                await_promise: true,
                context_id: ctx_id,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.sendCdp(req.method, req.params_json) catch |e| blk: {
            if (ctx_id > 0 && e == PlaywrightError.ProtocolError) {
                _.execution_context_id = 0;
                ctx_id = _.resolveContextId()?;
                const retry_req = RuntimeDomain.evaluate(
                    _.endpoint.next_id,
                    _.session_id,
                    RuntimeEvaluateParams{
                        expression: expression,
                        return_by_value: false,
                        await_promise: true,
                        context_id: ctx_id,
                    },
                    dyn_params,
                ) catch return PlaywrightError.BufferTooSmall;
                break :blk _.sendCdp(retry_req.method, retry_req.params_json)?;
            }
            return e;
        };
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
        }
        return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, "{\"type\":\"undefined\"}");
    }

    pub fn querySelector(*_, selector: []const u8): (ElementHandle?)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(selector, "return el;", &js_buf)?;
        const h = _.evaluateHandle(expr)?;
        return h.asElement();
    }

    pub fn querySelectorAll(*_, alloc: std.mem.Allocator, selector: []const u8): ([]ElementHandle)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(selector, "return els;", &js_buf)?;
        const arr_h = _.evaluateHandle(expr)?;
        const props = arr_h.getProperties(alloc)?;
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

    pub fn addScriptTag(*_, opts: ScriptTagOptions): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        let js_buf: [1536]u8 = undefined;
        const expr = if (opts.url.len > 0)
            std.fmt.bufPrint(&js_buf, "(() => {{ const s = document.createElement('script'); s.src = '{s}'; if ('{s}') s.type = '{s}'; document.head.appendChild(s); return 'script'; }})()", .{ opts.url, opts.tag_type, opts.tag_type }) catch return PlaywrightError.BufferTooSmall
        else
            std.fmt.bufPrint(&js_buf, "(() => {{ const s = document.createElement('script'); s.textContent = '{s}'; if ('{s}') s.type = '{s}'; document.head.appendChild(s); return 'script'; }})()", .{ opts.content, opts.tag_type, opts.tag_type }) catch return PlaywrightError.BufferTooSmall;
        return _.evaluate(expr);
    }

    pub fn addStyleTag(*_, opts: StyleTagOptions): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        let js_buf: [1536]u8 = undefined;
        const expr = if (opts.url.len > 0)
            std.fmt.bufPrint(&js_buf, "(() => {{ const l = document.createElement('link'); l.rel = 'stylesheet'; l.href = '{s}'; document.head.appendChild(l); return 'link'; }})()", .{opts.url}) catch return PlaywrightError.BufferTooSmall
        else
            std.fmt.bufPrint(&js_buf, "(() => {{ const s = document.createElement('style'); s.textContent = '{s}'; document.head.appendChild(s); return 'style'; }})()", .{opts.content}) catch return PlaywrightError.BufferTooSmall;
        return _.evaluate(expr);
    }

    pub fn click(*_, selector: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.click()?;
    }

    pub fn dblclick(*_, selector: []const u8): void!PlaywrightError {
        * = _.evalSelectorAction(selector, "if (!el) return false; el.dispatchEvent(new MouseEvent('dblclick', {bubbles:true})); return true;")?;
    }

    pub fn fill(*_, selector: []const u8, value: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.fill(value)?;
    }

    pub fn typeText(*_, selector: []const u8, text: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.fill(text)?;
    }

    pub fn press(*_, selector: []const u8, key: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.press(key)?;
    }

    pub fn hover(*_, selector: []const u8): void!PlaywrightError {
        * = _.evalSelectorAction(selector, "if (!el) return false; el.dispatchEvent(new MouseEvent('mouseover', {bubbles:true})); el.dispatchEvent(new MouseEvent('mousemove', {bubbles:true})); return true;")?;
    }

    pub fn focus(*_, selector: []const u8): void!PlaywrightError {
        * = _.evalSelectorAction(selector, "if (!el) return false; el.focus(); return true;")?;
    }

    pub fn check(*_, selector: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.check()?;
    }

    pub fn uncheck(*_, selector: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.uncheck()?;
    }

    pub fn selectOption(*_, selector: []const u8, value: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.selectOption(value)?;
    }

    pub fn tap(*_, selector: []const u8): void!PlaywrightError {
        * = _.evalSelectorAction(selector, "if (!el) return false; el.dispatchEvent(new Event('touchstart', {bubbles:true})); el.dispatchEvent(new Event('touchend', {bubbles:true})); el.click(); return true;")?;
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

    pub fn dragAndDrop(*_, source_selector: []const u8, target_selector: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        if (source_selector.len == 0 || target_selector.len == 0) return PlaywrightError.InvalidSelector;
        let js_buf: [1024]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &js_buf,
            "(() => {{ const s = document.querySelector('{s}'); const t = document.querySelector('{s}'); if (!s || !t) return false; s.dispatchEvent(new Event('dragstart', {{bubbles:true}})); t.dispatchEvent(new Event('drop', {{bubbles:true}})); s.dispatchEvent(new Event('dragend', {{bubbles:true}})); return true; }})()",
            .{ source_selector, target_selector },
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evaluate(expr)?;
        * = res;
    }

    pub fn innerHTML(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction(selector, "return el ? (el.innerHTML || '') : '';")?;
        return Frame.extractEvalString(alloc, res);
    }

    pub fn innerText(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.innerText(alloc);
    }

    pub fn textContent(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.textContent(alloc);
    }

    pub fn inputValue(*_, alloc: std.mem.Allocator, selector: []const u8): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction(selector, "return el ? (el.value || '') : '';")?;
        return Frame.extractEvalString(alloc, res);
    }

    pub fn getAttribute(*_, alloc: std.mem.Allocator, selector: []const u8, attr_name: []const u8): (([]u8)?)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.getAttribute(alloc, attr_name);
    }

    pub fn isChecked(*_, selector: []const u8): bool!PlaywrightError {
        const res = _.evalSelectorAction(selector, "if (!el || el.nodeType !== 1) throw new Error('Not an element'); const tag = (el.tagName || '').toUpperCase(); const tp = (el.type || '').toLowerCase(); if (tag === 'INPUT' && (tp === 'checkbox' || tp === 'radio')) return Boolean(el.checked); if (tag === 'OPTION') return Boolean(el.selected); const aria = el.getAttribute && el.getAttribute('aria-checked'); if (aria === 'true' || aria === 'false' || aria === 'mixed') return aria === 'true'; const role = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); if (role === 'checkbox' || role === 'radio' || role === 'switch' || role === 'menuitemcheckbox' || role === 'menuitemradio' || role === 'option' || role === 'treeitem') return aria === 'true'; throw new Error('Not a checkbox or radio button');")?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        return Frame.extractEvalBool(res, false);
    }

    pub fn isDisabled(*_, selector: []const u8): bool!PlaywrightError {
        const res = _.evalSelectorAction(selector, "return Boolean(el && el.disabled);")?;
        return Frame.extractEvalBool(res, false);
    }

    pub fn isEditable(*_, selector: []const u8): bool!PlaywrightError {
        const res = _.evalSelectorAction(selector, "return Boolean(el && !el.disabled && !el.readOnly);")?;
        return Frame.extractEvalBool(res, true);
    }

    pub fn isEnabled(*_, selector: []const u8): bool!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.isEnabled();
    }

    pub fn isHidden(*_, selector: []const u8): bool!PlaywrightError {
        const visible = _.isVisible(selector)?;
        return !visible;
    }

    pub fn isVisible(*_, selector: []const u8): bool!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        return loc.isVisibleWithStrict(false);
    }

    pub fn waitForSelector(*_, selector: []const u8, opts: WaitForOptions): Locator!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const loc = _.locator(selector);
        loc.waitFor(WaitForOptions{
            state: opts.state,
            timeout_ms: opts.timeout_ms,
            strict: opts.strict orelse false,
        })?;
        return loc;
    }

    pub fn waitForFunction(*_, expression: []const u8, timeout_ms: u32): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const res = _.evaluate(expression)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        * = timeout_ms;
        return res;
    }

    pub fn waitForLoadState(*_, state: []const u8): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        const target = if (state.len > 0) state else "load";
        const valid = std.mem.eql(u8, target, "load")
            || std.mem.eql(u8, target, "domcontentloaded")
            || std.mem.eql(u8, target, "networkidle");
        if (!valid) {
            return PlaywrightError.ProtocolError;
        }
        let js_buf: [256]u8 = undefined;
        const expr = std.fmt.bufPrint(&js_buf, "(() => ({{ state: '{s}', readyState: document.readyState }}))()", .{target}) catch return PlaywrightError.BufferTooSmall;
        const res = _.evaluate(expr)?;
        * = res;
    }

    pub fn waitForNavigation(*_, timeout_ms: u32): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        * = timeout_ms;
        const res = _.evaluate("window.location.href")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                if (val.len > 0) {
                    _.setUrl(val) catch {};
                }
            }
        }
        return _.frame_url;
    }

    pub fn waitForURL(*_, url_pattern: []const u8, timeout_ms: u32): void!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        if (UrlMatcher.matches(url_pattern, _.frame_url)) return;

        let elapsed_ms: u32 = 0;
        while (true) {
            if (_.detached) return PlaywrightError.PageClosed;
            if (_.endpoint.state == CdpConnectionState.Connected && _.endpoint.transport_fn != null) {
                if (res := _.evaluate("window.location.href") catch null) {
                    if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
                        if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                            if (val.len > 0) {
                                _.setUrl(val) catch {};
                                if (UrlMatcher.matches(url_pattern, val)) return;
                            }
                        }
                    }
                }
            }
            if (UrlMatcher.matches(url_pattern, _.frame_url)) return;
            if (elapsed_ms >= timeout_ms || _.endpoint.transport_fn == null) {
                return PlaywrightError.Timeout;
            }
            const rem = timeout_ms - elapsed_ms;
            const step: u32 = if (rem < 25) rem else 25;
            const ts: std.os.linux.timespec = .{
                sec: (step / 1000) as isize,
                nsec: ((step % 1000) as isize) * 1_000_000,
            };
            const r = std.os.linux.nanosleep(&ts, null);
            * = r;
            elapsed_ms += step;
        }
    }

    pub fn frameElement(*_): ([]const u8)!PlaywrightError {
        if (_.detached) return PlaywrightError.PageClosed;
        let params_buf: [256]u8 = undefined;
        const p = std.fmt.bufPrint(&params_buf, "{{\"frameId\":\"{s}\"}}", .{_.frame_id}) catch "{}";
        return _.sendCdp("DOM.getFrameOwner", p);
    }
}
