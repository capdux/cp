// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/javascript.ts & _ref/playwright/packages/playwright-core/src/server/dom.ts | Synced: 2026-12-01
// ============================================================================
// packages/playwright/src/js_handle.cp — Playwright JSHandle & ElementHandle
// Wraps CDP RemoteObject (`objectId` / primitive values) with jsonValue,
// getProperty, getProperties, asElement, evaluate, evaluateHandle & dispose,
// plus full ElementHandle DOM operations over Runtime.callFunctionOn.
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";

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
    const raw = unsafe { alloc.alloc(u8, dec_len) } catch return PlaywrightError.OutOfMemory;
    defer { unsafe { alloc.free(raw); } }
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
    const fbuf = unsafe { alloc.alloc(u8, params_json.len + method.len + session_id.len + 256) } catch return PlaywrightError.OutOfMemory;
    defer { unsafe { alloc.free(fbuf); } }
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

    pub fn toString(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        if (_.object_id_len > 0) {
            const sub = _.remoteSubtype();
            const label = if (sub.len > 0) sub else _.remoteType();
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(alloc);
            out.appendSlice(alloc, "JSHandle@") catch return PlaywrightError.OutOfMemory;
            out.appendSlice(alloc, if (label.len > 0) label else "object") catch return PlaywrightError.OutOfMemory;
            return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
        }
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        const prim = _.primitiveJson();
        if (prim.len >= 2 && prim[0] == '"' && prim[prim.len - 1] == '"') {
            const unesc = unescapeJsonString(alloc, prim[1 .. prim.len - 1])?;
            defer { unsafe { alloc.free(unesc); } }
            out.appendSlice(alloc, unesc) catch return PlaywrightError.OutOfMemory;
        } else if (prim.len > 0) {
            out.appendSlice(alloc, prim) catch return PlaywrightError.OutOfMemory;
        } else {
            const rt = _.remoteType();
            out.appendSlice(alloc, if (rt.len > 0) rt else "undefined") catch return PlaywrightError.OutOfMemory;
        }
        return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
    }

    pub fn jsonValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;
        if (_.object_id_len == 0) {
            return unsafe { alloc.dupe(u8, _.primitiveJson()) } catch return PlaywrightError.OutOfMemory;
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
                return unsafe { alloc.dupe(u8, raw_val) } catch return PlaywrightError.OutOfMemory;
            }
            if (st := CdpFrameScanner.extractTopLevelField(result_obj, "subtype", true)) {
                if (std.mem.eql(u8, st, "null")) {
                    return unsafe { alloc.dupe(u8, "null") } catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return unsafe { alloc.dupe(u8, "undefined") } catch return PlaywrightError.OutOfMemory;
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
        return _.getPropertiesWithOptions(alloc, false);
    }

    pub fn getPropertiesWithOptions(alloc: std.mem.Allocator, own_properties: bool): ([]JSPropertyEntry)!PlaywrightError {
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
        if (own_properties) {
            pbuf.appendSlice(alloc, "\",\"ownProperties\":true}") catch return PlaywrightError.OutOfMemory;
        } else {
            pbuf.appendSlice(alloc, "\",\"ownProperties\":false}") catch return PlaywrightError.OutOfMemory;
        }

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
                    if (std.mem.eql(u8, pname, "__proto__")) continue;
                    const pval_json = CdpFrameScanner.extractTopLevelField(prop_obj, "value", false) orelse continue;
                    let dup = false;
                    for (existing of out.items) {
                        if (std.mem.eql(u8, existing.name, pname)) {
                            dup = true;
                            break;
                        }
                    }
                    if (dup) continue;
                    const name_copy = unsafe { alloc.dupe(u8, pname) } catch return PlaywrightError.OutOfMemory;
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
            let expr_buf = OwnedBytes.init(alloc);
            expr_buf.appendSlice("(() => { const __arg = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(prim_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice("); const __fn = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(fn_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice("); return typeof __fn === 'function' ? __fn(__arg) : __fn; })()") catch return PlaywrightError.OutOfMemory;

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

    pub fn evaluateHandle(fn_expr: []const u8): JSHandle!PlaywrightError {
        if (_.disposed) return PlaywrightError.ProtocolError;
        const alloc = std.heap.page_allocator;
        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);

        let res: []const u8 = "";
        if (_.object_id_len == 0) {
            const prim_expr = if (_.primitive_json_len > 0) _.primitiveJson() else "undefined";
            let expr_buf = OwnedBytes.init(alloc);
            expr_buf.appendSlice("(() => { const __arg = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(prim_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice("); const __fn = (") catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice(fn_expr) catch return PlaywrightError.OutOfMemory;
            expr_buf.appendSlice("); return typeof __fn === 'function' ? __fn(__arg) : __fn; })()") catch return PlaywrightError.OutOfMemory;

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

    pub fn toString(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        if (_.handle.disposed || _.handle.object_id_len == 0 || _.handle.endpoint.transport_fn == null || _.handle.endpoint.total_received == 0) {
            return _.handle.toString(alloc);
        }
        const preview = _.handle.evaluate(
            alloc,
            "el => { if (!el) return 'JSHandle@node'; if (el.nodeType === 1) { const tag = (el.nodeName || '').toLowerCase(); const voids = {area:1,base:1,br:1,col:1,command:1,embed:1,hr:1,img:1,input:1,keygen:1,link:1,meta:1,param:1,source:1,track:1,wbr:1}; let attrs = ''; if (el.attributes) { for (let i = 0; i < el.attributes.length; i++) { const a = el.attributes[i]; let v = a.value || ''; if (v.length > 50) v = v.slice(0, 49) + '\\u2026'; attrs += ' ' + a.name + '=\"' + v + '\"'; } } if (!el.childNodes || el.childNodes.length === 0) { return 'JSHandle@<' + tag + attrs + (voids[tag] ? '/>' : '></' + tag + '>'); } if (el.childNodes.length === 1 && el.childNodes[0].nodeType === 3) { let t = el.childNodes[0].nodeValue || ''; if (t.length > 50) t = t.slice(0, 49) + '\\u2026'; return 'JSHandle@<' + tag + attrs + '>' + t + '</' + tag + '>'; } return 'JSHandle@<' + tag + attrs + '>\\u2026</' + tag + '>'; } if (el.nodeType === 3) return 'JSHandle@#text'; if (el.nodeType === 9) return 'JSHandle@#document'; return 'JSHandle@' + (el.nodeName || 'node'); }",
        ) catch {
            return _.handle.toString(alloc);
        };
        if (preview.len == 0) {
            unsafe { alloc.free(preview); }
            return _.handle.toString(alloc);
        }
        return preview;
    }

    pub fn textContent(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => el.textContent || ''");
    }

    pub fn innerText(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => { if (!el) throw new Error('Element not found'); if (typeof el.innerText !== 'string') throw new Error('Node is not an HTMLElement'); return el.innerText; }");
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
            unsafe { alloc.free(val); }
            return null;
        }
        return val;
    }

    pub fn isVisible(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (!el || !el.isConnected) return false; const st = getComputedStyle(el); if (st.visibility === 'hidden' || st.display === 'none') return false; const r = el.getBoundingClientRect(); if (r.width > 0 && r.height > 0) return true; const rects = el.getClientRects(); for (let i = 0; i < rects.length; i++) { if (rects[i].width > 0 && rects[i].height > 0) return true; } return false; }")?;
        defer { unsafe { alloc.free(res); } }
        return std.mem.eql(u8, res, "true");
    }

    pub fn isEnabled(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (el && el.nodeType === 1 && el.tagName === 'LABEL') { const fid = el.getAttribute('for'); const rt = el.getRootNode ? el.getRootNode() : document; el = el.control || (fid && rt && rt.getElementById ? rt.getElementById(fid) : (fid ? document.getElementById(fid) : null)) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; if (el.disabled) return false; if (el.tagName === 'OPTION' && el.parentElement && el.parentElement.tagName === 'OPTGROUP' && el.parentElement.disabled) return false; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return false; } } const er = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); const et = (el.tagName || '').toUpperCase(); const canAriaDis = er ? /^(application|button|composite|gridcell|group|input|link|menuitem|scrollbar|separator|tab|checkbox|columnheader|combobox|grid|listbox|menu|menubar|menuitemcheckbox|menuitemradio|option|radio|radiogroup|row|rowheader|searchbox|select|slider|spinbutton|switch|tablist|textbox|toolbar|tree|treegrid|treeitem)$/.test(er) : (et === 'BUTTON' || et === 'INPUT' || et === 'SELECT' || et === 'TEXTAREA' || et === 'OPTION' || et === 'OPTGROUP' || et === 'FIELDSET' || (et === 'A' && el.hasAttribute && el.hasAttribute('href'))); if (canAriaDis) { for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { const ad = p.getAttribute && p.getAttribute('aria-disabled'); if (ad === 'true') return false; } } return true; }")?;
        defer { unsafe { alloc.free(res); } }
        return std.mem.eql(u8, res, "true");
    }

    pub fn isChecked(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(
            alloc,
            "el => { if (el && el.nodeType === 1 && el.tagName === 'LABEL') { const fid = el.getAttribute('for'); const rt = el.getRootNode ? el.getRootNode() : document; el = el.control || (fid && rt && rt.getElementById ? rt.getElementById(fid) : (fid ? document.getElementById(fid) : null)) || el.querySelector('input,select,textarea,button') || el; } if (!el || el.nodeType !== 1) return '__ERR__'; const tag = (el.tagName || '').toUpperCase(); const tp = (el.type || '').toLowerCase(); if (tag === 'INPUT' && (tp === 'checkbox' || tp === 'radio')) return el.checked ? 'true' : 'false'; if (tag === 'OPTION') return el.selected ? 'true' : 'false'; const aria = el.getAttribute && el.getAttribute('aria-checked'); if (aria === 'true' || aria === 'false' || aria === 'mixed') return aria === 'true' ? 'true' : 'false'; const role = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); if (role === 'checkbox' || role === 'radio' || role === 'switch' || role === 'menuitemcheckbox' || role === 'menuitemradio' || role === 'option' || role === 'treeitem') return aria === 'true' ? 'true' : 'false'; return '__ERR__'; }",
        )?;
        defer { unsafe { alloc.free(res); } }
        if (std.mem.eql(u8, res, "__ERR__")) return PlaywrightError.ProtocolError;
        return std.mem.eql(u8, res, "true");
    }

    pub fn click(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(
            alloc,
            "el => { if (!el) return '__NOT_EL__'; if (!el.isConnected) return '__DETACHED__'; if (el.nodeType === 1) { el.click(); return 'OK'; } if (el.nodeType === 3) { const rg = document.createRange(); rg.selectNodeContents(el); const r = rg.getBoundingClientRect(); if (r.width > 0 || r.height > 0) return 'PT:' + (r.left + r.width / 2) + ',' + (r.top + r.height / 2); if (el.parentElement && typeof el.parentElement.click === 'function') { el.parentElement.click(); return 'OK'; } return '__NOT_EL__'; } return '__NOT_EL__'; }",
        )?;
        defer { unsafe { alloc.free(res); } }
        if (std.mem.eql(u8, res, "__DETACHED__")) return PlaywrightError.TargetNotFound;
        if (std.mem.eql(u8, res, "__NOT_EL__")) return PlaywrightError.ProtocolError;
        if (std.mem.startsWith(u8, res, "PT:")) {
            const coords = res[3..];
            if (comma := std.mem.indexOfScalar(u8, coords, ',')) {
                const cx = std.fmt.parseFloat(f64, coords[0..comma]) catch return PlaywrightError.ProtocolError;
                const cy = std.fmt.parseFloat(f64, coords[comma + 1 ..]) catch return PlaywrightError.ProtocolError;
                let pbuf: [256]u8 = undefined;
                const mv = std.fmt.bufPrint(&pbuf, "{{\"type\":\"mouseMoved\",\"x\":{d:.2},\"y\":{d:.2}}}", .{ cx, cy }) catch return PlaywrightError.BufferTooSmall;
                * = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "Input.dispatchMouseEvent", mv)?;
                const dn = std.fmt.bufPrint(&pbuf, "{{\"type\":\"mousePressed\",\"x\":{d:.2},\"y\":{d:.2},\"button\":\"left\",\"clickCount\":1}}", .{ cx, cy }) catch return PlaywrightError.BufferTooSmall;
                * = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "Input.dispatchMouseEvent", dn)?;
                const up = std.fmt.bufPrint(&pbuf, "{{\"type\":\"mouseReleased\",\"x\":{d:.2},\"y\":{d:.2},\"button\":\"left\",\"clickCount\":1}}", .{ cx, cy }) catch return PlaywrightError.BufferTooSmall;
                * = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "Input.dispatchMouseEvent", up)?;
            }
        }
    }

    pub fn hover(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(
            alloc,
            "el => { if (!el || el.nodeType !== 1) return '__NOT_EL__'; if (!el.isConnected) return '__DETACHED__'; if (typeof el.scrollIntoView === 'function') el.scrollIntoView({ block: 'center', inline: 'center', behavior: 'instant' }); const r = el.getBoundingClientRect(); if (r.width <= 0 && r.height <= 0) return '__ZERO__'; return (r.left + r.width / 2) + ',' + (r.top + r.height / 2); }",
        )?;
        defer { unsafe { alloc.free(res); } }
        if (std.mem.eql(u8, res, "__DETACHED__")) return PlaywrightError.TargetNotFound;
        if (std.mem.eql(u8, res, "__NOT_EL__") || std.mem.eql(u8, res, "__ZERO__")) return PlaywrightError.ProtocolError;
        if (comma := std.mem.indexOfScalar(u8, res, ',')) {
            const cx = std.fmt.parseFloat(f64, res[0..comma]) catch return PlaywrightError.ProtocolError;
            const cy = std.fmt.parseFloat(f64, res[comma + 1 ..]) catch return PlaywrightError.ProtocolError;
            let pbuf: [192]u8 = undefined;
            const params = std.fmt.bufPrint(
                &pbuf,
                "{{\"type\":\"mouseMoved\",\"x\":{d:.2},\"y\":{d:.2}}}",
                .{ cx, cy },
            ) catch return PlaywrightError.BufferTooSmall;
            const _r = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "Input.dispatchMouseEvent", params)?;
            * = _r;
            return;
        }
        return PlaywrightError.ProtocolError;
    }

    pub fn setInputFiles(files: []const []const u8): void!PlaywrightError {
        if (_.handle.disposed || _.handle.object_id_len == 0) return PlaywrightError.ProtocolError;
        const alloc = std.heap.page_allocator;
        let dbuf: std.ArrayList(u8) = .empty;
        defer dbuf.deinit(alloc);
        dbuf.appendSlice(alloc, "{\"objectId\":\"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &dbuf, _.handle.objectId())?;
        dbuf.appendSlice(alloc, "\"}") catch return PlaywrightError.OutOfMemory;

        const desc_res = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "DOM.describeNode", dbuf.items)?;
        const node_obj = CdpFrameScanner.extractTopLevelField(desc_res, "node", false) orelse return PlaywrightError.ProtocolError;
        const bid_str = CdpFrameScanner.extractTopLevelField(node_obj, "backendNodeId", false) orelse return PlaywrightError.ProtocolError;
        const backend_node_id = CdpFrameScanner.parseFastI64(bid_str) orelse return PlaywrightError.ProtocolError;

        let pbuf: std.ArrayList(u8) = .empty;
        defer pbuf.deinit(alloc);
        let hdr_buf: [96]u8 = undefined;
        const hdr = std.fmt.bufPrint(&hdr_buf, "{{\"backendNodeId\":{d},\"files\":[", .{backend_node_id}) catch return PlaywrightError.BufferTooSmall;
        pbuf.appendSlice(alloc, hdr) catch return PlaywrightError.OutOfMemory;
        let idx: usize = 0;
        while (idx < files.len) : (idx += 1) {
            if (idx > 0) pbuf.append(alloc, ',') catch return PlaywrightError.OutOfMemory;
            pbuf.append(alloc, '"') catch return PlaywrightError.OutOfMemory;
            appendJsonEsc(alloc, &pbuf, files[idx])?;
            pbuf.append(alloc, '"') catch return PlaywrightError.OutOfMemory;
        }
        pbuf.appendSlice(alloc, "]}") catch return PlaywrightError.OutOfMemory;

        const _r = sendCdpDyn(_.handle.endpoint, _.handle.session_id, "DOM.setFileInputFiles", pbuf.items)?;
        * = _r;
    }

    pub fn fill(value: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => { el.value = \"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &js_buf, value)?;
        js_buf.appendSlice(alloc, "\"; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return true; }") catch return PlaywrightError.OutOfMemory;
        const res = _.handle.evaluate(alloc, js_buf.items)?;
        unsafe { alloc.free(res); }
    }

    pub fn isHidden(): bool!PlaywrightError {
        const v = _.isVisible()?;
        return !v;
    }

    pub fn isDisabled(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (el && el.nodeType === 1 && el.tagName === 'LABEL') { const fid = el.getAttribute('for'); const rt = el.getRootNode ? el.getRootNode() : document; el = el.control || (fid && rt && rt.getElementById ? rt.getElementById(fid) : (fid ? document.getElementById(fid) : null)) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; if (el.disabled) return true; if (el.tagName === 'OPTION' && el.parentElement && el.parentElement.tagName === 'OPTGROUP' && el.parentElement.disabled) return true; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return true; } } const er = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); const et = (el.tagName || '').toUpperCase(); const canAriaDis = er ? /^(application|button|composite|gridcell|group|input|link|menuitem|scrollbar|separator|tab|checkbox|columnheader|combobox|grid|listbox|menu|menubar|menuitemcheckbox|menuitemradio|option|radio|radiogroup|row|rowheader|searchbox|select|slider|spinbutton|switch|tablist|textbox|toolbar|tree|treegrid|treeitem)$/.test(er) : (et === 'BUTTON' || et === 'INPUT' || et === 'SELECT' || et === 'TEXTAREA' || et === 'OPTION' || et === 'OPTGROUP' || et === 'FIELDSET' || (et === 'A' && el.hasAttribute && el.hasAttribute('href'))); if (canAriaDis) { for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { const ad = p.getAttribute && p.getAttribute('aria-disabled'); if (ad === 'true') return true; } } return false; }")?;
        defer { unsafe { alloc.free(res); } }
        return std.mem.eql(u8, res, "true");
    }

    pub fn isEditable(): bool!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (el && el.nodeType === 1 && el.tagName === 'LABEL') { const fid = el.getAttribute('for'); const rt = el.getRootNode ? el.getRootNode() : document; el = el.control || (fid && rt && rt.getElementById ? rt.getElementById(fid) : (fid ? document.getElementById(fid) : null)) || el.querySelector('input,select,textarea') || el; } if (!el || el.disabled || el.readOnly) return false; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return false; } } for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { const ad = p.getAttribute && p.getAttribute('aria-disabled'); if (ad === 'true') return false; } return Boolean(el.isContentEditable || el.tagName === 'INPUT' || el.tagName === 'TEXTAREA' || el.tagName === 'SELECT'); }")?;
        defer { unsafe { alloc.free(res); } }
        return std.mem.eql(u8, res, "true");
    }

    pub fn inputValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.handle.evaluate(alloc, "el => { if (el && el.nodeType === 1 && el.tagName === 'LABEL') { const fid = el.getAttribute('for'); const rt = el.getRootNode ? el.getRootNode() : document; el = el.control || (fid && rt && rt.getElementById ? rt.getElementById(fid) : (fid ? document.getElementById(fid) : null)) || el.querySelector('input,select,textarea') || el; } return el ? (el.value || '') : ''; }");
    }

    pub fn focus(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (typeof el.focus === 'function') el.focus(); return true; }")?;
        unsafe { alloc.free(res); }
    }

    pub fn dblclick(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { el.dispatchEvent(new MouseEvent('dblclick', {bubbles:true})); return true; }")?;
        unsafe { alloc.free(res); }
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
                unsafe { alloc.free(res); }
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
        unsafe { alloc.free(res); }
    }

    pub fn selectOption(value: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "el => { el.value = \"") catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, &js_buf, value)?;
        js_buf.appendSlice(alloc, "\"; el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return true; }") catch return PlaywrightError.OutOfMemory;
        const res = _.handle.evaluate(alloc, js_buf.items)?;
        unsafe { alloc.free(res); }
    }

    pub fn boundingBox(): (ElementBox?)!PlaywrightError {
        const alloc = std.heap.page_allocator;
        const res = _.handle.evaluate(alloc, "el => { if (!el || !el.isConnected) return ''; const st = getComputedStyle(el); if (st.display === 'none') return ''; const r = el.getBoundingClientRect(); if (r.width === 0 && r.height === 0 && el.getClientRects().length === 0) return ''; return r.x + ',' + r.y + ',' + r.width + ',' + r.height; }")?;
        defer { unsafe { alloc.free(res); } }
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
        out.appendSlice(
            alloc,
            "{ const __pierce = (r, q) => { const res = [], st = [r]; while (st.length) { const c = st.shift(); if (!c) continue; if (c.shadowRoot) st.push(c.shadowRoot); try { if (c.querySelectorAll) for (const x of c.querySelectorAll(q)) if (!res.includes(x)) res.push(x); } catch (_) {} const ds = c.querySelectorAll ? c.querySelectorAll('*') : []; for (const n of ds) if (n.shadowRoot) st.push(n.shadowRoot); } return res; };"
            ++ " const __allEls = (r) => { const res = [], st = [r]; while (st.length) { const c = st.shift(); if (!c) continue; if (c.shadowRoot) st.push(c.shadowRoot); const ds = c.querySelectorAll ? c.querySelectorAll('*') : []; for (const n of ds) { res.push(n); if (n.shadowRoot) st.push(n.shadowRoot); } } return res; };"
            ++ " const __byText = (r, t, ex) => { const lc = t.toLowerCase(); const ms = []; for (const n of __allEls(r)) { if (n.tagName === 'SCRIPT' || n.tagName === 'STYLE') continue; const tx = (n.innerText || n.textContent || '').trim(); if (ex ? (tx === t) : (tx.toLowerCase().includes(lc))) ms.push(n); } return ms.filter(m => !ms.some(o => o !== m && m.contains(o))); };"
            ++ " const __step = (r, s) => { s = s.trim(); if (!s) return [];"
            ++ " if (s === 'internal:control=enter-frame') return (r && r.contentDocument) ? [r.contentDocument] : [];"
            ++ " if (s.startsWith('xpath=') || s.startsWith('//') || s.startsWith('..')) { const xp = s.startsWith('xpath=') ? s.slice(6) : s; const doc = r.ownerDocument || r; const snap = doc.evaluate(xp, r, null, XPathResult.ORDERED_NODE_SNAPSHOT_TYPE, null); const o = []; for (let i = 0; i < snap.snapshotLength; i++) { const n = snap.snapshotItem(i); if (n && n.nodeType === 1) o.push(n); } return o; }"
            ++ " if (s.startsWith('text=') || s.startsWith('internal:text=')) { let raw = s.startsWith('text=') ? s.slice(5) : s.slice(14); let ex = false; if (raw.endsWith('s') && raw.length >= 3 && raw[0] === '\"' && raw[raw.length - 2] === '\"') { ex = true; raw = raw.slice(1, -2); } else if ((raw.startsWith('\"') && raw.endsWith('\"')) || (raw.startsWith(\"'\") && raw.endsWith(\"'\"))) { ex = true; raw = raw.slice(1, -1); } else if (raw.endsWith('i') && raw.length >= 3 && raw[0] === '\"' && raw[raw.length - 2] === '\"') { raw = raw.slice(1, -2); } return __byText(r, raw, ex); }"
            ++ " const css = s.startsWith('css=') ? s.slice(4).trim() : s; return __pierce(r, css); };"
            ++ " const __parts = \"",
        ) catch return PlaywrightError.OutOfMemory;
        appendJsonEsc(alloc, out, selector)?;
        if (all) {
            out.appendSlice(
                alloc,
                "\".split(' >> '); let __cur = [el]; for (const __p of __parts) { const __tr = __p.trim(); if (__tr.startsWith('nth=')) { const __idx = parseInt(__tr.slice(4), 10); const __k = __idx < 0 ? __cur.length + __idx : __idx; __cur = (__k >= 0 && __k < __cur.length) ? [__cur[__k]] : []; continue; } const __nxt = []; for (const __r of __cur) { for (const __x of __step(__r, __tr)) if (!__nxt.includes(__x)) __nxt.push(__x); } __cur = __nxt; } return __cur; }",
            ) catch return PlaywrightError.OutOfMemory;
        } else {
            out.appendSlice(
                alloc,
                "\".split(' >> '); let __cur = [el]; for (const __p of __parts) { const __tr = __p.trim(); if (__tr.startsWith('nth=')) { const __idx = parseInt(__tr.slice(4), 10); const __k = __idx < 0 ? __cur.length + __idx : __idx; __cur = (__k >= 0 && __k < __cur.length) ? [__cur[__k]] : []; continue; } const __nxt = []; for (const __r of __cur) { for (const __x of __step(__r, __tr)) if (!__nxt.includes(__x)) __nxt.push(__x); } __cur = __nxt; } return __cur[0] || null; }",
            ) catch return PlaywrightError.OutOfMemory;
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
                unsafe { alloc.free(p.name); }
            }
            unsafe { alloc.free(props); }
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
        if (_sc.len > 0) unsafe { alloc.free(_sc); }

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
                "el => { if (!el || !el.isConnected) return 'DETACHED'; for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { if (getComputedStyle(p).display === 'none') return 'HIDDEN'; } el.scrollIntoView({ block: 'center', inline: 'center', behavior: 'instant' }); return 'OK'; }",
            )?;
            const is_ok = std.mem.eql(u8, res, "OK");
            const is_det = std.mem.eql(u8, res, "DETACHED");
            unsafe { alloc.free(res); }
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
        unsafe { alloc.free(res); }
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
            unsafe { alloc.free(res); }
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
