const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { WebSocketHandshake } from "cap:ws";

pub const MAX_HEADERS: usize = 32;
pub const MAX_PROTOCOLS: usize = 16;

pub struct HeaderEntry {
    name: string = "",
    value: string = "",
    active: bool = false,
}

pub struct Headers {
    entries: [MAX_HEADERS]HeaderEntry = [HeaderEntry {}; MAX_HEADERS],
    len: usize = 0,
}

pub fn createHeaders(): Headers {
    return Headers {};
}

pub fn headersGet(h: *const Headers, name: string): string? {
    let i: usize = 0;
    while (i < h.len) : (i += 1) {
        if (h.entries[i].active && eqIgnoreCase(h.entries[i].name, name)) {
            return h.entries[i].value;
        }
    }
    return null;
}

pub fn headersHas(h: *const Headers, name: string): bool {
    return headersGet(h, name) != null;
}

pub fn headersSet(h: *Headers, name: string, value: string): bool {
    let i: usize = 0;
    while (i < h.len) : (i += 1) {
        if (h.entries[i].active && eqIgnoreCase(h.entries[i].name, name)) {
            h.entries[i].value = value;
            return true;
        }
    }
    if (h.len >= MAX_HEADERS) return false;
    h.entries[h.len] = HeaderEntry { name: name, value: value, active: true };
    h.len += 1;
    return true;
}

pub fn headersDelete(h: *Headers, name: string): bool {
    let i: usize = 0;
    while (i < h.len) : (i += 1) {
        if (h.entries[i].active && eqIgnoreCase(h.entries[i].name, name)) {
            h.entries[i].active = false;
            return true;
        }
    }
    return false;
}

pub fn headersCount(h: *const Headers): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < h.len) : (i += 1) {
        if (h.entries[i].active) count += 1;
    }
    return count;
}

pub fn mergeHeaders(base: Headers, extra: Headers): Headers {
    let out = Headers { entries: base.entries, len: base.len };
    let i: usize = 0;
    while (i < extra.len) : (i += 1) {
        if (extra.entries[i].active) {
            * = headersSet(&out, extra.entries[i].name, extra.entries[i].value);
        }
    }
    return out;
}

pub struct StubRequest {
    url: string = "/",
    method: string = "GET",
    headers: Headers = Headers {},
    remoteAddress: string = "127.0.0.1",
    isSecure: bool = false,
}

pub fn createStubRequest(url: string, method: string, headers: Headers, remoteAddress: string): StubRequest {
    const secure = std.mem.startsWith(u8, url, "https://") || std.mem.startsWith(u8, url, "wss://");
    return StubRequest {
        url: url,
        method: if (method.len == 0) "GET" else method,
        headers: headers,
        remoteAddress: if (remoteAddress.len == 0) "127.0.0.1" else remoteAddress,
        isSecure: secure,
    };
}

pub fn snapshotRequest(req: *const StubRequest): StubRequest {
    return StubRequest {
        url: req.url,
        method: req.method,
        headers: req.headers,
        remoteAddress: req.remoteAddress,
        isSecure: req.isSecure,
    };
}

pub fn requestPathname(req: *const StubRequest): string {
    let s = req.url;
    if (schemeEnd := std.mem.indexOf(u8, s, "://")) {
        const rest = s[schemeEnd + 3 ..];
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            s = rest[slash..];
        } else {
            return "/";
        }
    }
    if (q := std.mem.indexOfScalar(u8, s, '?')) {
        return s[0..q];
    }
    return s;
}

pub fn requestQuery(req: *const StubRequest): string {
    if (q := std.mem.indexOfScalar(u8, req.url, '?')) {
        return req.url[q + 1 ..];
    }
    return "";
}

pub struct ProtocolList {
    items: [MAX_PROTOCOLS]string = [""; MAX_PROTOCOLS],
    len: usize = 0,
}

pub fn trimSpaces(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t')) { start += 1; }
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) { end -= 1; }
    return s[start..end];
}

pub fn splitProtocolHeader(header: string): ProtocolList {
    let list = ProtocolList {};
    if (header.len == 0) return list;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= header.len) : (i += 1) {
        if (i == header.len || header[i] == ',') {
            const token = trimSpaces(header[start..i]);
            if (token.len > 0 && list.len < MAX_PROTOCOLS) {
                list.items[list.len] = token;
                list.len += 1;
            }
            start = i + 1;
        }
    }
    return list;
}

pub fn normalizeProtocols(raw: ProtocolList): ProtocolList {
    let out = ProtocolList {};
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const item = trimSpaces(raw.items[i]);
        if (item.len == 0) continue;
        let dup = false;
        let j: usize = 0;
        while (j < out.len) : (j += 1) {
            if (std.mem.eql(u8, out.items[j], item)) { dup = true; break; }
        }
        if (!dup && out.len < MAX_PROTOCOLS) {
            out.items[out.len] = item;
            out.len += 1;
        }
    }
    return out;
}

pub fn isWebSocketUpgradeRequest(req: *const StubRequest): bool {
    const upg = headersGet(&req.headers, "upgrade") orelse return false;
    if (!eqIgnoreCase(upg, "websocket")) return false;
    const key = headersGet(&req.headers, "sec-websocket-key") orelse return false;
    if (key.len == 0) return false;
    return true;
}

pub fn computeUpgradeAcceptKey(clientKey: string, outBuf: *[28]u8): bool {
    if (clientKey.len == 0) return false;
    const res = WebSocketHandshake.computeAcceptKey(clientKey, outBuf[0..]) catch return false;
    return res.len == 28;
}
