// packages/chromium-bidi/src/cdp_response_decoder.cp
// Typed CDP JSON response & event payload decoders (FrameInfo, TargetInfo, LayoutMetrics,
// ExecutionContextDescription, CookieInfo, and CDP Error mapping to BiDi ErrorCode).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { parseJsonRpcStringField } from "./bidi_tab_transport.cp";
import { ErrorCode, BidiException } from "./protocol_errors.cp";
import { CdpTargetKind, parseCdpTargetKind } from "./cdp_connection.cp";
import { BidiCookie, CookieSameSite } from "./storage_cookies.cp";

/// Decoded CDP `Page.Frame` metadata.
pub struct CdpFrameInfo {
    pub id: string = "";
    pub parentId: string = "";
    pub loaderId: string = "";
    pub name: string = "";
    pub url: string = "about:blank";
    pub securityOrigin: string = "null";
    pub mimeType: string = "text/html";
}

/// Parse CDP `Page.Frame` JSON object into `CdpFrameInfo`.
pub fn parseCdpFrameInfo(json: string): CdpFrameInfo {
    return CdpFrameInfo{
        id: parseJsonRpcStringField(json, "id") ?? "",
        parentId: parseJsonRpcStringField(json, "parentId") ?? "",
        loaderId: parseJsonRpcStringField(json, "loaderId") ?? "",
        name: parseJsonRpcStringField(json, "name") ?? "",
        url: parseJsonRpcStringField(json, "url") ?? "about:blank",
        securityOrigin: parseJsonRpcStringField(json, "securityOrigin") ?? "null",
        mimeType: parseJsonRpcStringField(json, "mimeType") ?? "text/html",
    };
}

/// Decoded CDP `Target.TargetInfo` metadata.
pub struct CdpTargetInfoDecoded {
    pub targetId: string = "";
    pub kind: CdpTargetKind = CdpTargetKind.Page;
    pub title: string = "";
    pub url: string = "about:blank";
    pub browserContextId: string = "default";
    pub openerId: string = "";
}

/// Parse CDP `Target.TargetInfo` JSON object into `CdpTargetInfoDecoded`.
pub fn parseCdpTargetInfo(json: string): CdpTargetInfoDecoded {
    const rawType = parseJsonRpcStringField(json, "type") ?? "page";
    return CdpTargetInfoDecoded{
        targetId: parseJsonRpcStringField(json, "targetId") ?? "",
        kind: parseCdpTargetKind(rawType),
        title: parseJsonRpcStringField(json, "title") ?? "",
        url: parseJsonRpcStringField(json, "url") ?? "about:blank",
        browserContextId: parseJsonRpcStringField(json, "browserContextId") ?? "default",
        openerId: parseJsonRpcStringField(json, "openerId") ?? "",
    };
}

/// Decoded CDP `Runtime.ExecutionContextDescription`.
pub struct CdpExecContextInfo {
    pub id: i64 = 0;
    pub origin: string = "null";
    pub name: string = "";
    pub uniqueId: string = "";
    pub frameId: string = "";
    pub isDefault: bool = true;
}

/// Parse CDP `Runtime.ExecutionContextDescription` JSON snippet.
pub fn parseCdpExecContextInfo(json: string): CdpExecContextInfo {
    let info = CdpExecContextInfo{
        origin: parseJsonRpcStringField(json, "origin") ?? "null",
        name: parseJsonRpcStringField(json, "name") ?? "",
        uniqueId: parseJsonRpcStringField(json, "uniqueId") ?? "",
        frameId: parseJsonRpcStringField(json, "frameId") ?? "",
        isDefault: std.mem.indexOf(u8, json, "\"isDefault\":false") == null,
    };
    if (idPos := std.mem.indexOf(u8, json, "\"id\"")) {
        if (val := parseIntAfterKey(json, idPos + 4)) {
            info.id = val;
        }
    }
    return info;
}

/// Decoded CDP `Network.Cookie` -> BiDi `BidiCookie` converter.
pub fn parseCdpCookieJson(json: string, userContextId: string): BidiCookie {
    const ssStr = parseJsonRpcStringField(json, "sameSite") ?? "None";
    let ss = CookieSameSite.None;
    if (eqIgnoreCase(ssStr, "Strict")) {
        ss = CookieSameSite.Strict;
    } else if (eqIgnoreCase(ssStr, "Lax")) {
        ss = CookieSameSite.Lax;
    }
    return BidiCookie{
        name: parseJsonRpcStringField(json, "name") ?? "",
        value: parseJsonRpcStringField(json, "value") ?? "",
        domain: parseJsonRpcStringField(json, "domain") ?? "",
        path: parseJsonRpcStringField(json, "path") ?? "/",
        httpOnly: std.mem.indexOf(u8, json, "\"httpOnly\":true") != null,
        secure: std.mem.indexOf(u8, json, "\"secure\":true") != null,
        sameSite: ss,
        userContextId: if (userContextId.len > 0) userContextId else "default",
    };
}

/// Decoded CDP `Page.getLayoutMetrics` viewport geometry.
pub struct CdpLayoutMetrics {
    pub pageX: f64 = 0.0;
    pub pageY: f64 = 0.0;
    pub clientWidth: f64 = 0.0;
    pub clientHeight: f64 = 0.0;
    pub scale: f64 = 1.0;
}

/// Map a CDP protocol error code & message to the appropriate W3C WebDriver BiDi `BidiException`.
pub fn mapCdpErrorToBidi(cdpCode: i32, cdpMessage: string): BidiException {
    if (cdpCode == -32601) {
        return BidiException.unknownCommand(cdpMessage);
    }
    if (cdpCode == -32602) {
        return BidiException.invalidArgument(cdpMessage);
    }
    if (std.mem.indexOf(u8, cdpMessage, "No target with given id") != null ||
        std.mem.indexOf(u8, cdpMessage, "Session with given id not found") != null) {
        return BidiException.noSuchFrame(cdpMessage);
    }
    if (std.mem.indexOf(u8, cdpMessage, "Could not find node") != null) {
        return BidiException.noSuchNode(cdpMessage);
    }
    if (std.mem.indexOf(u8, cdpMessage, "No dialog is showing") != null) {
        return BidiException{ errorCode: ErrorCode.NoSuchAlert, message: cdpMessage };
    }
    if (std.mem.indexOf(u8, cdpMessage, "Invalid InterceptionId") != null) {
        return BidiException.noSuchRequest(cdpMessage);
    }
    if (std.mem.indexOf(u8, cdpMessage, "Failed to find browser context") != null) {
        return BidiException.noSuchUserContext(cdpMessage);
    }
    return BidiException{ errorCode: ErrorCode.UnknownError, message: cdpMessage };
}

fn parseIntAfterKey(json: string, startPos: usize): i64? {
    let i = startPos;
    while (i < json.len && json[i] != ':') i += 1;
    if (i >= json.len) return null;
    i += 1;
    while (i < json.len && (json[i] == ' ' || json[i] == '\t')) i += 1;
    const s = i;
    if (i < json.len && json[i] == '-') i += 1;
    while (i < json.len && json[i] >= '0' && json[i] <= '9') i += 1;
    if (i == s) return null;
    return std.fmt.parseInt(i64, json[s..i], 10) catch null;
}
