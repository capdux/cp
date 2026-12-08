// Provider HTTP / Wire Utilities (@ai-sdk/provider-utils equivalent)
// Includes URL & Query String codec, RFC 3986 percent-encoding, Multipart/Form-Data builder,
// loadApiKey, loadOptionalSetting, withoutTrailingSlash, and parseJsonEventStream.

import { strEq } from "cap:ascii";
import { AIError, loadApiKeyError, loadSettingError, apiCallError, APICallErrorParams } from "./errors.cp";
import { JSONValue, parseJson } from "./types.cp";
import { HeaderPair, parseSseStream, trimWhitespace, generatePrefixedId } from "./util.cp";
const std = @import("std");

// ============================================================================
// URL & Query String Utilities (withoutTrailingSlash, percent-encode, query builder)
// ============================================================================

pub fn withoutTrailingSlash(url: string): string {
    return std.mem.trimEnd(u8, url, "/");
}

pub fn percentEncodeUriComponent(allocator: std.mem.Allocator, input: string): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    const HEX = "0123456789ABCDEF";
    for (c of input) {
        let unreserved = (c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~';
        if (unreserved) {
            try buf.append(allocator, c);
        } else {
            try buf.append(allocator, '%');
            try buf.append(allocator, HEX[(c >> 4) & 0x0F]);
            try buf.append(allocator, HEX[c & 0x0F]);
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn percentDecodeUriComponent(allocator: std.mem.Allocator, input: string): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            let hi = httpHexVal(input[i + 1]);
            let lo = httpHexVal(input[i + 2]);
            if (hi != null && lo != null) {
                try buf.append(allocator, (hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        } else if (input[i] == '+') {
            try buf.append(allocator, ' ');
            i += 1;
            continue;
        }
        try buf.append(allocator, input[i]);
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

fn httpHexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub struct QueryParam {
    key: string,
    value: string,
}

pub fn buildUrlWithQuery(
    allocator: std.mem.Allocator,
    base_url: string,
    params: []const QueryParam
): !string {
    if (params.len == 0) return try allocator.dupe(u8, base_url);
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    try buf.appendSlice(allocator, base_url);
    let has_q = std.mem.indexOfScalar(u8, base_url, '?') != null;
    let i: usize = 0;
    while (i < params.len) {
        try buf.append(allocator, if (i == 0 && !has_q) '?' else '&');
        let ek = try percentEncodeUriComponent(allocator, params[i].key);
        defer allocator.free(ek);
        let ev = try percentEncodeUriComponent(allocator, params[i].value);
        defer allocator.free(ev);
        try buf.appendSlice(allocator, ek);
        try buf.append(allocator, '=');
        try buf.appendSlice(allocator, ev);
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

// ============================================================================
// Multipart / Form-Data Builder (for Audio Transcription & File Uploads)
// ============================================================================

pub struct MultipartField {
    name: string,
    value: string = "",
    filename: string = "",
    content_type: string = "",
    file_bytes: []const u8 = [],
}

pub struct MultipartPayload {
    boundary: string,
    content_type_header: string,
    body: []const u8,
}

pub fn buildMultipartFormData(
    allocator: std.mem.Allocator,
    fields: []const MultipartField
): !MultipartPayload {
    let boundary = try generatePrefixedId(allocator, "----CPAISDKBoundary", 16);
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    for (f of fields) {
        try buf.appendSlice(allocator, "--");
        try buf.appendSlice(allocator, boundary);
        try buf.appendSlice(allocator, "\r\nContent-Disposition: form-data; name=\"");
        try buf.appendSlice(allocator, f.name);
        try buf.append(allocator, '"');
        if (f.filename.len > 0) {
            try buf.appendSlice(allocator, "; filename=\"");
            try buf.appendSlice(allocator, f.filename);
            try buf.append(allocator, '"');
        }
        try buf.appendSlice(allocator, "\r\n");
        if (f.content_type.len > 0) {
            try buf.appendSlice(allocator, "Content-Type: ");
            try buf.appendSlice(allocator, f.content_type);
            try buf.appendSlice(allocator, "\r\n");
        }
        try buf.appendSlice(allocator, "\r\n");
        if (f.file_bytes.len > 0) {
            try buf.appendSlice(allocator, f.file_bytes);
        } else {
            try buf.appendSlice(allocator, f.value);
        }
        try buf.appendSlice(allocator, "\r\n");
    }

    try buf.appendSlice(allocator, "--");
    try buf.appendSlice(allocator, boundary);
    try buf.appendSlice(allocator, "--\r\n");

    let ct = try std.fmt.allocPrint(allocator, "multipart/form-data; boundary={s}", .{boundary});
    return MultipartPayload{
        boundary: boundary,
        content_type_header: ct,
        body: try buf.toOwnedSlice(allocator),
    };
}

// ============================================================================
// API Key & Setting Resolution (loadApiKey / loadOptionalSetting)
// ============================================================================

pub struct ResolvedSetting {
    value: string = "",
    err_info: AIError? = null,
}

pub fn loadApiKey(
    allocator: std.mem.Allocator,
    explicit_key: string?,
    env_var_name: string,
    description: string
): !ResolvedSetting {
    if (k := explicit_key) {
        if (k.len > 0) return ResolvedSetting{ value: k };
    }
    if (env_val := std.process.getEnvVarOwned(allocator, env_var_name) catch null) {
        if (env_val.len > 0) return ResolvedSetting{ value: env_val };
    }
    let e = try loadApiKeyError(allocator, "apiKey", env_var_name, description);
    return ResolvedSetting{ err_info: e };
}

pub fn loadOptionalSetting(
    allocator: std.mem.Allocator,
    explicit_val: string?,
    env_var_name: string,
    default_val: string
): string {
    if (v := explicit_val) {
        if (v.len > 0) return v;
    }
    if (env_val := std.process.getEnvVarOwned(allocator, env_var_name) catch null) {
        if (env_val.len > 0) return env_val;
    }
    return default_val;
}

// ============================================================================
// parseJsonEventStream (re-exported from @ai-sdk/provider-utils in ai/src/index.ts)
// ============================================================================

pub struct JsonEventStreamItem {
    success: bool = false,
    value: JSONValue = JSONValue.nil(),
    raw_data: string = "",
    event_name: string = "",
}

pub fn parseJsonEventStream(
    allocator: std.mem.Allocator,
    sse_raw: string
): ![]JsonEventStreamItem {
    let events = try parseSseStream(allocator, sse_raw);
    defer allocator.free(events);

    let out = std.ArrayListUnmanaged(JsonEventStreamItem).empty;
    errdefer out.deinit(allocator);

    for (ev of events) {
        let data = trimWhitespace(ev.data);
        if (data.len == 0 || strEq(data, "[DONE]")) continue;
        if (parsed := parseJson(allocator, data) catch null) {
            try out.append(allocator, JsonEventStreamItem{
                success: true,
                value: parsed,
                raw_data: data,
                event_name: ev.event,
            });
        } else {
            try out.append(allocator, JsonEventStreamItem{
                success: false,
                raw_data: data,
                event_name: ev.event,
            });
        }
    }
    return try out.toOwnedSlice(allocator);
}
