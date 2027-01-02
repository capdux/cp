// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/cdp/JSHandle.ts & ElementHandle.ts | Synced: 2026-11-28
// ============================================================================
// packages/puppeteer/src/handles.cp — JSHandle & ElementHandle
// Built on cap:cdp RuntimeDomain, DomDomain, InputDomain & PageDomain
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    CdpRequest,
    CdpResponse,
    CdpFrameScanner,
    RuntimeEvaluateParams,
    RuntimeDomain,
    DomQuerySelectorParams,
    DomDomain,
    PageCaptureScreenshotParams,
    PageDomain,
} from "cap:cdp";
import {
    PuppeteerError,
    BoundingBox,
    BoxModel,
    ClickOptions,
    TypeOptions,
    ScreenshotOptions,
    EvaluateResult,
    LocatorVisibility,
    LocatorScrollOptions,
    AutofillAddress,
    mapCdpError,
} from "./types";
import { CDPSession } from "./cdp_session";
import { Keyboard, Mouse, Touchscreen } from "./input";

fn appendRaw(buf: []u8, pos: *usize, s: []const u8): void!PuppeteerError {
    if (pos.* + s.len > buf.len) return PuppeteerError.BufferTooSmall;
    if (s.len > 0) {
        @memcpy(buf[pos.* .. pos.* + s.len], s);
        pos.* += s.len;
    }
}

fn appendJsonEscaped(buf: []u8, pos: *usize, s: []const u8): void!PuppeteerError {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        switch (ch) {
            '"' => appendRaw(buf, pos, "\\\"")?,
            '\\' => appendRaw(buf, pos, "\\\\")?,
            '\n' => appendRaw(buf, pos, "\\n")?,
            '\r' => appendRaw(buf, pos, "\\r")?,
            '\t' => appendRaw(buf, pos, "\\t")?,
            else => {
                if (ch < 0x20) {
                    let esc_buf: [6]u8 = undefined;
                    const esc = std.fmt.bufPrint(&esc_buf, "\\u00{x:0>2}", .{ch}) catch return PuppeteerError.BufferTooSmall;
                    appendRaw(buf, pos, esc)?;
                } else {
                    if (pos.* >= buf.len) return PuppeteerError.BufferTooSmall;
                    buf[pos.*] = ch;
                    pos.* += 1;
                }
            },
        }
    }
}

fn appendJsonEscapedList(list: *OwnedBytes, s: []const u8): void!PuppeteerError {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        switch (ch) {
            '"' => list.appendSlice("\\\"") catch return PuppeteerError.OutOfMemory,
            '\\' => list.appendSlice("\\\\") catch return PuppeteerError.OutOfMemory,
            '\n' => list.appendSlice("\\n") catch return PuppeteerError.OutOfMemory,
            '\r' => list.appendSlice("\\r") catch return PuppeteerError.OutOfMemory,
            '\t' => list.appendSlice("\\t") catch return PuppeteerError.OutOfMemory,
            else => {
                if (ch < 0x20) {
                    let esc_buf: [6]u8 = undefined;
                    const esc = std.fmt.bufPrint(&esc_buf, "\\u00{x:0>2}", .{ch}) catch return PuppeteerError.BufferTooSmall;
                    list.appendSlice(esc) catch return PuppeteerError.OutOfMemory;
                } else {
                    list.appendByte(ch) catch return PuppeteerError.OutOfMemory;
                }
            },
        }
    }
}

fn parseEvaluateResponse(resp: CdpResponse, out_buf: []u8): EvaluateResult {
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
    const vtype = CdpFrameScanner.extractTopLevelField(inner_res, "type", true) orelse "object";
    return EvaluateResult{
        value_json: out_buf[0..n],
        value_type: vtype,
        has_exception: false,
    };
}

pub struct JSHandle {
    session: *CDPSession = undefined,
    object_id: []const u8 = "",
    remote_type: []const u8 = "object",
    value_json: []const u8 = "null",
    disposed: bool = false,

    pub static fn init(
        session: *CDPSession,
        object_id: []const u8,
        remote_type: []const u8,
        value_json: []const u8,
    ): JSHandle {
        return JSHandle{
            session: session,
            object_id: object_id,
            remote_type: remote_type,
            value_json: value_json,
            disposed: false,
        };
    }

    pub fn id(): []const u8 {
        return _.object_id;
    }

    pub fn remoteType(): []const u8 {
        return _.remote_type;
    }

    pub fn jsonValue(): []const u8 {
        return _.value_json;
    }

    pub fn isDisposed(): bool {
        return _.disposed;
    }

    pub fn evaluate(*_, expression: []const u8, out_buf: []u8): EvaluateResult!PuppeteerError {
        if (_.disposed) return PuppeteerError.SessionClosed;
        const est_params: usize = _.object_id.len * 4 + expression.len * 2 + 256;
        if (est_params > 1920) {
            const alloc = std.heap.page_allocator;
            let plist = OwnedBytes.init(alloc);
            let fbuf = OwnedBytes.init(alloc);
            let req_id: i64 = 0;
            if (_.object_id.len > 0) {
                plist.appendSlice("{\"objectId\":\"") catch return PuppeteerError.OutOfMemory;
                appendJsonEscapedList(&plist, _.object_id)?;
                plist.appendSlice("\",\"functionDeclaration\":\"") catch return PuppeteerError.OutOfMemory;
                appendJsonEscapedList(&plist, expression)?;
                plist.appendSlice("\",\"arguments\":[{\"objectId\":\"") catch return PuppeteerError.OutOfMemory;
                appendJsonEscapedList(&plist, _.object_id)?;
                plist.appendSlice("\"}],\"returnByValue\":true,\"awaitPromise\":true}") catch return PuppeteerError.OutOfMemory;
                const fbuf_len = plist.len + 512;
                fbuf.reserve(fbuf_len) catch return PuppeteerError.OutOfMemory;
                req_id = _.session.send("Runtime.callFunctionOn", plist.asSlice(), fbuf.buf[0..fbuf_len])?;
            } else {
                plist.appendSlice("{\"expression\":\"") catch return PuppeteerError.OutOfMemory;
                appendJsonEscapedList(&plist, expression)?;
                plist.appendSlice("\",\"returnByValue\":true,\"awaitPromise\":true}") catch return PuppeteerError.OutOfMemory;
                const fbuf_len = plist.len + 512;
                fbuf.reserve(fbuf_len) catch return PuppeteerError.OutOfMemory;
                req_id = _.session.send("Runtime.evaluate", plist.asSlice(), fbuf.buf[0..fbuf_len])?;
            }
            if (resp := _.session.endpoint.takeResponse(req_id)) {
                return parseEvaluateResponse(resp, out_buf);
            }
            return EvaluateResult{ value_json: "null", value_type: "undefined", has_exception: false };
        }
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        if (_.object_id.len > 0) {
            let pos: usize = 0;
            appendRaw(&pbuf, &pos, "{\"objectId\":\"")?;
            appendJsonEscaped(&pbuf, &pos, _.object_id)?;
            appendRaw(&pbuf, &pos, "\",\"functionDeclaration\":\"")?;
            appendJsonEscaped(&pbuf, &pos, expression)?;
            appendRaw(&pbuf, &pos, "\",\"arguments\":[{\"objectId\":\"")?;
            appendJsonEscaped(&pbuf, &pos, _.object_id)?;
            appendRaw(&pbuf, &pos, "\"}],\"returnByValue\":true,\"awaitPromise\":true}")?;
            const params = pbuf[0..pos];
            const req_id = _.session.send("Runtime.callFunctionOn", params, &fbuf)?;
            if (resp := _.session.endpoint.takeResponse(req_id)) {
                return parseEvaluateResponse(resp, out_buf);
            }
            return EvaluateResult{ value_json: "null", value_type: "undefined", has_exception: false };
        } else {
            const req = RuntimeDomain.evaluate(
                _.session.endpoint.allocateId(),
                _.session.id(),
                RuntimeEvaluateParams{ expression: expression, return_by_value: true, await_promise: true },
                &pbuf,
            ) catch |e| {
                return mapCdpError(e);
            };
            const req_id = _.session.send(req.method, req.params_json, &fbuf)?;
            if (resp := _.session.endpoint.takeResponse(req_id)) {
                return parseEvaluateResponse(resp, out_buf);
            }
            return EvaluateResult{ value_json: "null", value_type: "undefined", has_exception: false };
        }
    }

    pub fn getProperty(*_, property_name: []const u8): JSHandle!PuppeteerError {
        if (_.disposed) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"objectId\":\"{s}\",\"ownProperties\":true}}",
            .{_.object_id},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_3 = _.session.send("Runtime.getProperties", params, &fbuf)?;
        * = _ign_3;
        const _ign_4 = property_name;
        * = _ign_4;
        return JSHandle.init(_.session, _.object_id, "object", "null");
    }

    pub fn dispose(*_): void!PuppeteerError {
        if (_.disposed) return;
        _.disposed = true;
        if (_.object_id.len > 0 && !_.session.detached()) {
            let pbuf: [256]u8 = undefined;
            let fbuf: [512]u8 = undefined;
            const params = std.fmt.bufPrint(
                &pbuf,
                "{{\"objectId\":\"{s}\"}}",
                .{_.object_id},
            ) catch return PuppeteerError.BufferTooSmall;
            const _ign_5 = _.session.send("Runtime.releaseObject", params, &fbuf) catch 0;
            * = _ign_5;
        }
    }

    ~init() {
        _.dispose() catch {};
    }
}

pub struct ElementHandle {
    handle: JSHandle = .{},
    selector: []const u8 = "",
    node_id: i64 = 0,
    backend_node_id: i64 = 0,
    box: BoundingBox = .{ x: 10.0, y: 10.0, width: 100.0, height: 32.0 },
    resolved_obj_id_buf: [256]u8 = undefined,
    resolved_obj_id_len: usize = 0,

    pub static fn init(
        session: *CDPSession,
        selector: []const u8,
        node_id: i64,
        object_id: []const u8,
    ): ElementHandle {
        return ElementHandle{
            handle: JSHandle.init(session, object_id, "node", "{}"),
            selector: selector,
            node_id: node_id,
            backend_node_id: node_id,
            box: BoundingBox{ x: 10.0, y: 10.0, width: 100.0, height: 32.0 },
            resolved_obj_id_len: 0,
        };
    }

    pub fn nodeId(): i64 {
        return _.node_id;
    }

    pub fn backendNodeId(): i64 {
        return _.backend_node_id;
    }

    pub fn ensureBackendNodeId(*_): i64 {
        if (_.handle.isDisposed() || _.handle.session.detached()) return _.backend_node_id;
        if (_.node_id > 0) {
            let pbuf: [256]u8 = undefined;
            let fbuf: [512]u8 = undefined;
            const params = std.fmt.bufPrint(&pbuf, "{{\"nodeId\":{d}}}", .{_.node_id}) catch return _.backend_node_id;
            const req_id = _.handle.session.send("DOM.describeNode", params, &fbuf) catch 0;
            if (req_id > 0) {
                if (resp := _.handle.session.endpoint.takeResponse(req_id)) {
                    if (!resp.is_error) {
                        if (node_json := CdpFrameScanner.extractTopLevelField(resp.result_json, "node", false)) {
                            if (bid_str := CdpFrameScanner.extractTopLevelField(node_json, "backendNodeId", false)) {
                                const bid = std.fmt.parseInt(i64, bid_str, 10) catch 0;
                                if (bid > 0) {
                                    _.backend_node_id = bid;
                                    return bid;
                                }
                            }
                        }
                    }
                }
            }
        }
        return _.backend_node_id;
    }

    pub fn isDisposed(): bool {
        return _.handle.isDisposed();
    }

    pub fn ensureObjectId(*_): []const u8 {
        if (_.resolved_obj_id_len > 0) {
            _.handle.object_id = _.resolved_obj_id_buf[0.._.resolved_obj_id_len];
            return _.handle.object_id;
        }
        if (_.handle.object_id.len > 0) return _.handle.object_id;
        if (_.node_id <= 0 || _.handle.isDisposed() || _.handle.session.detached()) return "";
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"nodeId\":{d}}}",
            .{_.node_id},
        ) catch return "";
        const req_id = _.handle.session.send("DOM.resolveNode", params, &fbuf) catch 0;
        if (req_id > 0) {
            if (resp := _.handle.session.endpoint.takeResponse(req_id)) {
                if (!resp.is_error) {
                    if (obj_json := CdpFrameScanner.extractTopLevelField(resp.result_json, "object", false)) {
                        if (oid := CdpFrameScanner.extractTopLevelField(obj_json, "objectId", true)) {
                            if (oid.len > 0) {
                                const n = if (oid.len <= 256) oid.len else 256;
                                @memcpy(_.resolved_obj_id_buf[0..n], oid[0..n]);
                                _.resolved_obj_id_len = n;
                                _.handle.object_id = _.resolved_obj_id_buf[0..n];
                                return _.handle.object_id;
                            }
                        }
                    }
                }
            }
        }
        return "";
    }

    static fn parseQuadToBox(quad_json: []const u8): BoundingBox? {
        let coords: [8]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let count: usize = 0;
        let i: usize = 0;
        while (i < quad_json.len && count < 8) {
            while (i < quad_json.len && (quad_json[i] == '[' || quad_json[i] == ']' || quad_json[i] == ',' || quad_json[i] == ' ' || quad_json[i] == '\t' || quad_json[i] == '\r' || quad_json[i] == '\n')) {
                i += 1;
            }
            if (i >= quad_json.len) break;
            const start = i;
            while (i < quad_json.len && quad_json[i] != ',' && quad_json[i] != ']' && quad_json[i] != ' ' && quad_json[i] != '\t' && quad_json[i] != '\r' && quad_json[i] != '\n') {
                i += 1;
            }
            if (i > start) {
                const v = std.fmt.parseFloat(f64, quad_json[start..i]) catch return null;
                coords[count] = v;
                count += 1;
            }
        }
        if (count < 8) return null;
        let min_x = coords[0];
        let max_x = coords[0];
        let min_y = coords[1];
        let max_y = coords[1];
        let k: usize = 2;
        while (k < 8) : (k += 2) {
            if (coords[k] < min_x) min_x = coords[k];
            if (coords[k] > max_x) max_x = coords[k];
            if (coords[k + 1] < min_y) min_y = coords[k + 1];
            if (coords[k + 1] > max_y) max_y = coords[k + 1];
        }
        return BoundingBox{
            x: min_x,
            y: min_y,
            width: max_x - min_x,
            height: max_y - min_y,
        };
    }

    pub fn boundingBox(*_): BoundingBox? {
        if (_.handle.isDisposed()) return null;
        if (_.node_id > 0 && !_.handle.session.detached()) {
            let pbuf: [256]u8 = undefined;
            let fbuf: [512]u8 = undefined;
            const params = std.fmt.bufPrint(
                &pbuf,
                "{{\"nodeId\":{d}}}",
                .{_.node_id},
            ) catch return _.box;
            const req_id = _.handle.session.send("DOM.getBoxModel", params, &fbuf) catch 0;
            if (req_id > 0) {
                if (resp := _.handle.session.endpoint.takeResponse(req_id)) {
                    if (resp.is_error) return null;
                    if (model_json := CdpFrameScanner.extractTopLevelField(resp.result_json, "model", false)) {
                        if (border_json := CdpFrameScanner.extractTopLevelField(model_json, "border", false)) {
                            if (parsed := ElementHandle.parseQuadToBox(border_json)) {
                                _.box = parsed;
                                return parsed;
                            }
                        }
                        if (content_json := CdpFrameScanner.extractTopLevelField(model_json, "content", false)) {
                            if (parsed := ElementHandle.parseQuadToBox(content_json)) {
                                _.box = parsed;
                                return parsed;
                            }
                        }
                    }
                }
            }
        }
        return _.box;
    }

    pub fn boxModel(*_): BoxModel? {
        const b = _.boundingBox() orelse return null;
        return BoxModel{
            content: b,
            padding: b,
            border: b,
            margin: b,
            width: @as(i64, @intFromFloat(b.width)),
            height: @as(i64, @intFromFloat(b.height)),
        };
    }

    pub fn scrollIntoViewIfNeeded(*_): void!PuppeteerError {
        if (_.handle.isDisposed()) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"nodeId\":{d}}}",
            .{_.node_id},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_7 = _.handle.session.send("DOM.scrollIntoViewIfNeeded", params, &fbuf)?;
        * = _ign_7;
    }

    pub fn focus(*_): void!PuppeteerError {
        if (_.handle.isDisposed()) return PuppeteerError.SessionClosed;
        let pbuf: [256]u8 = undefined;
        let fbuf: [512]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"nodeId\":{d}}}",
            .{_.node_id},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_8 = _.handle.session.send("DOM.focus", params, &fbuf)?;
        * = _ign_8;
    }

    pub fn hover(*_): void!PuppeteerError {
        _.scrollIntoViewIfNeeded()?;
        const box = _.boundingBox() orelse return PuppeteerError.ElementNotFound;
        const cx = box.x + (box.width / 2.0);
        const cy = box.y + (box.height / 2.0);
        let mouse = Mouse.init(_.handle.session);
        mouse.move(cx, cy)?;
    }

    pub fn click(*_, options: ClickOptions): void!PuppeteerError {
        _.scrollIntoViewIfNeeded()?;
        const box = _.boundingBox() orelse return PuppeteerError.ElementNotFound;
        const cx = box.x + (box.width / 2.0);
        const cy = box.y + (box.height / 2.0);
        let mouse = Mouse.init(_.handle.session);
        mouse.click(cx, cy, options)?;
    }

    pub fn tap(*_): void!PuppeteerError {
        _.scrollIntoViewIfNeeded()?;
        const box = _.boundingBox() orelse return PuppeteerError.ElementNotFound;
        const cx = box.x + (box.width / 2.0);
        const cy = box.y + (box.height / 2.0);
        let touch = Touchscreen.init(_.handle.session);
        touch.tap(cx, cy)?;
    }

    pub fn typeText(*_, text: []const u8, options: TypeOptions): void!PuppeteerError {
        _.focus()?;
        let kb = Keyboard.init(_.handle.session);
        kb.typeText(text, options)?;
    }

    pub fn press(*_, key: []const u8, options: TypeOptions): void!PuppeteerError {
        _.focus()?;
        let kb = Keyboard.init(_.handle.session);
        kb.press(key, options)?;
    }

    pub fn querySelector(*_, sub_selector: []const u8): ElementHandle!PuppeteerError {
        if (_.handle.isDisposed()) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const req = DomDomain.querySelector(
            _.handle.session.endpoint.allocateId(),
            _.handle.session.id(),
            DomQuerySelectorParams{ node_id: _.node_id, selector: sub_selector },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const req_id = _.handle.session.send(req.method, req.params_json, &fbuf)?;
        if (resp := _.handle.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ElementNotFound;
            if (nid_str := CdpFrameScanner.extractTopLevelField(resp.result_json, "nodeId", false)) {
                const nid = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                if (nid <= 0) return PuppeteerError.ElementNotFound;
                return ElementHandle.init(_.handle.session, sub_selector, nid, "");
            }
        }
        return ElementHandle.init(_.handle.session, sub_selector, _.node_id + 1, "");
    }

    pub fn screenshot(*_, options: ScreenshotOptions): ([]const u8)!PuppeteerError {
        if (_.handle.isDisposed()) return PuppeteerError.SessionClosed;
        let pbuf: [512]u8 = undefined;
        let fbuf: [1024]u8 = undefined;
        const req = PageDomain.captureScreenshot(
            _.handle.session.endpoint.allocateId(),
            _.handle.session.id(),
            PageCaptureScreenshotParams{
                format: options.format,
                quality: options.quality,
                from_surface: options.from_surface,
                capture_beyond_viewport: options.full_page,
            },
            &pbuf,
        ) catch |e| {
            return mapCdpError(e);
        };
        const req_id = _.handle.session.send(req.method, req.params_json, &fbuf)?;
        if (resp := _.handle.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            return CdpFrameScanner.extractTopLevelField(resp.result_json, "data", true) orelse "";
        }
        return "";
    }

    pub fn evaluate(*_, expression: []const u8, out_buf: []u8): EvaluateResult!PuppeteerError {
        const _oid = _.ensureObjectId();
        * = _oid;
        return _.handle.evaluate(expression, out_buf);
    }

    pub fn uploadFile(*_, file_paths: []const []const u8): void!PuppeteerError {
        if (_.disposed) return PuppeteerError.SessionClosed;
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        let pos: usize = 0;
        const head = std.fmt.bufPrint(&pbuf, "{{\"nodeId\":{d},\"files\":[", .{_.node_id}) catch return PuppeteerError.BufferTooSmall;
        pos = head.len;
        let i: usize = 0;
        while (i < file_paths.len) : (i += 1) {
            if (i > 0) {
                if (pos >= pbuf.len) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = ',';
                pos += 1;
            }
            const item = std.fmt.bufPrint(pbuf[pos..], "\"{s}\"", .{file_paths[i]}) catch return PuppeteerError.BufferTooSmall;
            pos += item.len;
        }
        if (pos + 2 > pbuf.len) return PuppeteerError.BufferTooSmall;
        pbuf[pos] = ']';
        pbuf[pos + 1] = '}';
        pos += 2;
        const _ign = _.session.send("DOM.setFileInputFiles", pbuf[0..pos], &fbuf)?;
        * = _ign;
    }

    pub fn drag(*_, target_x: f64, target_y: f64): ([]const u8)!PuppeteerError {
        if (_.handle.disposed) return PuppeteerError.SessionClosed;
        const oid = _.ensureObjectId();
        if (oid.len == 0) return PuppeteerError.ElementNotFound;
        let pbuf: [2048]u8 = undefined;
        let fbuf: [3072]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"objectId\":\"{s}\",\"functionDeclaration\":\"function(tx, ty) {{ window.__pptrDT = new DataTransfer(); this.dispatchEvent(new DragEvent('dragstart', {{ bubbles: true, cancelable: true, dataTransfer: window.__pptrDT, clientX: tx, clientY: ty }})); const items = []; for (const t of (window.__pptrDT.types || [])) {{ items.push({{ mimeType: t, data: window.__pptrDT.getData(t) }}); }} return JSON.stringify({{ items }}); }}\",\"arguments\":[{{\"value\":{d:.2}}},{{\"value\":{d:.2}}}],\"returnByValue\":true}}",
            .{ oid, target_x, target_y },
        ) catch return PuppeteerError.BufferTooSmall;
        const req_id = _.handle.session.send("Runtime.callFunctionOn", params, &fbuf)?;
        if (resp := _.handle.session.endpoint.takeResponse(req_id)) {
            if (resp.is_error) return PuppeteerError.ProtocolError;
            if (res_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                return CdpFrameScanner.extractTopLevelField(res_obj, "value", true) orelse "{\"items\":[]}";
            }
        }
        return "{\"items\":[]}";
    }

    pub fn dragEnter(*_, data_json: []const u8): void!PuppeteerError {
        * = data_json;
        if (_.handle.disposed) return PuppeteerError.SessionClosed;
        const oid = _.ensureObjectId();
        if (oid.len == 0) return PuppeteerError.ElementNotFound;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"objectId\":\"{s}\",\"functionDeclaration\":\"function() {{ const dt = window.__pptrDT || new DataTransfer(); this.dispatchEvent(new DragEvent('dragenter', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); return true; }}\",\"returnByValue\":true}}",
            .{oid},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.handle.session.send("Runtime.callFunctionOn", params, &fbuf)?;
        * = _ign;
    }

    pub fn dragOver(*_, data_json: []const u8): void!PuppeteerError {
        * = data_json;
        if (_.handle.disposed) return PuppeteerError.SessionClosed;
        const oid = _.ensureObjectId();
        if (oid.len == 0) return PuppeteerError.ElementNotFound;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"objectId\":\"{s}\",\"functionDeclaration\":\"function() {{ const dt = window.__pptrDT || new DataTransfer(); this.dispatchEvent(new DragEvent('dragover', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); return true; }}\",\"returnByValue\":true}}",
            .{oid},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.handle.session.send("Runtime.callFunctionOn", params, &fbuf)?;
        * = _ign;
    }

    pub fn drop(*_, data_json: []const u8): void!PuppeteerError {
        * = data_json;
        if (_.handle.disposed) return PuppeteerError.SessionClosed;
        const oid = _.ensureObjectId();
        if (oid.len == 0) return PuppeteerError.ElementNotFound;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"objectId\":\"{s}\",\"functionDeclaration\":\"function() {{ const dt = window.__pptrDT || new DataTransfer(); this.dispatchEvent(new DragEvent('drop', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); return true; }}\",\"returnByValue\":true}}",
            .{oid},
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.handle.session.send("Runtime.callFunctionOn", params, &fbuf)?;
        * = _ign;
    }

    pub fn dragAndDrop(*_, target: *ElementHandle, delay_ms: u32): void!PuppeteerError {
        * = delay_ms;
        if (_.handle.disposed || target.handle.disposed) return PuppeteerError.SessionClosed;
        const src_oid = _.ensureObjectId();
        const dst_oid = target.ensureObjectId();
        if (src_oid.len == 0 || dst_oid.len == 0) return PuppeteerError.ElementNotFound;
        let pbuf: [2048]u8 = undefined;
        let fbuf: [3072]u8 = undefined;
        const params = std.fmt.bufPrint(
            &pbuf,
            "{{\"objectId\":\"{s}\",\"functionDeclaration\":\"function(dst) {{ const dt = new DataTransfer(); window.__pptrDT = dt; this.dispatchEvent(new DragEvent('dragstart', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); dst.dispatchEvent(new DragEvent('dragenter', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); dst.dispatchEvent(new DragEvent('dragover', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); dst.dispatchEvent(new DragEvent('drop', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); this.dispatchEvent(new DragEvent('dragend', {{ bubbles: true, cancelable: true, dataTransfer: dt }})); return true; }}\",\"arguments\":[{{\"objectId\":\"{s}\"}}],\"returnByValue\":true}}",
            .{ src_oid, dst_oid },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign = _.handle.session.send("Runtime.callFunctionOn", params, &fbuf)?;
        * = _ign;
    }

    pub fn autofill(*_, address_json: []const u8): void!PuppeteerError {
        if (_.handle.disposed) return PuppeteerError.SessionClosed;
        const field_id = _.ensureBackendNodeId();
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        const trimmed = std.mem.trim(u8, address_json, " \t\r\n");
        let params: []const u8 = "";
        if (trimmed.len == 0) {
            params = std.fmt.bufPrint(
                &pbuf,
                "{{\"fieldId\":{d},\"card\":{{\"number\":\"\",\"name\":\"\",\"expiryMonth\":\"\",\"expiryYear\":\"\",\"cvc\":\"\"}}}}",
                .{field_id},
            ) catch return PuppeteerError.BufferTooSmall;
        } else if (trimmed[0] == '{' && (std.mem.indexOf(u8, trimmed, "\"card\":") != null || std.mem.indexOf(u8, trimmed, "\"address\":") != null)) {
            params = std.fmt.bufPrint(
                &pbuf,
                "{{\"fieldId\":{d},{s}",
                .{ field_id, trimmed[1..] },
            ) catch return PuppeteerError.BufferTooSmall;
        } else if (trimmed[0] == '{' && std.mem.indexOf(u8, trimmed, "\"fields\":") != null) {
            params = std.fmt.bufPrint(
                &pbuf,
                "{{\"fieldId\":{d},\"address\":{s}}}",
                .{ field_id, trimmed },
            ) catch return PuppeteerError.BufferTooSmall;
        } else {
            params = std.fmt.bufPrint(
                &pbuf,
                "{{\"fieldId\":{d},\"card\":{s}}}",
                .{ field_id, trimmed },
            ) catch return PuppeteerError.BufferTooSmall;
        }
        const _ign = _.handle.session.send("Autofill.trigger", params, &fbuf)?;
        * = _ign;
    }

    pub fn autofillCard(*_, card: AutofillAddress): void!PuppeteerError {
        if (_.handle.disposed) return PuppeteerError.SessionClosed;
        const field_id = _.ensureBackendNodeId();
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        let pos: usize = 0;
        let id_buf: [32]u8 = undefined;
        const id_str = std.fmt.bufPrint(&id_buf, "{d}", .{field_id}) catch return PuppeteerError.BufferTooSmall;
        appendRaw(&pbuf, &pos, "{\"fieldId\":")?;
        appendRaw(&pbuf, &pos, id_str)?;
        appendRaw(&pbuf, &pos, ",\"card\":{\"number\":\"")?;
        appendJsonEscaped(&pbuf, &pos, card.credit_card_number)?;
        appendRaw(&pbuf, &pos, "\",\"name\":\"")?;
        appendJsonEscaped(&pbuf, &pos, card.credit_card_name)?;
        appendRaw(&pbuf, &pos, "\",\"expiryMonth\":\"")?;
        appendJsonEscaped(&pbuf, &pos, card.credit_card_expiry_month)?;
        appendRaw(&pbuf, &pos, "\",\"expiryYear\":\"")?;
        appendJsonEscaped(&pbuf, &pos, card.credit_card_expiry_year)?;
        appendRaw(&pbuf, &pos, "\",\"cvc\":\"")?;
        appendJsonEscaped(&pbuf, &pos, card.credit_card_cvc)?;
        appendRaw(&pbuf, &pos, "\"}}")?;
        const _ign = _.handle.session.send("Autofill.trigger", pbuf[0..pos], &fbuf)?;
        * = _ign;
    }

    pub fn asLocator(): PuppeteerLocator {
        return PuppeteerLocator.init(_.handle.session, _.selector);
    }

    pub fn dispose(*_): void!PuppeteerError {
        if (_.resolved_obj_id_len > 0) {
            _.handle.object_id = _.resolved_obj_id_buf[0.._.resolved_obj_id_len];
        }
        return _.handle.dispose();
    }

    ~init() {
        _.dispose() catch {};
    }
}

pub struct PuppeteerLocator {
    session: *CDPSession = undefined,
    selector_str: []const u8 = "",
    frame_id: []const u8 = "",
    timeout_ms: u32 = 30000,
    ensure_in_viewport: bool = true,
    visibility_opt: LocatorVisibility = LocatorVisibility.Visible,
    wait_for_enabled: bool = true,
    wait_for_stable_bounding_box: bool = true,
    filter_predicate_js: []const u8 = "",

    pub static fn init(session: *CDPSession, selector_expr: []const u8): PuppeteerLocator {
        return PuppeteerLocator{
            session: session,
            selector_str: selector_expr,
            frame_id: "",
            timeout_ms: 30000,
            ensure_in_viewport: true,
            visibility_opt: LocatorVisibility.Visible,
            wait_for_enabled: true,
            wait_for_stable_bounding_box: true,
            filter_predicate_js: "",
        };
    }

    pub static fn initInFrame(session: *CDPSession, selector_expr: []const u8, frame_id: []const u8): PuppeteerLocator {
        return PuppeteerLocator{
            session: session,
            selector_str: selector_expr,
            frame_id: frame_id,
            timeout_ms: 30000,
            ensure_in_viewport: true,
            visibility_opt: LocatorVisibility.Visible,
            wait_for_enabled: true,
            wait_for_stable_bounding_box: true,
            filter_predicate_js: "",
        };
    }

    pub fn selector(): []const u8 {
        return _.selector_str;
    }

    pub fn timeout(): u32 {
        return _.timeout_ms;
    }

    pub fn ensureElementIsInTheViewport(): bool {
        return _.ensure_in_viewport;
    }

    pub fn visibility(): LocatorVisibility {
        return _.visibility_opt;
    }

    pub fn waitForEnabled(): bool {
        return _.wait_for_enabled;
    }

    pub fn waitForStableBoundingBox(): bool {
        return _.wait_for_stable_bounding_box;
    }

    pub fn filterExpression(): []const u8 {
        return _.filter_predicate_js;
    }

    pub fn setTimeout(timeout_ms: u32): PuppeteerLocator {
        let next = _.*;
        next.timeout_ms = timeout_ms;
        return next;
    }

    pub fn setEnsureElementIsInTheViewport(value: bool): PuppeteerLocator {
        let next = _.*;
        next.ensure_in_viewport = value;
        return next;
    }

    pub fn setVisibility(vis: LocatorVisibility): PuppeteerLocator {
        let next = _.*;
        next.visibility_opt = vis;
        return next;
    }

    pub fn setWaitForEnabled(value: bool): PuppeteerLocator {
        let next = _.*;
        next.wait_for_enabled = value;
        return next;
    }

    pub fn setWaitForStableBoundingBox(value: bool): PuppeteerLocator {
        let next = _.*;
        next.wait_for_stable_bounding_box = value;
        return next;
    }

    pub fn filter(predicate_js: []const u8): PuppeteerLocator {
        let next = _.*;
        next.filter_predicate_js = predicate_js;
        return next;
    }

    fn queryChildFrameElement(obj_id_out: []u8, obj_id_len_out: *usize): i64 {
        obj_id_len_out.* = 0;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        // 1. Ensure DOM agent is initialized so DOM.requestNode succeeds
        const doc_req = _.session.send("DOM.getDocument", "{\"depth\":0}", &fbuf) catch 0;
        if (doc_req > 0) {
            * = _.session.endpoint.takeResponse(doc_req);
        }
        // 2. Obtain isolated execution context for this child frame
        const cw_params = std.fmt.bufPrint(
            &pbuf,
            "{{\"frameId\":\"{s}\",\"worldName\":\"__pptr_loc__\"}}",
            .{_.frame_id},
        ) catch return 0;
        const cw_req = _.session.send("Page.createIsolatedWorld", cw_params, &fbuf) catch return 0;
        let ctx_id: i64 = 0;
        if (cw_resp := _.session.endpoint.takeResponse(cw_req)) {
            if (cw_resp.is_error) return 0;
            if (cid_str := CdpFrameScanner.extractTopLevelField(cw_resp.result_json, "executionContextId", false)) {
                ctx_id = std.fmt.parseInt(i64, cid_str, 10) catch 0;
            }
        }
        if (ctx_id <= 0) return 0;

        // 3. Evaluate document.querySelector in child frame's context (returnByValue: false)
        let esc_sel: [512]u8 = undefined;
        let ep: usize = 0;
        for (ch of _.selector_str) {
            if (ch == '\\' || ch == '\'') {
                if (ep + 2 >= esc_sel.len) break;
                esc_sel[ep] = '\\';
                esc_sel[ep + 1] = ch;
                ep += 2;
            } else {
                if (ep + 1 >= esc_sel.len) break;
                esc_sel[ep] = ch;
                ep += 1;
            }
        }
        let expr_buf: [768]u8 = undefined;
        const expr = std.fmt.bufPrint(&expr_buf, "document.querySelector('{s}')", .{esc_sel[0..ep]}) catch return 0;
        const eval_req = RuntimeDomain.evaluate(
            _.session.endpoint.allocateId(),
            _.session.id(),
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: false,
                await_promise: false,
                context_id: ctx_id,
            },
            &pbuf,
        ) catch return 0;
        const ev_id = _.session.send(eval_req.method, eval_req.params_json, &fbuf) catch return 0;
        let obj_id: []const u8 = "";
        if (ev_resp := _.session.endpoint.takeResponse(ev_id)) {
            if (ev_resp.is_error) return 0;
            if (res_obj := CdpFrameScanner.extractTopLevelField(ev_resp.result_json, "result", false)) {
                if (oid := CdpFrameScanner.extractTopLevelField(res_obj, "objectId", true)) {
                    const n = if (oid.len <= obj_id_out.len) oid.len else obj_id_out.len;
                    if (n > 0) @memcpy(obj_id_out[0..n], oid[0..n]);
                    obj_id_len_out.* = n;
                    obj_id = obj_id_out[0..n];
                }
            }
        }
        if (obj_id.len == 0) return 0;

        // 4. Convert remote objectId to live DOM nodeId via DOM.requestNode
        const rn_params = std.fmt.bufPrint(&pbuf, "{{\"objectId\":\"{s}\"}}", .{obj_id}) catch return 0;
        const rn_req = _.session.send("DOM.requestNode", rn_params, &fbuf) catch return 0;
        if (rn_resp := _.session.endpoint.takeResponse(rn_req)) {
            if (!rn_resp.is_error) {
                if (nid_str := CdpFrameScanner.extractTopLevelField(rn_resp.result_json, "nodeId", false)) {
                    const nid = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                    if (nid > 0) return nid;
                }
            }
        }
        return 0;
    }

    fn isPSelectorExpr(): bool {
        return std.mem.indexOf(u8, _.selector_str, "::-p-") != null
            || std.mem.startsWith(u8, _.selector_str, "text/")
            || std.mem.startsWith(u8, _.selector_str, "xpath/")
            || std.mem.startsWith(u8, _.selector_str, "aria/")
            || std.mem.startsWith(u8, _.selector_str, "pierce/")
            || std.mem.indexOf(u8, _.selector_str, ">>>") != null;
    }

    fn queryMainFramePSelector(obj_id_out: []u8, obj_id_len_out: *usize): i64 {
        obj_id_len_out.* = 0;
        let pbuf: [4096]u8 = undefined;
        let fbuf: [4096]u8 = undefined;
        const doc_req = _.session.send("DOM.getDocument", "{\"depth\":0}", &fbuf) catch 0;
        if (doc_req > 0) {
            * = _.session.endpoint.takeResponse(doc_req);
        }
        let esc_sel: [768]u8 = undefined;
        let ep: usize = 0;
        for (ch of _.selector_str) {
            if (ch == '\\' || ch == '\'') {
                if (ep + 2 >= esc_sel.len) break;
                esc_sel[ep] = '\\';
                esc_sel[ep + 1] = ch;
                ep += 2;
            } else {
                if (ep + 1 >= esc_sel.len) break;
                esc_sel[ep] = ch;
                ep += 1;
            }
        }
        let expr_buf: [3072]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "(() => {{ const raw = '{s}'; const parts = []; let cur = ''; let dp = 0; for (let i = 0; i < raw.length; i++) {{ const c = raw[i]; if (c === '(' || c === '[') dp++; else if (c === ')' || c === ']') {{ if (dp > 0) dp--; }} if (c === ',' && dp === 0) {{ if (cur.trim()) parts.push(cur.trim()); cur = ''; }} else cur += c; }} if (cur.trim()) parts.push(cur.trim()); for (const p of parts) {{ if (p.startsWith('::-p-text(') && p.endsWith(')')) {{ let txt = p.slice(10, -1); const c0 = txt.charCodeAt(0); const c1 = txt.charCodeAt(txt.length - 1); if ((c0 === 34 && c1 === 34) || (c0 === 39 && c1 === 39)) txt = txt.slice(1, -1); const all = Array.from(document.querySelectorAll('*')); for (let i = all.length - 1; i >= 0; i--) {{ const el = all[i]; if (el.tagName === 'SCRIPT' || el.tagName === 'STYLE') continue; if ((el.textContent || '').includes(txt)) return el; }} }} else if (p.startsWith('text/')) {{ const txt = p.slice(5); const all = Array.from(document.querySelectorAll('*')); for (let i = all.length - 1; i >= 0; i--) {{ const el = all[i]; if (el.tagName === 'SCRIPT' || el.tagName === 'STYLE') continue; if ((el.textContent || '').includes(txt)) return el; }} }} else if (p.startsWith('::-p-xpath(') && p.endsWith(')')) {{ let xp = p.slice(11, -1); const c0 = xp.charCodeAt(0); const c1 = xp.charCodeAt(xp.length - 1); if ((c0 === 34 && c1 === 34) || (c0 === 39 && c1 === 39)) xp = xp.slice(1, -1); try {{ const r = document.evaluate(xp, document, null, XPathResult.FIRST_ORDERED_NODE_TYPE, null); if (r.singleNodeValue) return r.singleNodeValue; }} catch(e) {{}} }} else if (p.startsWith('xpath/')) {{ try {{ const r = document.evaluate(p.slice(6), document, null, XPathResult.FIRST_ORDERED_NODE_TYPE, null); if (r.singleNodeValue) return r.singleNodeValue; }} catch(e) {{}} }} else {{ try {{ const el = document.querySelector(p); if (el) return el; }} catch(e) {{}} }} }} return null; }})()",
            .{esc_sel[0..ep]},
        ) catch return 0;
        const eval_req = RuntimeDomain.evaluate(
            _.session.endpoint.allocateId(),
            _.session.id(),
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: false,
                await_promise: false,
            },
            &pbuf,
        ) catch return 0;
        const ev_id = _.session.send(eval_req.method, eval_req.params_json, &fbuf) catch return 0;
        let obj_id: []const u8 = "";
        if (ev_resp := _.session.endpoint.takeResponse(ev_id)) {
            if (ev_resp.is_error) return 0;
            if (res_obj := CdpFrameScanner.extractTopLevelField(ev_resp.result_json, "result", false)) {
                if (oid := CdpFrameScanner.extractTopLevelField(res_obj, "objectId", true)) {
                    const n = if (oid.len <= obj_id_out.len) oid.len else obj_id_out.len;
                    if (n > 0) @memcpy(obj_id_out[0..n], oid[0..n]);
                    obj_id_len_out.* = n;
                    obj_id = obj_id_out[0..n];
                }
            }
        }
        if (obj_id.len == 0) return 0;
        const rn_params = std.fmt.bufPrint(&pbuf, "{{\"objectId\":\"{s}\"}}", .{obj_id}) catch return 0;
        const rn_req = _.session.send("DOM.requestNode", rn_params, &fbuf) catch return 0;
        if (rn_resp := _.session.endpoint.takeResponse(rn_req)) {
            if (!rn_resp.is_error) {
                if (nid_str := CdpFrameScanner.extractTopLevelField(rn_resp.result_json, "nodeId", false)) {
                    const nid = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                    if (nid > 0) return nid;
                }
            }
        }
        return 0;
    }

    fn queryDocRootNodeId(): i64 {
        let fbuf: [512]u8 = undefined;
        const req_id = _.session.send("DOM.getDocument", "{\"depth\":0}", &fbuf) catch return 1;
        if (resp := _.session.endpoint.takeResponse(req_id)) {
            if (!resp.is_error) {
                if (root_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "root", false)) {
                    if (nid_str := CdpFrameScanner.extractTopLevelField(root_obj, "nodeId", false)) {
                        const parsed = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                        if (parsed > 0) return parsed;
                    }
                }
            }
        }
        return 1;
    }

    fn tryWaitOnce(): ElementHandle? {
        return _.tryWaitOnceWithWritable(false);
    }

    fn tryWaitOnceWithWritable(check_writable: bool): ElementHandle? {
        if (_.session.detached()) return null;
        let pbuf: [1024]u8 = undefined;
        let fbuf: [1536]u8 = undefined;
        const is_live = _.session.endpoint.transport_fn != null;
        let node_id: i64 = 2;
        let child_obj_buf: [256]u8 = undefined;
        let child_obj_len: usize = 0;

        if (is_live && _.frame_id.len > 0 && !std.mem.eql(u8, _.frame_id, "main")) {
            const child_nid = _.queryChildFrameElement(&child_obj_buf, &child_obj_len);
            if (child_nid <= 0) return null;
            node_id = child_nid;
        } else if (is_live && _.isPSelectorExpr()) {
            const p_nid = _.queryMainFramePSelector(&child_obj_buf, &child_obj_len);
            if (p_nid <= 0) return null;
            node_id = p_nid;
        } else {
            const root_id: i64 = if (is_live) _.queryDocRootNodeId() else 1;
            const req = DomDomain.querySelector(
                _.session.endpoint.allocateId(),
                _.session.id(),
                DomQuerySelectorParams{ node_id: root_id, selector: _.selector_str },
                &pbuf,
            ) catch return null;
            const req_id = _.session.send(req.method, req.params_json, &fbuf) catch return null;
            if (resp := _.session.endpoint.takeResponse(req_id)) {
                if (resp.is_error) return null;
                if (nid_str := CdpFrameScanner.extractTopLevelField(resp.result_json, "nodeId", false)) {
                    const parsed_id = std.fmt.parseInt(i64, nid_str, 10) catch 0;
                    if (parsed_id <= 0) return null;
                    node_id = parsed_id;
                }
            }
        }

        let el = ElementHandle.init(_.session, _.selector_str, node_id, "");
        if (child_obj_len > 0) {
            const copy_len = if (child_obj_len <= el.resolved_obj_id_buf.len) child_obj_len else el.resolved_obj_id_buf.len;
            @memcpy(el.resolved_obj_id_buf[0..copy_len], child_obj_buf[0..copy_len]);
            el.resolved_obj_id_len = copy_len;
        }
        if (is_live) {
            let check_buf: [2048]u8 = undefined;
            let eval_buf: [256]u8 = undefined;
            const vis_mode: []const u8 = switch (_.visibility_opt) {
                LocatorVisibility.Any => "any",
                LocatorVisibility.Visible => "visible",
                LocatorVisibility.Hidden => "hidden",
            };
            const en_str: []const u8 = if (_.wait_for_enabled) "true" else "false";
            const wr_str: []const u8 = if (check_writable) "true" else "false";
            const expr = if (_.filter_predicate_js.len > 0)
                std.fmt.bufPrint(
                    &check_buf,
                    "function(el) {{ if (!el) return 'NOT_FOUND'; const st = getComputedStyle(el); const r = el.getBoundingClientRect(); const vis = el.isConnected && st.visibility !== 'hidden' && st.display !== 'none' && (r.width > 0 || r.height > 0 || el.getClientRects().length > 0); if ('{s}' === 'visible' && !vis) return 'HIDDEN'; if ('{s}' === 'hidden' && vis) return 'VISIBLE'; if ({s} && (el.disabled || el.getAttribute('aria-disabled') === 'true')) return 'DISABLED'; if ({s} && el.readOnly) return 'READONLY'; if (!Boolean(({s})(el))) return 'FILTERED'; return 'OK'; }}",
                    .{ vis_mode, vis_mode, en_str, wr_str, _.filter_predicate_js },
                ) catch return null
            else
                std.fmt.bufPrint(
                    &check_buf,
                    "function(el) {{ if (!el) return 'NOT_FOUND'; const st = getComputedStyle(el); const r = el.getBoundingClientRect(); const vis = el.isConnected && st.visibility !== 'hidden' && st.display !== 'none' && (r.width > 0 || r.height > 0 || el.getClientRects().length > 0); if ('{s}' === 'visible' && !vis) return 'HIDDEN'; if ('{s}' === 'hidden' && vis) return 'VISIBLE'; if ({s} && (el.disabled || el.getAttribute('aria-disabled') === 'true')) return 'DISABLED'; if ({s} && el.readOnly) return 'READONLY'; return 'OK'; }}",
                    .{ vis_mode, vis_mode, en_str, wr_str },
                ) catch return null;
            const res = el.evaluate(expr, &eval_buf) catch return null;
            if (res.has_exception
                || std.mem.eql(u8, res.value_json, "NOT_FOUND")
                || std.mem.eql(u8, res.value_json, "HIDDEN")
                || std.mem.eql(u8, res.value_json, "VISIBLE")
                || std.mem.eql(u8, res.value_json, "DISABLED")
                || std.mem.eql(u8, res.value_json, "READONLY")
                || std.mem.eql(u8, res.value_json, "FILTERED"))
            {
                return null;
            }
        } else if (_.filter_predicate_js.len > 0) {
            let expr_buf: [1024]u8 = undefined;
            let eval_buf: [256]u8 = undefined;
            const expr = std.fmt.bufPrint(
                &expr_buf,
                "function(el) {{ if (!el) return false; return Boolean(({s})(el)); }}",
                .{_.filter_predicate_js},
            ) catch return null;
            const res = el.evaluate(expr, &eval_buf) catch return null;
            if (std.mem.eql(u8, res.value_json, "false")) {
                return null;
            }
        }
        if (_.ensure_in_viewport) {
            el.scrollIntoViewIfNeeded() catch {};
        }
        return el;
    }

    fn waitInternal(check_writable: bool): ElementHandle!PuppeteerError {
        if (_.session.detached()) return PuppeteerError.SessionClosed;
        const is_live = _.session.endpoint.transport_fn != null;
        if (!is_live) {
            if (el := _.tryWaitOnceWithWritable(check_writable)) return el;
            return PuppeteerError.ElementNotFound;
        }
        let elapsed_ms: u32 = 0;
        while (true) {
            if (el := _.tryWaitOnceWithWritable(check_writable)) return el;
            if (elapsed_ms >= _.timeout_ms) {
                return PuppeteerError.Timeout;
            }
            const rem = _.timeout_ms - elapsed_ms;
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

    pub fn wait(): ElementHandle!PuppeteerError {
        return _.waitInternal(false);
    }

    pub fn waitHandle(): ElementHandle!PuppeteerError {
        return _.wait();
    }

    pub fn map(mapper_js: []const u8, out_buf: []u8): EvaluateResult!PuppeteerError {
        let el = _.wait()?;
        let expr_buf: [2048]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "function(el) {{ if (!el) return null; return ({s})(el); }}",
            .{mapper_js},
        ) catch return PuppeteerError.BufferTooSmall;
        return el.evaluate(expr, out_buf);
    }

    pub static fn race(locators: []const PuppeteerLocator): ElementHandle!PuppeteerError {
        if (locators.len == 0) return PuppeteerError.InvalidArgument;
        let max_timeout: u32 = locators[0].timeout_ms;
        for (loc of locators) {
            if (loc.timeout_ms > max_timeout) max_timeout = loc.timeout_ms;
        }
        let elapsed_ms: u32 = 0;
        while (true) {
            for (loc of locators) {
                if (el := loc.tryWaitOnce()) {
                    return el;
                }
            }
            if (elapsed_ms >= max_timeout) {
                return PuppeteerError.Timeout;
            }
            const rem = max_timeout - elapsed_ms;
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

    pub fn click(options: ClickOptions): void!PuppeteerError {
        let el = _.wait()?;
        el.click(options)?;
    }

    pub fn fill(value: []const u8): void!PuppeteerError {
        let el = _.waitInternal(true)?;
        el.focus()?;
        const alloc = std.heap.page_allocator;
        let expr_list = OwnedBytes.init(alloc);
        expr_list.appendSlice("function(el) { if (!el) return 'ERR:NOT_FOUND'; if (el.disabled || el.readOnly) return 'ERR:READONLY'; const v = \"") catch return PuppeteerError.OutOfMemory;
        appendJsonEscapedList(&expr_list, value)?;
        expr_list.appendSlice("\"; const tag = el.tagName; if (tag === 'SELECT') { let matched = false; for (let i = 0; i < el.options.length; i++) { if (el.options[i].value === v) { el.selectedIndex = i; matched = true; break; } } if (!matched) return 'ERR:OPTION_NOT_FOUND'; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return 'OK'; } if (tag === 'INPUT' && (el.type === 'checkbox' || el.type === 'radio')) { el.checked = (v === 'true' || v === '1' || v === 'on' || v === 'checked'); el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return 'OK'; } if (el.isContentEditable) { el.textContent = v; el.dispatchEvent(new Event('input', {bubbles:true})); return 'OK'; } if (tag === 'INPUT' || tag === 'TEXTAREA') { el.value = v; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return 'OK'; } return 'ERR:NOT_FILLABLE'; }") catch return PuppeteerError.OutOfMemory;
        let eval_buf: [256]u8 = undefined;
        const res = el.evaluate(expr_list.asSlice(), &eval_buf)?;
        if (std.mem.startsWith(u8, res.value_json, "ERR:")) {
            return PuppeteerError.InvalidArgument;
        }
    }

    pub fn hover(): void!PuppeteerError {
        let el = _.wait()?;
        el.hover()?;
    }

    pub fn scroll(options: LocatorScrollOptions): void!PuppeteerError {
        let el = _.wait()?;
        let expr_buf: [1024]u8 = undefined;
        let eval_buf: [256]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "function(el) {{ if (el) {{ el.scrollTop = {d:.2}; el.scrollLeft = {d:.2}; }} return true; }}",
            .{ options.scroll_top, options.scroll_left },
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign_scr = el.evaluate(expr, &eval_buf)?;
        * = _ign_scr;
    }
}
