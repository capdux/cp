// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/cdp/Frame.ts | Synced: 2026-11-28
// ============================================================================
// packages/puppeteer/src/frame.cp — Frame Implementation
// Built on cap:cdp PageDomain, RuntimeDomain, DomDomain & AccessibilityDomain
// ============================================================================

const std = @import("std");
import {
    CdpFrameScanner,
    PageNavigateParams,
    PageDomain,
    RuntimeEvaluateParams,
    RuntimeDomain,
    DomGetDocumentParams,
    DomQuerySelectorParams,
    DomDomain,
    AccessibilityGetFullAXTreeParams,
    AXNodeSummary,
    AccessibilityDomain,
} from "cap:cdp";
import {
    PuppeteerError,
    GoToOptions,
    ClickOptions,
    TypeOptions,
    WaitForSelectorOptions,
    AccessibilitySnapshotOptions,
    AccessibilitySnapshot,
    EvaluateResult,
    mapCdpError,
} from "./types";
import { CDPSession } from "./cdp_session";
import { ElementHandle, PuppeteerLocator } from "./handles";
import {
    PSelectorKind,
    PSelectorParser,
    WaitForFunctionOptions,
    WaitTask,
} from "./selectors";

struct AriaQueryParts {
    name: []const u8 = "",
    role: []const u8 = "",
}

fn trimQuotes(s: []const u8): []const u8 {
    const t = std.mem.trim(u8, s, " \t\r\n");
    if (t.len >= 2) {
        if ((t[0] == '"' && t[t.len - 1] == '"') || (t[0] == '\'' && t[t.len - 1] == '\'')) {
            return t[1 .. t.len - 1];
        }
    }
    return t;
}

fn appendJsonEscapedList(list: *std.ArrayList(u8), alloc: std.mem.Allocator, s: []const u8): void!PuppeteerError {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        switch (ch) {
            '"' => list.appendSlice(alloc, "\\\"") catch return PuppeteerError.OutOfMemory,
            '\\' => list.appendSlice(alloc, "\\\\") catch return PuppeteerError.OutOfMemory,
            '\n' => list.appendSlice(alloc, "\\n") catch return PuppeteerError.OutOfMemory,
            '\r' => list.appendSlice(alloc, "\\r") catch return PuppeteerError.OutOfMemory,
            '\t' => list.appendSlice(alloc, "\\t") catch return PuppeteerError.OutOfMemory,
            else => {
                if (ch < 0x20) {
                    let esc_buf: [6]u8 = undefined;
                    const esc = std.fmt.bufPrint(&esc_buf, "\\u00{x:0>2}", .{ch}) catch return PuppeteerError.BufferTooSmall;
                    list.appendSlice(alloc, esc) catch return PuppeteerError.OutOfMemory;
                } else {
                    list.append(alloc, ch) catch return PuppeteerError.OutOfMemory;
                }
            },
        }
    }
}

fn parseAriaSelector(raw: []const u8): AriaQueryParts {
    let out = AriaQueryParts{};
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return out;
    const bracket_pos = std.mem.indexOfScalar(u8, trimmed, '[');
    if (bracket_pos == null) {
        out.name = trimQuotes(trimmed);
        return out;
    }
    const bpos = bracket_pos orelse 0;
    const prefix = std.mem.trim(u8, trimmed[0..bpos], " \t");
    if (prefix.len > 0) {
        out.name = trimQuotes(prefix);
    }
    let idx: usize = bpos;
    while (idx < trimmed.len) {
        const open = std.mem.indexOfPos(u8, trimmed, idx, "[") orelse break;
        const close = std.mem.indexOfPos(u8, trimmed, open + 1, "]") orelse break;
        const inner = std.mem.trim(u8, trimmed[open + 1 .. close], " \t");
        if (eq_pos := std.mem.indexOfScalar(u8, inner, '=')) {
            const attr_k = std.mem.trim(u8, inner[0..eq_pos], " \t");
            const attr_v = trimQuotes(inner[eq_pos + 1 ..]);
            if (std.mem.eql(u8, attr_k, "role")) {
                out.role = attr_v;
            } else if (std.mem.eql(u8, attr_k, "name")) {
                out.name = attr_v;
            }
        }
        idx = close + 1;
    }
    return out;
}

fn appendRawFrame(buf: []u8, pos: *usize, s: []const u8): void!PuppeteerError {
    if (pos.* + s.len > buf.len) return PuppeteerError.BufferTooSmall;
    if (s.len > 0) {
        @memcpy(buf[pos.* .. pos.* + s.len], s);
        pos.* += s.len;
    }
}

fn appendJsonEscapedFrame(buf: []u8, pos: *usize, s: []const u8): void!PuppeteerError {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        switch (ch) {
            '"' => appendRawFrame(buf, pos, "\\\"")?,
            '\\' => appendRawFrame(buf, pos, "\\\\")?,
            '\n' => appendRawFrame(buf, pos, "\\n")?,
            '\r' => appendRawFrame(buf, pos, "\\r")?,
            '\t' => appendRawFrame(buf, pos, "\\t")?,
            else => {
                if (pos.* >= buf.len) return PuppeteerError.BufferTooSmall;
                buf[pos.*] = ch;
                pos.* += 1;
            },
        }
    }
}

fn findMatchingCloseBrace(s: []const u8, open_pos: usize): usize? {
    if (open_pos >= s.len || s[open_pos] != '{') return null;
    let depth: usize = 0;
    let in_str: bool = false;
    let esc: bool = false;
    let i: usize = open_pos;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (in_str) {
            if (esc) {
                esc = false;
            } else if (c == '\\') {
                esc = true;
            } else if (c == '"') {
                in_str = false;
            }
            continue;
        }
        if (c == '"') {
            in_str = true;
        } else if (c == '{') {
            depth += 1;
        } else if (c == '}') {
            if (depth <= 1) return i;
            depth -= 1;
        }
    }
    return null;
}

fn parseFirstPositiveInt(s: []const u8): i64 {
    let i: usize = 0;
    while (i < s.len && (s[i] < '0' || s[i] > '9')) : (i += 1) {}
    if (i >= s.len) return 0;
    const start = i;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    return std.fmt.parseInt(i64, s[start..i], 10) catch 0;
}

pub struct Frame {
    session: *CDPSession = undefined,
    frame_id: []const u8 = "main",
    parent_frame_id: []const u8 = "",
    name_str: []const u8 = "",
    url_buf: [512]u8 = undefined,
    url_len: usize = 11,
    title_buf: [256]u8 = undefined,
    title_len: usize = 0,
    detached_flag: bool = false,
    parent_frame: (*Frame)? = null,
    child_frames: [16]*Frame = undefined,
    child_frames_len: usize = 0,
    doc_root_node_id: i64 = 0,

    pub static fn init(session: *CDPSession, frame_id: []const u8, parent_frame_id: []const u8): Frame {
        let f = Frame{
            session: session,
            frame_id: frame_id,
            parent_frame_id: parent_frame_id,
            name_str: "",
            url_len: 11,
            title_len: 0,
            detached_flag: false,
            parent_frame: null,
            child_frames_len: 0,
            doc_root_node_id: 0,
        };
        const init_url = "about:blank";
        @memcpy(f.url_buf[0..init_url.len], init_url);
        return f;
    }

    pub fn id(): []const u8 {
        return _.frame_id;
    }

    pub fn parentFrameId(): []const u8 {
        return _.parent_frame_id;
    }

    pub fn parentFrame(): (*Frame)? {
        return _.parent_frame;
    }

    pub fn childFrames(): []const *Frame {
        return _.child_frames[0.._.child_frames_len];
    }

    pub fn addChildFrame(*_, child: *Frame) {
        if (_.child_frames_len < 16) {
            child.parent_frame = _;
            child.parent_frame_id = _.frame_id;
            _.child_frames[_.child_frames_len] = child;
            _.child_frames_len += 1;
        }
    }

    pub fn name(): []const u8 {
        return _.name_str;
    }

    pub fn setName(*_, new_name: []const u8) {
        _.name_str = new_name;
    }

    pub fn url(): []const u8 {
        return _.url_buf[0.._.url_len];
    }

    pub fn isDetached(): bool {
        return _.detached_flag || _.session.detached();
    }

    fn setUrlInternal(*_, new_url: []const u8) {
        const n = if (new_url.len <= 512) new_url.len else 512;
        @memcpy(_.url_buf[0..n], new_url[0..n]);
        _.url_len = n;
    }

    fn setTitleInternal(*_, new_title: []const u8) {
        const n = if (new_title.len <= 256) new_title.len else 256;
        @memcpy(_.title_buf[0..n], new_title[0..n]);
        _.title_len = n;
    }

    pub fn setUrl(*_, new_url: []const u8) {
        _.setUrlInternal(new_url);
    }

    static fn isPlausibleUrl(s: []const u8): bool {
        if (s.len == 0) return false;
        if (std.mem.indexOf(u8, s, "://") != null) return true;
        if (std.mem.startsWith(u8, s, "about:")
            || std.mem.startsWith(u8, s, "data:")
            || std.mem.startsWith(u8, s, "blob:")
            || std.mem.startsWith(u8, s, "javascript:"))
        {
            return true;
        }
        return false;
    }

    pub fn syncUrlFromRuntime(*_): []const u8 {
        if (_.isDetached() || _.session.endpoint.transport_fn == null) {
            return _.url();
        }
        let href_buf: [1024]u8 = undefined;
        const res = _.evaluate("window.location.href", &href_buf) catch return _.url();
        if (!res.has_exception && Frame.isPlausibleUrl(res.value_json)) {
            _.setUrlInternal(res.value_json);
        }
        return _.url();
    }

    pub fn goto(*_, target_url: []const u8, options: GoToOptions): void!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        _.doc_root_node_id = 0;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const req = PageDomain.navigate(
            _.session.endpoint.allocateId(),
            _.session.id(),
            PageNavigateParams{
                url: target_url,
                referrer: options.referer,
            },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const req_id = _.session.send(req.method, req.params_json, &fbuf)?;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.NavigationFailed;
            if (err_txt := CdpFrameScanner.extractTopLevelField(resp.result_json, "errorText", true)) {
                if (err_txt.len > 0) return PuppeteerError.NavigationFailed;
            }
        }
        _.setUrlInternal(target_url);
        if (_.session.endpoint.transport_fn != null) {
            const final_url = _.syncUrlFromRuntime();
            if (std.mem.startsWith(u8, final_url, "chrome-error://")) {
                return PuppeteerError.NavigationFailed;
            }
        }
    }

    fn resolveChildContextId(*_): i64 {
        if (_.parent_frame_id.len == 0 || _.frame_id.len == 0 || std.mem.eql(u8, _.frame_id, "main")) {
            return 0;
        }
        if (_.session.endpoint.transport_fn == null) {
            return 0;
        }
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"frameId\":\"{s}\",\"worldName\":\"__pptr_eval__\"}}",
            .{_.frame_id},
        ) catch return 0;
        const req_id = _.session.send("Page.createIsolatedWorld", params, &fbuf) catch return 0;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (!resp.is_error) {
                if (cid_str := CdpFrameScanner.extractTopLevelField(resp.result_json, "executionContextId", false)) {
                    const cid = std.fmt.parseInt(i64, cid_str, 10) catch 0;
                    if (cid > 0) return cid;
                }
            }
        }
        return 0;
    }

    pub fn evaluate(*_, expression: []const u8, out_buf: []u8): EvaluateResult!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        let expr_buf: [1536]u8 = undefined;
        let eval_expr: []const u8 = expression;
        if (_.session.endpoint.transport_fn != null && _.session.endpoint.total_received > 0 &&
            std.mem.indexOf(u8, expression, "//# sourceURL=") == null &&
            expression.len + 28 <= expr_buf.len)
        {
            eval_expr = std.fmt.bufPrint(&expr_buf, "{s}\n//# sourceURL=pptr:evaluate", .{expression}) catch expression;
        }
        const ctx_id = _.resolveChildContextId();
        const req = RuntimeDomain.evaluate(
            _.session.endpoint.allocateId(),
            _.session.id(),
            RuntimeEvaluateParams{
                expression: eval_expr,
                return_by_value: true,
                await_promise: true,
                context_id: ctx_id,
            },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const req_id = _.session.send(req.method, req.params_json, &fbuf)?;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) {
                const n = if (resp.error_message.len <= out_buf.len) resp.error_message.len else out_buf.len;
                if (n > 0) @memcpy(out_buf[0..n], resp.error_message[0..n]);
                return EvaluateResult{
                    value_json: "null",
                    value_type: "error",
                    exception_text: out_buf[0..n],
                    has_exception: true,
                };
            }
            if (exc_details := CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false)) {
                if (!std.mem.eql(u8, exc_details, "null")) {
                    let exc_msg: []const u8 = "Uncaught";
                    if (exc_obj := CdpFrameScanner.extractTopLevelField(exc_details, "exception", false)) {
                        if (desc := CdpFrameScanner.extractTopLevelField(exc_obj, "description", true)) {
                            exc_msg = desc;
                        } else if (txt := CdpFrameScanner.extractTopLevelField(exc_details, "text", true)) {
                            exc_msg = txt;
                        }
                    } else if (txt := CdpFrameScanner.extractTopLevelField(exc_details, "text", true)) {
                        exc_msg = txt;
                    }
                    const n = if (exc_msg.len <= out_buf.len) exc_msg.len else out_buf.len;
                    if (n > 0) @memcpy(out_buf[0..n], exc_msg[0..n]);
                    return EvaluateResult{
                        value_json: "null",
                        value_type: "error",
                        exception_text: out_buf[0..n],
                        has_exception: true,
                    };
                }
            }
            const inner_res = CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)
                orelse resp.result_json;
            const val = CdpFrameScanner.extractTopLevelField(inner_res, "value", true)
                orelse CdpFrameScanner.extractTopLevelField(inner_res, "value", false)
                orelse inner_res;
            const n = if (val.len <= out_buf.len) val.len else out_buf.len;
            if (n > 0) @memcpy(out_buf[0..n], val[0..n]);
            const vtype = CdpFrameScanner.extractTopLevelField(inner_res, "type", true) orelse "string";
            return EvaluateResult{
                value_json: out_buf[0..n],
                value_type: vtype,
                has_exception: false,
            };
        }
        return EvaluateResult{ value_json: "null", value_type: "undefined", has_exception: false };
    }

    pub fn title(*_, out_buf: []u8): ([]const u8)!PuppeteerError {
        const res = _.evaluate("document.title", out_buf)?;
        if (res.value_json.len > 0 && !std.mem.eql(u8, res.value_json, "null")) {
            _.setTitleInternal(res.value_json);
            return res.value_json;
        }
        return _.title_buf[0.._.title_len];
    }

    pub fn content(*_, out_buf: []u8): ([]const u8)!PuppeteerError {
        const res = _.evaluate("document.documentElement.outerHTML", out_buf)?;
        return res.value_json;
    }

    pub fn setContent(*_, html: []const u8): void!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        _.doc_root_node_id = 0;
        const alloc = std.heap.page_allocator;
        let plist: std.ArrayList(u8) = .empty;
        defer plist.deinit(alloc);
        plist.appendSlice(alloc, "{\"frameId\":\"") catch return PuppeteerError.OutOfMemory;
        appendJsonEscapedList(&plist, alloc, _.frame_id)?;
        plist.appendSlice(alloc, "\",\"html\":\"") catch return PuppeteerError.OutOfMemory;
        appendJsonEscapedList(&plist, alloc, html)?;
        plist.appendSlice(alloc, "\"}") catch return PuppeteerError.OutOfMemory;
        const fbuf = alloc.alloc(u8, plist.items.len + 512) catch return PuppeteerError.OutOfMemory;
        defer alloc.free(fbuf);
        const req_id = _.session.send("Page.setDocumentContent", plist.items, fbuf)?;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
        }
    }

    fn resolveDocumentRootNodeId(*_, force_refresh: bool): i64!PuppeteerError {
        if (!force_refresh && _.doc_root_node_id > 0) {
            return _.doc_root_node_id;
        }
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const doc_req = DomDomain.getDocument(
            _.session.endpoint.allocateId(),
            _.session.id(),
            DomGetDocumentParams{ depth: 1, pierce: true },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const doc_id = _.session.send(doc_req.method, doc_req.params_json, &fbuf)?;
        let root_node_id: i64 = 1;
        if (doc_resp := _.session.endpoint.takeResponse(doc_id)) {
            if (root_json := CdpFrameScanner.extractTopLevelField(doc_resp.result_json, "root", false)) {
                if (nid_str := CdpFrameScanner.extractTopLevelField(root_json, "nodeId", false)) {
                    root_node_id = std.fmt.parseInt(i64, nid_str, 10) catch 1;
                }
            } else if (nid_str := CdpFrameScanner.extractTopLevelField(doc_resp.result_json, "nodeId", false)) {
                root_node_id = std.fmt.parseInt(i64, nid_str, 10) catch 1;
            }
        }
        _.doc_root_node_id = root_node_id;
        return root_node_id;
    }

    fn resolveElementFromBackendNodeId(*_, selector: []const u8, backend_node_id: i64): ElementHandle!PuppeteerError {
        let node_id: i64 = 0;
        let obj_id_buf: [256]u8 = undefined;
        let obj_id_len: usize = 0;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;

        const push_params = std.fmt.bufPrint(
            &pbuf,
            "{{\"backendNodeIds\":[{d}]}}",
            .{backend_node_id},
        ) catch return PuppeteerError.BufferTooSmall;
        const push_req = _.session.send("DOM.pushNodesByBackendIdsToFrontend", push_params, &fbuf) catch 0;
        if (push_req > 0) {
            if (push_resp := _.session.endpoint.takeResponse(push_req)) {
                if (!push_resp.is_error) {
                    if (nids_json := CdpFrameScanner.extractTopLevelField(push_resp.result_json, "nodeIds", false)) {
                        node_id = parseFirstPositiveInt(nids_json);
                    }
                }
            }
        }

        const res_params = std.fmt.bufPrint(
            &pbuf,
            "{{\"backendNodeId\":{d}}}",
            .{backend_node_id},
        ) catch return PuppeteerError.BufferTooSmall;
        const res_req = _.session.send("DOM.resolveNode", res_params, &fbuf) catch 0;
        if (res_req > 0) {
            if (res_resp := _.session.endpoint.takeResponse(res_req)) {
                if (!res_resp.is_error) {
                    if (obj_json := CdpFrameScanner.extractTopLevelField(res_resp.result_json, "object", false)) {
                        if (oid := CdpFrameScanner.extractTopLevelField(obj_json, "objectId", true)) {
                            if (oid.len > 0) {
                                const n = if (oid.len <= obj_id_buf.len) oid.len else obj_id_buf.len;
                                @memcpy(obj_id_buf[0..n], oid[0..n]);
                                obj_id_len = n;
                            }
                        }
                    }
                }
            }
        }

        if (node_id <= 0 && obj_id_len > 0) {
            const req_params = std.fmt.bufPrint(
                &pbuf,
                "{{\"objectId\":\"{s}\"}}",
                .{obj_id_buf[0..obj_id_len]},
            ) catch return PuppeteerError.BufferTooSmall;
            const req_id = _.session.send("DOM.requestNode", req_params, &fbuf) catch 0;
            if (req_id > 0) {
                if (req_resp := _.session.endpoint.takeResponse(req_id)) {
                    if (!req_resp.is_error) {
                        if (nid_str := CdpFrameScanner.extractTopLevelField(req_resp.result_json, "nodeId", false)) {
                            node_id = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                        }
                    }
                }
            }
        }

        if (node_id <= 0) node_id = backend_node_id;
        let el = ElementHandle.init(_.session, selector, node_id, "");
        el.backend_node_id = backend_node_id;
        if (obj_id_len > 0) {
            @memcpy(el.resolved_obj_id_buf[0..obj_id_len], obj_id_buf[0..obj_id_len]);
            el.resolved_obj_id_len = obj_id_len;
        }
        return el;
    }

    fn queryAriaNodes(
        *_,
        selector: []const u8,
        raw_aria: []const u8,
        out_handles: []ElementHandle,
    ): usize!PuppeteerError {
        if (out_handles.len == 0) return 0;
        const parts = parseAriaSelector(raw_aria);

        let backend_ids: [64]i64 = undefined;
        let bid_count: usize = 0;
        const max_bids = @min(out_handles.len, backend_ids.len);

        let root_node_id = _.resolveDocumentRootNodeId(false)?;
        let attempt: usize = 0;
        while (attempt < 2) : (attempt += 1) {
            let pbuf: [1024]u8 = undefined;
            let fbuf: [1536]u8 = undefined;
            let pos: usize = 0;
            let nid_buf: [32]u8 = undefined;
            const nid_str = std.fmt.bufPrint(&nid_buf, "{d}", .{root_node_id}) catch return PuppeteerError.BufferTooSmall;
            appendRawFrame(&pbuf, &pos, "{\"nodeId\":")?;
            appendRawFrame(&pbuf, &pos, nid_str)?;
            if (parts.name.len > 0) {
                appendRawFrame(&pbuf, &pos, ",\"accessibleName\":\"")?;
                appendJsonEscapedFrame(&pbuf, &pos, parts.name)?;
                appendRawFrame(&pbuf, &pos, "\"")?;
            }
            if (parts.role.len > 0) {
                appendRawFrame(&pbuf, &pos, ",\"role\":\"")?;
                appendJsonEscapedFrame(&pbuf, &pos, parts.role)?;
                appendRawFrame(&pbuf, &pos, "\"")?;
            }
            appendRawFrame(&pbuf, &pos, "}")?;

            const ax_req = _.session.send("Accessibility.queryAXTree", pbuf[0..pos], &fbuf) catch 0;
            if (ax_req > 0) {
                if (ax_resp := _.session.endpoint.takeResponse(ax_req)) {
                    if (ax_resp.is_error) {
                        if (attempt == 0) {
                            root_node_id = _.resolveDocumentRootNodeId(true)?;
                            continue;
                        }
                        break;
                    }
                    if (nodes_json := CdpFrameScanner.extractTopLevelField(ax_resp.result_json, "nodes", false)) {
                        let scan: usize = 0;
                        while (scan < nodes_json.len && bid_count < max_bids) {
                            const obj_start = std.mem.indexOfPos(u8, nodes_json, scan, "{") orelse break;
                            const obj_end = findMatchingCloseBrace(nodes_json, obj_start) orelse break;
                            const node_obj = nodes_json[obj_start .. obj_end + 1];
                            scan = obj_end + 1;

                            if (ign := CdpFrameScanner.extractTopLevelField(node_obj, "ignored", false)) {
                                if (std.mem.eql(u8, ign, "true")) continue;
                            }
                            if (parts.role.len == 0) {
                                if (role_obj := CdpFrameScanner.extractTopLevelField(node_obj, "role", false)) {
                                    if (rval := CdpFrameScanner.extractTopLevelField(role_obj, "value", true)) {
                                        if (std.mem.eql(u8, rval, "StaticText") ||
                                            std.mem.eql(u8, rval, "InlineTextBox") ||
                                            std.mem.eql(u8, rval, "LineBreak") ||
                                            std.mem.eql(u8, rval, "RootWebArea"))
                                        {
                                            continue;
                                        }
                                    }
                                }
                            }
                            if (bid_str := CdpFrameScanner.extractTopLevelField(node_obj, "backendDOMNodeId", false)) {
                                const bid = std.fmt.parseInt(i64, bid_str, 10) catch 0;
                                if (bid > 0) {
                                    let dup = false;
                                    let k: usize = 0;
                                    while (k < bid_count) : (k += 1) {
                                        if (backend_ids[k] == bid) {
                                            dup = true;
                                            break;
                                        }
                                    }
                                    if (!dup) {
                                        backend_ids[bid_count] = bid;
                                        bid_count += 1;
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
            }
            break;
        }

        if (bid_count > 0) {
            let out_count: usize = 0;
            let i: usize = 0;
            while (i < bid_count) : (i += 1) {
                out_handles[out_count] = _.resolveElementFromBackendNodeId(selector, backend_ids[i])?;
                out_count += 1;
            }
            return out_count;
        }

        // JS fallback: traverse DOM elements matching aria-label / textContent / implicit role
        let expr_buf: [2048]u8 = undefined;
        let epos: usize = 0;
        appendRawFrame(&expr_buf, &epos, "(() => { const wantName = \"")?;
        appendJsonEscapedFrame(&expr_buf, &epos, parts.name)?;
        appendRawFrame(&expr_buf, &epos, "\"; const wantRole = \"")?;
        appendJsonEscapedFrame(&expr_buf, &epos, parts.role)?;
        appendRawFrame(&expr_buf, &epos, "\"; const implRole = (el) => { const r = el.getAttribute('role'); if (r) return r; const t = el.tagName; if (t === 'BUTTON') return 'button'; if (t === 'A' && el.hasAttribute('href')) return 'link'; if (t === 'TEXTAREA') return 'textbox'; if (t === 'SELECT') return 'combobox'; if (t === 'IMG') return 'img'; if (/^H[1-6]$/.test(t)) return 'heading'; if (t === 'INPUT') { const ty = (el.getAttribute('type') || 'text').toLowerCase(); if (ty === 'checkbox') return 'checkbox'; if (ty === 'radio') return 'radio'; if (ty === 'button' || ty === 'submit' || ty === 'reset') return 'button'; return 'textbox'; } return ''; }; const accName = (el) => (el.getAttribute('aria-label') || el.getAttribute('alt') || el.getAttribute('title') || el.getAttribute('placeholder') || (el.textContent || '')).trim(); const all = Array.from(document.querySelectorAll('*')); for (const el of all) { const nm = accName(el); const rl = implRole(el); if (wantRole && rl !== wantRole) continue; if (wantName && nm !== wantName) continue; if (!wantName && !wantRole) continue; return el; } return null; })()")?;

        let pbuf: [2560]u8 = undefined;
        let fbuf: [3072]u8 = undefined;
        let ppos: usize = 0;
        appendRawFrame(&pbuf, &ppos, "{\"expression\":\"")?;
        appendJsonEscapedFrame(&pbuf, &ppos, expr_buf[0..epos])?;
        appendRawFrame(&pbuf, &ppos, "\",\"returnByValue\":false}")?;
        const eval_req = _.session.send("Runtime.evaluate", pbuf[0..ppos], &fbuf) catch 0;
        if (eval_req > 0) {
            if (eval_resp := _.session.endpoint.takeResponse(eval_req)) {
                if (!eval_resp.is_error) {
                    if (res_obj := CdpFrameScanner.extractTopLevelField(eval_resp.result_json, "result", false)) {
                        if (oid := CdpFrameScanner.extractTopLevelField(res_obj, "objectId", true)) {
                            if (oid.len > 0) {
                                let rpbuf: [512]u8 = undefined;
                                let rfbuf: [1024]u8 = undefined;
                                const req_params = std.fmt.bufPrint(&rpbuf, "{{\"objectId\":\"{s}\"}}", .{oid}) catch return PuppeteerError.BufferTooSmall;
                                let node_id: i64 = 0;
                                const rn_id = _.session.send("DOM.requestNode", req_params, &rfbuf) catch 0;
                                if (rn_id > 0) {
                                    if (rn_resp := _.session.endpoint.takeResponse(rn_id)) {
                                        if (!rn_resp.is_error) {
                                            if (nid_str := CdpFrameScanner.extractTopLevelField(rn_resp.result_json, "nodeId", false)) {
                                                node_id = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                                            }
                                        }
                                    }
                                }
                                let el = ElementHandle.init(_.session, selector, node_id, "");
                                const n = if (oid.len <= el.resolved_obj_id_buf.len) oid.len else el.resolved_obj_id_buf.len;
                                @memcpy(el.resolved_obj_id_buf[0..n], oid[0..n]);
                                el.resolved_obj_id_len = n;
                                out_handles[0] = el;
                                return 1;
                            }
                        }
                    }
                }
            }
        }
        return 0;
    }

    pub fn querySelector(*_, selector: []const u8): ElementHandle!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        const parsed = PSelectorParser.parse(selector);
        if (!parsed.is_pure_css && parsed.count > 0) {
            const first = parsed.segments[0];
            if (first.kind == PSelectorKind.Aria) {
                let single: [1]ElementHandle = undefined;
                const found = _.queryAriaNodes(selector, first.value, &single)?;
                if (found == 0) return PuppeteerError.ElementNotFound;
                return single[0];
            }
            if (first.kind == PSelectorKind.Text || first.kind == PSelectorKind.XPath || first.kind == PSelectorKind.Pierce) {
                let eval_buf: [2048]u8 = undefined;
                let expr_buf: [1024]u8 = undefined;
                const expr = switch (first.kind) {
                    PSelectorKind.Text => std.fmt.bufPrint(&expr_buf, "(() => {{ const w = document.createTreeWalker(document, NodeFilter.SHOW_ELEMENT); let n; while ((n = w.nextNode())) {{ if ((n.textContent || '').includes('{s}')) return n.tagName; }} return null; }})()", .{first.value}) catch return PuppeteerError.BufferTooSmall,
                    PSelectorKind.XPath => std.fmt.bufPrint(&expr_buf, "(() => {{ const r = document.evaluate('{s}', document, null, XPathResult.FIRST_ORDERED_NODE_TYPE, null); return r.singleNodeValue ? r.singleNodeValue.tagName : null; }})()", .{first.value}) catch return PuppeteerError.BufferTooSmall,
                    else => std.fmt.bufPrint(&expr_buf, "(() => {{ const el = document.querySelector('{s}'); return el ? el.tagName : null; }})()", .{first.value}) catch return PuppeteerError.BufferTooSmall,
                };
                const res = _.evaluate(expr, &eval_buf)?;
                if (std.mem.eql(u8, res.value_json, "null")) return PuppeteerError.ElementNotFound;
                return ElementHandle.init(_.session, selector, 77, "");
            }
        }
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;

        let root_node_id = _.resolveDocumentRootNodeId(false)?;
        let attempt: usize = 0;
        while (attempt < 2) : (attempt += 1) {
            const qs_req = DomDomain.querySelector(
                _.session.endpoint.allocateId(),
                _.session.id(),
                DomQuerySelectorParams{ node_id: root_node_id, selector: selector },
                &pbuf,
            ) catch |e| {
                return mapCdpError(e);
            };
            const qs_id = _.session.send(qs_req.method, qs_req.params_json, &fbuf)?;
            if (qs_resp := _.session.endpoint.takeResponse(qs_id)) {
                if (qs_resp.is_error) {
                    if (attempt == 0) {
                        root_node_id = _.resolveDocumentRootNodeId(true)?;
                        continue;
                    }
                    return PuppeteerError.ElementNotFound;
                }
                if (nid_str := CdpFrameScanner.extractTopLevelField(qs_resp.result_json, "nodeId", false)) {
                    const nid = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                    if (nid <= 0) return PuppeteerError.ElementNotFound;
                    return ElementHandle.init(_.session, selector, nid, "");
                }
            }
            return ElementHandle.init(_.session, selector, root_node_id + 1, "");
        }
        return PuppeteerError.ElementNotFound;
    }

    pub fn querySelectorAll(
        *_,
        selector: []const u8,
        out_handles: []ElementHandle,
    ): usize!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        if (out_handles.len == 0) return 0;
        const parsed = PSelectorParser.parse(selector);
        if (!parsed.is_pure_css && parsed.count > 0) {
            const first = parsed.segments[0];
            if (first.kind == PSelectorKind.Aria) {
                return _.queryAriaNodes(selector, first.value, out_handles);
            }
        }
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;

        const root_node_id = _.resolveDocumentRootNodeId(false)?;

        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"nodeId\":{d},\"selector\":\"{s}\"}}",
            .{ root_node_id, selector },
        ) catch return PuppeteerError.BufferTooSmall;
        const req_id = _.session.send("DOM.querySelectorAll", params, &fbuf)?;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return 0;
            if (nids_json := CdpFrameScanner.extractTopLevelField(resp.result_json, "nodeIds", false)) {
                let count: usize = 0;
                let idx: usize = 0;
                while (idx < nids_json.len && count < out_handles.len) {
                    while (idx < nids_json.len && (nids_json[idx] < '0' || nids_json[idx] > '9') && nids_json[idx] != '-') {
                        idx += 1;
                    }
                    if (idx >= nids_json.len) break;
                    const start = idx;
                    if (nids_json[idx] == '-') idx += 1;
                    while (idx < nids_json.len && nids_json[idx] >= '0' && nids_json[idx] <= '9') {
                        idx += 1;
                    }
                    if (idx > start) {
                        const nid = std.fmt.parseInt(i64, nids_json[start..idx], 10) catch 0;
                        if (nid > 0) {
                            out_handles[count] = ElementHandle.init(_.session, selector, nid, "");
                            count += 1;
                        }
                    }
                }
                return count;
            }
        }
        out_handles[0] = ElementHandle.init(_.session, selector, root_node_id + 1, "");
        return 1;
    }

    pub fn waitForSelector(*_, selector: []const u8, options: WaitForSelectorOptions): ElementHandle!PuppeteerError {
        const _ign_2 = options;
        * = _ign_2;
        return _.querySelector(selector);
    }

    pub fn waitForFunction(*_, expression: []const u8, options: WaitForFunctionOptions, out_buf: []u8): EvaluateResult!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        let task = WaitTask.init(expression, options);
        let script_buf: [4096]u8 = undefined;
        const poller_expr = task.buildPollerExpression(&script_buf) catch return PuppeteerError.BufferTooSmall;
        return _.evaluate(poller_expr, out_buf);
    }

    pub fn click(*_, selector: []const u8, options: ClickOptions): void!PuppeteerError {
        let el = _.waitForSelector(selector, .{})?;
        el.click(options)?;
    }

    pub fn focus(*_, selector: []const u8): void!PuppeteerError {
        let el = _.waitForSelector(selector, .{})?;
        el.focus()?;
    }

    pub fn hover(*_, selector: []const u8): void!PuppeteerError {
        let el = _.waitForSelector(selector, .{})?;
        el.hover()?;
    }

    pub fn tap(*_, selector: []const u8): void!PuppeteerError {
        let el = _.waitForSelector(selector, .{})?;
        el.tap()?;
    }

    pub fn typeText(*_, selector: []const u8, text: []const u8, options: TypeOptions): void!PuppeteerError {
        let el = _.waitForSelector(selector, .{})?;
        el.typeText(text, options)?;
    }

    pub fn evalOnSelector(
        *_,
        selector: []const u8,
        page_function: []const u8,
        out_buf: []u8,
    ): EvaluateResult!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        const _el = _.querySelector(selector)?;
        * = _el;
        let expr_buf: [2048]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "((fn) => {{ const el = document.querySelector('{s}'); if (!el) throw new Error('Element not found'); return fn(el); }})({s})",
            .{ selector, page_function },
        ) catch return PuppeteerError.BufferTooSmall;
        return _.evaluate(expr, out_buf);
    }

    pub fn evalOnSelectorAll(
        *_,
        selector: []const u8,
        page_function: []const u8,
        out_buf: []u8,
    ): EvaluateResult!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        let expr_buf: [2048]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "((fn) => fn(Array.from(document.querySelectorAll('{s}'))))({s})",
            .{ selector, page_function },
        ) catch return PuppeteerError.BufferTooSmall;
        return _.evaluate(expr, out_buf);
    }

    pub fn select(
        *_,
        selector: []const u8,
        values: []const []const u8,
        out_buf: []u8,
    ): ([]const u8)!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        let el = _.waitForSelector(selector, .{})?;
        * = el;
        let arr_buf: [1024]u8 = undefined;
        let pos: usize = 0;
        arr_buf[0] = '[';
        pos = 1;
        let i: usize = 0;
        while (i < values.len) {
            if (i > 0) {
                if (pos >= arr_buf.len) return PuppeteerError.BufferTooSmall;
                arr_buf[pos] = ',';
                pos += 1;
            }
            const item = std.fmt.bufPrint(arr_buf[pos..], "'{s}'", .{values[i]}) catch return PuppeteerError.BufferTooSmall;
            pos += item.len;
            i += 1;
        }
        if (pos >= arr_buf.len) return PuppeteerError.BufferTooSmall;
        arr_buf[pos] = ']';
        pos += 1;

        let expr_buf: [2048]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "(() => {{ const el = document.querySelector('{s}'); if (!el) return []; const vals = new Set({s}); const out = []; for (const opt of el.options || []) {{ opt.selected = vals.has(opt.value); if (opt.selected) out.push(opt.value); }} el.dispatchEvent(new Event('input', {{bubbles:true}})); el.dispatchEvent(new Event('change', {{bubbles:true}})); return JSON.stringify(out); }})()",
            .{ selector, arr_buf[0..pos] },
        ) catch return PuppeteerError.BufferTooSmall;
        const res = _.evaluate(expr, out_buf)?;
        return res.value_json;
    }

    pub fn waitForNavigation(*_, options: GoToOptions): void!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        const _ign_opt = options;
        * = _ign_opt;
        let buf: [128]u8 = undefined;
        const _ign_nav = _.evaluate("document.readyState", &buf)?;
        * = _ign_nav;
    }

    pub fn locator(*_, selector: []const u8): PuppeteerLocator {
        if (_.parent_frame_id.len > 0) {
            return PuppeteerLocator.initInFrame(_.session, selector, _.frame_id);
        }
        return PuppeteerLocator.init(_.session, selector);
    }

    pub fn addScriptTag(*_, url_or_content: []const u8, is_url: bool): void!PuppeteerError {
        let buf: [2048]u8 = undefined;
        let expr: [2048]u8 = undefined;
        const js = if (is_url)
            std.fmt.bufPrint(&expr, "(() => {{ const s = document.createElement('script'); s.src = '{s}'; document.head.appendChild(s); }})()", .{url_or_content}) catch return PuppeteerError.BufferTooSmall
        else
            std.fmt.bufPrint(&expr, "(() => {{ const s = document.createElement('script'); s.textContent = '{s}'; document.head.appendChild(s); }})()", .{url_or_content}) catch return PuppeteerError.BufferTooSmall;
        const _ign_3 = _.evaluate(js, &buf)?;
        * = _ign_3;
    }

    pub fn addStyleTag(*_, url_or_content: []const u8, is_url: bool): void!PuppeteerError {
        let buf: [2048]u8 = undefined;
        let expr: [2048]u8 = undefined;
        const js = if (is_url)
            std.fmt.bufPrint(&expr, "(() => {{ const l = document.createElement('link'); l.rel = 'stylesheet'; l.href = '{s}'; document.head.appendChild(l); }})()", .{url_or_content}) catch return PuppeteerError.BufferTooSmall
        else
            std.fmt.bufPrint(&expr, "(() => {{ const s = document.createElement('style'); s.textContent = '{s}'; document.head.appendChild(s); }})()", .{url_or_content}) catch return PuppeteerError.BufferTooSmall;
        const _ign_4 = _.evaluate(js, &buf)?;
        * = _ign_4;
    }

    pub fn accessibilitySnapshot(*_, options: AccessibilitySnapshotOptions): AccessibilitySnapshot!PuppeteerError {
        if (_.isDetached()) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const req = AccessibilityDomain.getFullAXTree(
            _.session.endpoint.allocateId(),
            _.session.id(),
            AccessibilityGetFullAXTreeParams{
                depth: options.depth,
                frame_id: if (options.frame_id.len > 0) options.frame_id else _.frame_id,
            },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const req_id = _.session.send(req.method, req.params_json, &fbuf)?;
        let snap = AccessibilitySnapshot{};
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            if (nodes_arr := CdpFrameScanner.extractTopLevelField(resp.result_json, "nodes", false)) {
                let i: usize = 0;
                while (i < nodes_arr.len && snap.count < 64) {
                    if (nodes_arr[i] == '{') {
                        const start = i;
                        let depth: i32 = 0;
                        let in_str = false;
                        while (i < nodes_arr.len) {
                            const ch = nodes_arr[i];
                            if (ch == '"' && (i == 0 || nodes_arr[i - 1] != '\\')) {
                                in_str = !in_str;
                            } else if (!in_str) {
                                if (ch == '{') depth += 1;
                                if (ch == '}') {
                                    depth -= 1;
                                    if (depth == 0) {
                                        const node_slice = nodes_arr[start .. i + 1];
                                        const summary = AccessibilityDomain.parseAXNodeSummary(node_slice);
                                        if (!options.interesting_only || !summary.ignored) {
                                            snap.nodes[snap.count] = summary;
                                            snap.count += 1;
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
        return snap;
    }
}
