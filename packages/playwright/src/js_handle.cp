// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/javascript.ts & _ref/playwright/packages/playwright-core/src/server/dom.ts | Synced: 2026-12-01
// ============================================================================
// packages/playwright/src/js_handle.cp — Playwright JSHandle & ElementHandle
// Wraps CDP RemoteObject (`objectId` / primitive values) with jsonValue,
// getProperty, getProperties, asElement, evaluate, evaluateHandle & dispose,
// plus full ElementHandle DOM operations over Runtime.callFunctionOn.
// ============================================================================

const std = @import("std");
import { writeFileSync } from "cap:fs";
import {
    CdpEndpoint,
    CdpConnectionState,
    CdpFrameScanner,
} from "cap:cdp";
import { PlaywrightError } from "./network";
import { ElementBox, ActionabilityOptions } from "./actionability";

pub struct ScreenshotClip {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,
    pub scale: f64 = 1.0,
}

pub struct ScreenshotOptions {
    pub format: []const u8 = "png",
    pub quality: u8 = 80,
    pub full_page: bool = false,
    pub clip: ScreenshotClip? = null,
    pub path: []const u8 = "",
}

pub fn saveBase64ScreenshotFile(path: []const u8, b64_data: []const u8): void!PlaywrightError {
    if (path.len == 0 || b64_data.len == 0) return;
    const alloc = std.heap.page_allocator;
    const dec_len = std.base64.standard.Decoder.calcSizeForSlice(b64_data) catch return PlaywrightError.ProtocolError;
    const raw = alloc.alloc(u8, dec_len) catch return PlaywrightError.OutOfMemory;
    defer alloc.free(raw);
    std.base64.standard.Decoder.decode(raw, b64_data) catch return PlaywrightError.ProtocolError;
    * = writeFileSync(path, raw);
}

fn unescapeJsonString(alloc: std.mem.Allocator, raw: []const u8): ([]u8)!PlaywrightError {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == '\\' && i + 1 < raw.len) {
            i += 1;
            const c = raw[i];
            if (c == 'n') {
                out.append(alloc, '\n') catch return PlaywrightError.OutOfMemory;
            } else if (c == 'r') {
                out.append(alloc, '\r') catch return PlaywrightError.OutOfMemory;
            } else if (c == 't') {
                out.append(alloc, '\t') catch return PlaywrightError.OutOfMemory;
            } else if (c == '"' || c == '\\' || c == '/') {
                out.append(alloc, c) catch return PlaywrightError.OutOfMemory;
            } else if (c == 'b') {
                out.append(alloc, 0x08) catch return PlaywrightError.OutOfMemory;
            } else if (c == 'f') {
                out.append(alloc, 0x0c) catch return PlaywrightError.OutOfMemory;
            } else if (c == 'u' && i + 4 < raw.len) {
                const hex_slice = raw[i + 1 .. i + 5];
                const cp = std.fmt.parseInt(u21, hex_slice, 16) catch 0;
                if (cp < 0x80) {
                    out.append(alloc, cp as u8) catch return PlaywrightError.OutOfMemory;
                } else {
                    let utf8_buf: [4]u8 = undefined;
                    const ulen = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
                    if (ulen > 0) {
                        out.appendSlice(alloc, utf8_buf[0..ulen]) catch return PlaywrightError.OutOfMemory;
                    }
                }
                i += 4;
            } else {
                out.append(alloc, c) catch return PlaywrightError.OutOfMemory;
            }
        } else {
            out.append(alloc, raw[i]) catch return PlaywrightError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
}

fn appendJsonEsc(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void!PlaywrightError {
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
            const hex = "0123456789abcdef";
            out.appendSlice(alloc, "\\u00") catch return PlaywrightError.OutOfMemory;
            out.append(alloc, hex[(b >> 4) & 0x0f]) catch return PlaywrightError.OutOfMemory;
            out.append(alloc, hex[b & 0x0f]) catch return PlaywrightError.OutOfMemory;
        } else {
            out.append(alloc, b) catch return PlaywrightError.OutOfMemory;
        }
    }
}

fn sendCdpDyn(
    endpoint: *CdpEndpoint,
    session_id: []const u8,
    method: []const u8,
    params_json: []const u8,
): ([]const u8)!PlaywrightError {
    if (endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
    const alloc = std.heap.page_allocator;
    const fbuf = alloc.alloc(u8, params_json.len + method.len + session_id.len + 256) catch return PlaywrightError.OutOfMemory;
    defer alloc.free(fbuf);
    const cmd_id = endpoint.sendCommand(session_id, method, params_json, fbuf) catch |e| {
        return switch (e) {
            error.NotConnected => PlaywrightError.NotConnected,
            error.ConnectionClosed => PlaywrightError.ConnectionClosed,
            error.SessionClosed => PlaywrightError.PageClosed,
            error.BufferTooSmall => PlaywrightError.BufferTooSmall,
            else => PlaywrightError.ProtocolError,
        };
    };
    if (resp := endpoint.takeResponse(cmd_id)) {
        if (resp.is_error) return PlaywrightError.ProtocolError;
        return resp.result_json;
    }
    return "{}";
}

pub struct JSPropertyEntry {
    pub name: []const u8 = "",
    pub value: JSHandle = .{},
}

pub struct JSHandle {
    pub endpoint: *CdpEndpoint = undefined,
    pub session_id: []const u8 = "",
    pub disposed: bool = false,

    object_id_buf: [256]u8 = undefined,
    object_id_len: usize = 0,
    remote_type_buf: [32]u8 = undefined,
    remote_type_len: usize = 0,
    remote_subtype_buf: [32]u8 = undefined,
    remote_subtype_len: usize = 0,
    primitive_json_buf: [1024]u8 = undefined,
    primitive_json_len: usize = 0,

    pub fn objectId(): []const u8 {
        return _.object_id_buf[0.._.object_id_len];
    }

    pub fn remoteType(): []const u8 {
        return _.remote_type_buf[0.._.remote_type_len];
    }

    pub fn remoteSubtype(): []const u8 {
        return _.remote_subtype_buf[0.._.remote_subtype_len];
    }

    pub fn primitiveJson(): []const u8 {
        return _.primitive_json_buf[0.._.primitive_json_len];
    }

    static fn setBuf(dst: []u8, len_out: *usize, src: []const u8) {
        const n = if (src.len <= dst.len) src.len else dst.len;
        if (n > 0) @memcpy(dst[0..n], src[0..n]);
        len_out.* = n;
    }

    pub static fn fromRemoteObjectJson(
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        remote_obj_json: []const u8,
    ): JSHandle {
        let h = JSHandle{
            endpoint: endpoint,
            session_id: session_id,
            disposed: false,
        };
        if (oid := CdpFrameScanner.extractTopLevelField(remote_obj_json, "objectId", true)) {
            JSHandle.setBuf(&h.object_id_buf, &h.object_id_len, oid);
        }
        if (rt := CdpFrameScanner.extractTopLevelField(remote_obj_json, "type", true)) {
            JSHandle.setBuf(&h.remote_type_buf, &h.remote_type_len, rt);
        } else {
            JSHandle.setBuf(&h.remote_type_buf, &h.remote_type_len, "undefined");
        }
        if (st := CdpFrameScanner.extractTopLevelField(remote_obj_json, "subtype", true)) {
            JSHandle.setBuf(&h.remote_subtype_buf, &h.remote_subtype_len, st);
        }
        if (raw_val := CdpFrameScanner.extractTopLevelField(remote_obj_json, "value", false)) {
            JSHandle.setBuf(&h.primitive_json_buf, &h.primitive_json_len, raw_val);
        } else if (unser := CdpFrameScanner.extractTopLevelField(remote_obj_json, "unserializableValue", true)) {
            JSHandle.setBuf(&h.primitive_json_buf, &h.primitive_json_len, unser);
        } else if (std.mem.eql(u8, h.remoteSubtype(), "null")) {
            JSHandle.setBuf(&h.primitive_json_buf, &h.primitive_json_len, "null");
        } else if (std.mem.eql(u8, h.remoteType(), "undefined")) {
            JSHandle.setBuf(&h.primitive_json_buf, &h.primitive_json_len, "undefined");
        }
        return h;
    }

    pub fn asElement(): ElementHandle? {
        if (_.disposed) return null;
        if (_.object_id_len > 0 && std.mem.eql(u8, _.remoteSubtype(), "node")) {
            return ElementHandle{ handle: _ };
        }
        return null;
    }

    pub fn jsonValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;
        if (_.object_id_len == 0) {
            return alloc.dupe(u8, _.primitiveJson()) catch return PlaywrightError.OutOfMemory;
        }

        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);
        pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &pbuf, _.objectId())?;
        pbuf.appendSlice(alloc, "\",\"functionDeclaration\":\"function() { return this; }\",\"returnByValue\":true,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;

        const res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.callFunctionOn", pbuf.items)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return alloc.dupe(u8, raw_val) catch return PlaywrightError.OutOfMemory;
            }
            if (st := CdpFrameScanner.extractTopLevelField(result_obj, "subtype", true)) {
                if (std.mem.eql(u8, st, "null")) {
                    return alloc.dupe(u8, "null") catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return alloc.dupe(u8, "undefined") catch return PlaywrightError.OutOfMemory;
    }

    pub fn getProperty(property_name: []const u8): JSHandle!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;
        if (_.object_id_len == 0) {
            return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, "{\"type\":\"undefined\"}");
        }
        const alloc = std.heap.page_allocator;
        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);
        pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &pbuf, _.objectId())?;
        pbuf.appendSlice(alloc, "\",\"functionDeclaration\":\"function(name) { return this[name]; }\",\"arguments\":[{\"value\":\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &pbuf, property_name)?;
        pbuf.appendSlice(alloc, "\"}],\"returnByValue\":false,\"awaitPromise\":false}") catch return PlaywrightError.OutOfMemory;

        const res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.callFunctionOn", pbuf.items)?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
        }
        return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, "{\"type\":\"undefined\"}");
    }

    pub fn getProperties(alloc: std.mem.Allocator): ([]JSPropertyEntry)!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;
        let out: std.ArrayList(JSPropertyEntry) = .empty;
        errdefer out.deinit(alloc);
        if (_.object_id_len == 0) {
            return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
        }

        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);
        pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &pbuf, _.objectId())?;
        pbuf.appendSlice(alloc, "\",\"ownProperties\":true}") catch return PlaywrightError.OutOfMemory;

        const res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.getProperties", pbuf.items)?;
        if (arr := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (arr.len >= 2 && arr[0] == '[') {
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
                    const prop_obj = arr[obj_start..i];
                    const is_enum = CdpFrameScanner.extractTopLevelField(prop_obj, "enumerable", false) orelse "true";
                    if (std.mem.eql(u8, is_enum, "false")) continue;
                    const pname = CdpFrameScanner.extractTopLevelField(prop_obj, "name", true) orelse continue;
                    const pval_json = CdpFrameScanner.extractTopLevelField(prop_obj, "value", false) orelse continue;
                    const name_copy = alloc.dupe(u8, pname) catch return PlaywrightError.OutOfMemory;
                    out.append(alloc, JSPropertyEntry{
                        name: name_copy,
                        value: JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, pval_json),
                    }) catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluate(alloc: std.mem.Allocator, fn_expr: []const u8): ([]u8)!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;

        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);

        let res: []const u8 = "";
        if (_.object_id_len == 0) {
            const prim_expr = if (_.primitive_json_len > 0) _.primitiveJson() else "undefined";
            let expr_buf: std.ArrayList(u8) = .empty;
            defer expr_buf.deinit(alloc);
            expr_buf.appendSlice(alloc, "(() => { const __arg = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, prim_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, "); const __fn = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, fn_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn(__arg) : __fn; })()") catch return PlaywrightError.OutOfMemory;

            pbuf.appendSlice(alloc, "{\"expression\":\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, expr_buf.items)?;
            pbuf.appendSlice(alloc, "\",\"returnByValue\":true,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.evaluate", pbuf.items)?;
        } else {
            pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, _.objectId())?;
            pbuf.appendSlice(alloc, "\",\"functionDeclaration\":\"function(arg) { const __fn = (") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, fn_expr)?;
            pbuf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn.call(this, arg) : __fn; }\",\"arguments\":[{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, _.objectId())?;
            pbuf.appendSlice(alloc, "\"}],\"returnByValue\":true,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.callFunctionOn", pbuf.items)?;
        }

        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unescapeJsonString(alloc, val);
            }
            if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return alloc.dupe(u8, raw_val) catch return PlaywrightError.OutOfMemory;
            }
            if (unser := CdpFrameScanner.extractTopLevelField(result_obj, "unserializableValue", true)) {
                return alloc.dupe(u8, unser) catch return PlaywrightError.OutOfMemory;
            }
            if (st := CdpFrameScanner.extractTopLevelField(result_obj, "subtype", true)) {
                if (std.mem.eql(u8, st, "null")) {
                    return alloc.dupe(u8, "null") catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluateHandle(fn_expr: []const u8): JSHandle!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;
        const alloc = std.heap.page_allocator;
        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);

        let res: []const u8 = "";
        if (_.object_id_len == 0) {
            const prim_expr = if (_.primitive_json_len > 0) _.primitiveJson() else "undefined";
            let expr_buf: std.ArrayList(u8) = .empty;
            defer expr_buf.deinit(alloc);
            expr_buf.appendSlice(alloc, "(() => { const __arg = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, prim_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, "); const __fn = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, fn_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn(__arg) : __fn; })()") catch return PlaywrightError.OutOfMemory;

            pbuf.appendSlice(alloc, "{\"expression\":\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, expr_buf.items)?;
            pbuf.appendSlice(alloc, "\",\"returnByValue\":false,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.evaluate", pbuf.items)?;
        } else {
            pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, _.objectId())?;
            pbuf.appendSlice(alloc, "\",\"functionDeclaration\":\"function(arg) { const __fn = (") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, fn_expr)?;
            pbuf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn.call(this, arg) : __fn; }\",\"arguments\":[{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, _.objectId())?;
            pbuf.appendSlice(alloc, "\"}],\"returnByValue\":false,\"awaitPromise\":true}") catch return PlaywrightError.OutOfMemory;
            res = sendCdpDyn(_.endpoint, _.session_id, "Runtime.callFunctionOn", pbuf.items)?;
        }

        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
        }
        return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, "{\"type\":\"undefined\"}");
    }

    pub fn dispose(*_): void!PlaywrightError {
        if (_.disposed) return;
        _.disposed = true;
        if (_.object_id_len == 0 || _.endpoint.state != CdpConnectionState.Connected) return;
        const alloc = std.heap.page_allocator;
        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);
        pbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &pbuf, _.objectId())?;
        pbuf.appendSlice(alloc, "\"}") catch return PlaywrightError.OutOfMemory;
        const _r = sendCdpDyn(_.endpoint, _.session_id, "Runtime.releaseObject", pbuf.items) catch "";
        * = _r;
    }
}

pub struct ElementHandle {
    pub handle: JSHandle = .{},

    pub fn asHandle(): JSHandle {
        return _.handle;
    }

    pub fn dispose(*_): void!PlaywrightError {
        return _.handle.dispose();
    }

    pub fn jsonValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.jsonValue(alloc);
    }

    pub fn evaluate(alloc: std.mem.Allocator, fn_expr: []const u8): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, fn_expr);
    }

    pub fn evaluateHandle(fn_expr: []const u8): JSHandle!PlaywrightError {
        return _.handle.evaluateHandle(fn_expr);
    }

    pub fn textContent(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => el.textContent || ''");
    }

    pub fn innerText(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => el.innerText || ''");
    }

    pub fn innerHTML(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => el.innerHTML || ''");
    }

    pub fn getAttribute(alloc: std.mem.Allocator, name: []const u8): (([]u8)?)!PlaywrightError {
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => el.getAttribute(\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &js_buf, name)?;
        js_buf.appendSlice(alloc, "\")") catch return PlaywrightError.OutOfMemory;
        const val = _.handle.evaluate(alloc, js_buf.items)?;
        if (std.mem.eql(u8, val, "null") || val.len == 0) {
            alloc.free(val);
            return null;
        }
        return val;
    }

    pub fn isVisible(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (!el || !el.isConnected) return false; const st = getComputedStyle(el); if (st.visibility === 'hidden' || st.display === 'none') return false; const r = el.getBoundingClientRect(); if (r.width > 0 && r.height > 0) return true; const rects = el.getClientRects(); for (let i = 0; i < rects.length; i++) { if (rects[i].width > 0 && rects[i].height > 0) return true; } return false; }")?;
        defer alloc.free(res);
        return std.mem.eql(u8, res, "true");
    }

    pub fn isEnabled(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => Boolean(el && !el.disabled)")?;
        defer alloc.free(res);
        return std.mem.eql(u8, res, "true");
    }

    pub fn isChecked(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => Boolean(el && el.checked)")?;
        defer alloc.free(res);
        return std.mem.eql(u8, res, "true");
    }

    pub fn click(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { el.click(); return true; }")?;
        alloc.free(res);
    }

    pub fn hover(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { el.dispatchEvent(new MouseEvent('mouseover', {bubbles:true})); el.dispatchEvent(new MouseEvent('mousemove', {bubbles:true})); return true; }")?;
        alloc.free(res);
    }

    pub fn fill(value: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => { el.value = \"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &js_buf, value)?;
        js_buf.appendSlice(alloc, "\"; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return true; }") catch return PlaywrightError.OutOfMemory;
        const res = _.handle.evaluate(alloc, js_buf.items)?;
        alloc.free(res);
    }

    pub fn isHidden(): bool!PlaywrightError {
        const v = _.isVisible()?;
        return !v;
    }

    pub fn isDisabled(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => Boolean(el && el.disabled)")?;
        defer alloc.free(res);
        return std.mem.eql(u8, res, "true");
    }

    pub fn isEditable(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => Boolean(el && !el.disabled && !el.readOnly && (el.isContentEditable || el.tagName === 'INPUT' || el.tagName === 'TEXTAREA' || el.tagName === 'SELECT'))")?;
        defer alloc.free(res);
        return std.mem.eql(u8, res, "true");
    }

    pub fn inputValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => el.value || ''");
    }

    pub fn focus(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (typeof el.focus === 'function') el.focus(); return true; }")?;
        alloc.free(res);
    }

    pub fn dblclick(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { el.dispatchEvent(new MouseEvent('dblclick', {bubbles:true})); return true; }")?;
        alloc.free(res);
    }

    pub fn clickWithOptions(opts: ActionabilityOptions): void!PlaywrightError {
        if (!opts.force) {
            const alloc = std.heap.page_allocator;
            const check_js = "async el => {"
                ++ "if (!el || !el.isConnected) return 'DETACHED';"
                ++ "const st = getComputedStyle(el);"
                ++ "if (st.visibility === 'hidden' || st.display === 'none') return 'HIDDEN';"
                ++ "const r1 = el.getBoundingClientRect();"
                ++ "if (r1.width <= 0 || r1.height <= 0) return 'HIDDEN';"
                ++ "if (el.disabled || el.getAttribute('aria-disabled') === 'true') return 'DISABLED';"
                ++ "if (typeof el.scrollIntoView === 'function') el.scrollIntoView({ block: 'center', inline: 'center', behavior: 'instant' });"
                ++ "await new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)));"
                ++ "if (!el.isConnected) return 'DETACHED';"
                ++ "const r2 = el.getBoundingClientRect();"
                ++ "if (Math.abs(r2.x - r1.x) > 0.5 || Math.abs(r2.y - r1.y) > 0.5 || Math.abs(r2.width - r1.width) > 0.5 || Math.abs(r2.height - r1.height) > 0.5) return 'UNSTABLE';"
                ++ "const cx = r2.left + r2.width / 2; const cy = r2.top + r2.height / 2;"
                ++ "const hit = document.elementFromPoint(cx, cy);"
                ++ "if (!hit || (hit !== el && !el.contains(hit))) return 'OBSTRUCTED';"
                ++ "return 'OK';"
                ++ "}";
            let elapsed_ms: u32 = 0;
            while (true) {
                const res = _.handle.evaluate(alloc, check_js)?;
                const ok = std.mem.eql(u8, res, "OK");
                alloc.free(res);
                if (ok) break;
                if (elapsed_ms >= opts.timeout_ms) {
                    return PlaywrightError.Timeout;
                }
                const rem = opts.timeout_ms - elapsed_ms;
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
        if (!opts.trial) {
            _.click()?;
        }
    }

    pub fn check(): void!PlaywrightError {
        return _.setChecked(true);
    }

    pub fn uncheck(): void!PlaywrightError {
        return _.setChecked(false);
    }

    pub fn setChecked(checked: bool): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const expr: []const u8 = if (checked)
            "el => { if (!el.checked) { el.checked = true; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); } return true; }"
        else
            "el => { if (el.checked) { el.checked = false; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); } return true; }";
        const res = _.handle.evaluate(alloc, expr)?;
        alloc.free(res);
    }

    pub fn selectOption(value: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => { el.value = \"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &js_buf, value)?;
        js_buf.appendSlice(alloc, "\"; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return true; }") catch return PlaywrightError.OutOfMemory;
        const res = _.handle.evaluate(alloc, js_buf.items)?;
        alloc.free(res);
    }

    pub fn boundingBox(): (ElementBox?)!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (!el || !el.isConnected) return ''; const st = getComputedStyle(el); if (st.display === 'none') return ''; const r = el.getBoundingClientRect(); if (r.width === 0 && r.height === 0 && el.getClientRects().length === 0) return ''; return r.x + ',' + r.y + ',' + r.width + ',' + r.height; }")?;
        defer alloc.free(res);
        if (res.len == 0) return null;
        let parts: [4]f64 = .{ 0.0, 0.0, 0.0, 0.0 };
        let idx: usize = 0;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= res.len && idx < 4) : (i += 1) {
            if (i == res.len || res[i] == ',') {
                parts[idx] = std.fmt.parseFloat(f64, res[start..i]) catch 0.0;
                idx += 1;
                start = i + 1;
            }
        }
        if (idx < 4) return null;
        return ElementBox{
            x: parts[0],
            y: parts[1],
            width: parts[2],
            height: parts[3],
        };
    }

    static fn appendScopedQueryBody(alloc: std.mem.Allocator, out: *std.ArrayList(u8), selector: []const u8, all: bool): void!PlaywrightError {
        const is_xpath = std.mem.startsWith(u8, selector, "xpath=")
            || std.mem.startsWith(u8, selector, "//")
            || std.mem.startsWith(u8, selector, "..");
        if (is_xpath) {
            const xp = if (std.mem.startsWith(u8, selector, "xpath=")) selector[6..] else selector;
            if (all) {
                out.appendSlice(alloc, "{ const __snap = document.evaluate(\"") catch return PlaywrightError.OutOfMemory;
                appendJsonEsc(alloc, out, xp)?;
                out.appendSlice(alloc, "\", el, null, XPathResult.ORDERED_NODE_SNAPSHOT_TYPE, null); const __out = []; for (let __i = 0; __i < __snap.snapshotLength; __i++) { const __n = __snap.snapshotItem(__i); if (__n && __n.nodeType === 1) __out.push(__n); } return __out; }") catch return PlaywrightError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "{ const __snap = document.evaluate(\"") catch return PlaywrightError.OutOfMemory;
                appendJsonEsc(alloc, out, xp)?;
                out.appendSlice(alloc, "\", el, null, XPathResult.ORDERED_NODE_SNAPSHOT_TYPE, null); for (let __i = 0; __i < __snap.snapshotLength; __i++) { const __n = __snap.snapshotItem(__i); if (__n && __n.nodeType === 1) return __n; } return null; }") catch return PlaywrightError.OutOfMemory;
            }
            return;
        }
        const css_sel = if (std.mem.startsWith(u8, selector, "css=")) selector[4..] else selector;
        if (all) {
            out.appendSlice(alloc, "Array.from(el.querySelectorAll(\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, out, css_sel)?;
            out.appendSlice(alloc, "\"))") catch return PlaywrightError.OutOfMemory;
        } else {
            out.appendSlice(alloc, "el.querySelector(\"") catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, out, css_sel)?;
            out.appendSlice(alloc, "\")") catch return PlaywrightError.OutOfMemory;
        }
    }

    pub fn querySelector(selector: []const u8): (ElementHandle?)!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => ") catch return PlaywrightError.OutOfMemory;
        ElementHandle.appendScopedQueryBody(alloc, &js_buf, selector, false)?;
        const h = _.handle.evaluateHandle(js_buf.items)?;
        return h.asElement();
    }

    pub fn querySelectorAll(alloc: std.mem.Allocator, selector: []const u8): ([]ElementHandle)!PlaywrightError {
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => ") catch return PlaywrightError.OutOfMemory;
        ElementHandle.appendScopedQueryBody(alloc, &js_buf, selector, true)?;
        const arr_h = _.handle.evaluateHandle(js_buf.items)?;
        const props = arr_h.getProperties(alloc)?;
        defer {
            for (p of props) {
                alloc.free(p.name);
            }
            alloc.free(props);
        }
        let out: std.ArrayList(ElementHandle) = .empty;
        errdefer out.deinit(alloc);
        for (p of props) {
            if (child := p.value.asElement()) {
                out.append(alloc, child) catch return PlaywrightError.OutOfMemory;
            }
        }
        return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
    }

    pub fn evalOnSelector(alloc: std.mem.Allocator, selector: []const u8, expression: []const u8): ([]u8)!PlaywrightError {
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => { const __t = (el => ") catch return PlaywrightError.OutOfMemory;
        ElementHandle.appendScopedQueryBody(alloc, &js_buf, selector, false)?;
        js_buf.appendSlice(alloc, ")(el); if (!__t) throw new Error('Element not found'); const __fn = (") catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(alloc, expression) catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn(__t) : __fn; }") catch return PlaywrightError.OutOfMemory;
        return _.handle.evaluate(alloc, js_buf.items);
    }

    pub fn evalOnSelectorAll(alloc: std.mem.Allocator, selector: []const u8, expression: []const u8): ([]u8)!PlaywrightError {
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => { const __ts = (el => ") catch return PlaywrightError.OutOfMemory;
        ElementHandle.appendScopedQueryBody(alloc, &js_buf, selector, true)?;
        js_buf.appendSlice(alloc, ")(el); const __fn = (") catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(alloc, expression) catch return PlaywrightError.OutOfMemory;
        js_buf.appendSlice(alloc, "); return typeof __fn === 'function' ? __fn(__ts) : __fn; }") catch return PlaywrightError.OutOfMemory;
        return _.handle.evaluate(alloc, js_buf.items);
    }

    pub fn screenshot(opts: ScreenshotOptions): ([]const u8)!PlaywrightError {
        if (_.handle.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const alloc = std.heap.page_allocator;
        const _sc = _.handle.evaluate(alloc, "el => { if (typeof el.scrollIntoView === 'function') el.scrollIntoView({ block: 'center', inline: 'center', behavior: 'instant' }); return true; }") catch "";
        if (_sc.len > 0) alloc.free(_sc);

        let clip_val = ScreenshotClip{};
        let has_clip = false;
        if (c := opts.clip) {
            clip_val = c;
            has_clip = true;
        } else if (bbox := _.boundingBox() catch null) {
            if (bbox.width <= 0.0 || bbox.height <= 0.0) return PlaywrightError.ProtocolError;
            clip_val = ScreenshotClip{
                x: bbox.x,
                y: bbox.y,
                width: bbox.width,
                height: bbox.height,
                scale: 1.0,
            };
            has_clip = true;
        } else {
            return PlaywrightError.ProtocolError;
        }

        const fmt = if (opts.format.len > 0) opts.format else "png";
        let pbuf: [512]u8 = undefined;
        let pos: usize = 0;
        const head = std.fmt.bufPrint(&pbuf, "{{\"format\":\"{s}\",\"fromSurface\":true", .{fmt}) catch return PlaywrightError.BufferTooSmall;
        pos += head.len;
        if (std.mem.eql(u8, fmt, "jpeg") || std.mem.eql(u8, fmt, "webp")) {
            const q = std.fmt.bufPrint(pbuf[pos..], ",\"quality\":{d}", .{opts.quality}) catch return PlaywrightError.BufferTooSmall;
            pos += q.len;
        }
        if (has_clip) {
            const sc = if (clip_val.scale > 0.0) clip_val.scale else 1.0;
            const cp = std.fmt.bufPrint(
                pbuf[pos..],
                ",\"clip\":{{\"x\":{d:.2},\"y\":{d:.2},\"width\":{d:.2},\"height\":{d:.2},\"scale\":{d:.2}}}",
                .{ clip_val.x, clip_val.y, clip_val.width, clip_val.height, sc },
            ) catch return PlaywrightError.BufferTooSmall;
            pos += cp.len;
        }
        if (pos >= pbuf.len) return PlaywrightError.BufferTooSmall;
        pbuf[pos] = '}';
        pos += 1;

        const res = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "Page.captureScreenshot", pbuf[0..pos])?;
        if (b64 := CdpFrameScanner.extractTopLevelField(res, "data", true)) {
            if (opts.path.len > 0) {
                saveBase64ScreenshotFile(opts.path, b64)?;
            }
            return b64;
        }
        return res;
    }

    pub fn scrollIntoViewIfNeeded(): void!PlaywrightError {
        return _.scrollIntoViewIfNeededWithTimeout(30000);
    }

    pub fn scrollIntoViewIfNeededWithTimeout(timeout_ms: u32): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            const res = _.handle.evaluate(
                alloc,
                "el => { if (!el || !el.isConnected) return 'DETACHED'; const st = getComputedStyle(el); if (st.display === 'none') return 'HIDDEN'; el.scrollIntoView({ block: 'center', inline: 'center', behavior: 'instant' }); return 'OK'; }",
            )?;
            const is_ok = std.mem.eql(u8, res, "OK");
            const is_det = std.mem.eql(u8, res, "DETACHED");
            alloc.free(res);
            if (is_ok) return;
            if (is_det) return PlaywrightError.TargetNotFound;
            if (elapsed >= timeout_ms) return PlaywrightError.Timeout;
            const rem = timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            const ts: std.os.linux.timespec = .{
                sec: (step / 1000) as isize,
                nsec: ((step % 1000) as isize) * 1_000_000,
            };
            const r = std.os.linux.nanosleep(&ts, null);
            * = r;
            elapsed += step;
        }
    }

    pub fn selectText(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(
            alloc,
            "el => { if (!el || !el.isConnected) return 'DETACHED'; if (el.tagName === 'INPUT' || el.tagName === 'TEXTAREA') { el.focus(); el.select(); return 'OK'; } const range = document.createRange(); range.selectNodeContents(el); const sel = window.getSelection(); if (sel) { sel.removeAllRanges(); sel.addRange(range); } return 'OK'; }",
        )?;
        const is_det = std.mem.eql(u8, res, "DETACHED");
        alloc.free(res);
        if (is_det) return PlaywrightError.TargetNotFound;
    }

    pub fn waitForElementState(state: []const u8): void!PlaywrightError {
        return _.waitForElementStateWithTimeout(state, 30000);
    }

    pub fn waitForElementStateWithTimeout(state: []const u8, timeout_ms: u32): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const check_js: []const u8 = if (std.mem.eql(u8, state, "visible"))
            "el => { if (!el || !el.isConnected) return 'DETACHED'; const st = getComputedStyle(el); if (st.visibility === 'hidden' || st.display === 'none') return 'NO'; const r = el.getBoundingClientRect(); if (r.width > 0 && r.height > 0) return 'OK'; const rects = el.getClientRects(); for (let i = 0; i < rects.length; i++) { if (rects[i].width > 0 && rects[i].height > 0) return 'OK'; } return 'NO'; }"
        else if (std.mem.eql(u8, state, "hidden"))
            "el => { if (!el || !el.isConnected) return 'OK'; const st = getComputedStyle(el); if (st.visibility === 'hidden' || st.display === 'none') return 'OK'; const r = el.getBoundingClientRect(); if (r.width <= 0 || r.height <= 0) return 'OK'; return 'NO'; }"
        else if (std.mem.eql(u8, state, "enabled"))
            "el => { if (!el || !el.isConnected) return 'DETACHED'; return (!el.disabled && el.getAttribute('aria-disabled') !== 'true') ? 'OK' : 'NO'; }"
        else if (std.mem.eql(u8, state, "disabled"))
            "el => { if (!el || !el.isConnected) return 'DETACHED'; return (el.disabled || el.getAttribute('aria-disabled') === 'true') ? 'OK' : 'NO'; }"
        else if (std.mem.eql(u8, state, "editable"))
            "el => { if (!el || !el.isConnected) return 'DETACHED'; return (!el.disabled && !el.readOnly && (el.isContentEditable || el.tagName === 'INPUT' || el.tagName === 'TEXTAREA' || el.tagName === 'SELECT')) ? 'OK' : 'NO'; }"
        else if (std.mem.eql(u8, state, "stable"))
            "async el => { if (!el || !el.isConnected) return 'DETACHED'; const r1 = el.getBoundingClientRect(); await new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r))); if (!el.isConnected) return 'DETACHED'; const r2 = el.getBoundingClientRect(); return (Math.abs(r2.x - r1.x) <= 0.5 && Math.abs(r2.y - r1.y) <= 0.5 && Math.abs(r2.width - r1.width) <= 0.5 && Math.abs(r2.height - r1.height) <= 0.5) ? 'OK' : 'NO'; }"
        else
            return PlaywrightError.ProtocolError;

        let elapsed: u32 = 0;
        while (true) {
            const res = _.handle.evaluate(alloc, check_js)?;
            const is_ok = std.mem.eql(u8, res, "OK");
            const is_det = std.mem.eql(u8, res, "DETACHED");
            alloc.free(res);
            if (is_ok) return;
            if (is_det) return PlaywrightError.TargetNotFound;
            if (elapsed >= timeout_ms) return PlaywrightError.Timeout;
            const rem = timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            const ts: std.os.linux.timespec = .{
                sec: (step / 1000) as isize,
                nsec: ((step % 1000) as isize) * 1_000_000,
            };
            const r = std.os.linux.nanosleep(&ts, null);
            * = r;
            elapsed += step;
        }
    }
}
