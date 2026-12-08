const std = @import("std");
import { Base64Variant, encodeAlloc } from "cap:base64";
import { ValuePool, ValueKind, ObjectFlag, NO_VAL } from "../../seroval/src/index.cp";
import {
    SerovalPluginError,
    TAG_BLOB,
    TAG_FILE,
    TAG_FORM_DATA,
    TAG_IMAGE_DATA,
    TAG_READABLE_STREAM,
    TAG_REQUEST,
    TAG_RESPONSE,
} from "./tags.cp";
import {
    WebBlob,
    WebFile,
    WebFormData,
    WebImageData,
    WebReadableStream,
    WebRequest,
    WebResponse,
} from "./types.cp";
import {
    findObjectProp,
    getStringProp,
    getBoolProp,
    getNumberProp,
    appendQuotedJs,
    encodeHeaders,
    decodeHeaders,
    serializeHeaders,
} from "./web_core.cp";

fn appendUint8ArrayJs(allocator: std.mem.Allocator, out: *std.ArrayList(u8), bytes: []const u8): !void {
    const b64 = try encodeAlloc(allocator, bytes, Base64Variant.Standard);
    defer allocator.free(b64);
    try out.appendSlice(allocator, "Uint8Array.from(atob(");
    try appendQuotedJs(allocator, out, b64);
    try out.appendSlice(allocator, "),c=>c.charCodeAt(0))");
}

// --- BlobPlugin ---

pub fn encodeBlob(allocator: std.mem.Allocator, pool: *ValuePool, value: WebBlob): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, obj, "type", try pool.addString(allocator, value.mime_type));
    try pool.objectSet(allocator, obj, "buffer", try pool.addArrayBuffer(allocator, value.bytes));
    return pool.addCustom(allocator, TAG_BLOB, obj);
}

pub fn decodeBlob(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebBlob {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_BLOB)) return SerovalPluginError.InvalidTag;
    const mime = getStringProp(pool, v.inner_id, "type") ?? "";
    const buf_id = findObjectProp(pool, v.inner_id, "buffer") ?? return SerovalPluginError.MissingField;
    const buf_v = pool.get(buf_id);
    if (buf_v.kind != ValueKind.ArrayBuffer) return SerovalPluginError.InvalidPayload;
    return WebBlob{
        mime_type: try allocator.dupe(u8, mime),
        bytes: try allocator.dupe(u8, buf_v.bytes),
        owned: true,
    };
}

pub fn serializeBlob(allocator: std.mem.Allocator, value: WebBlob): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new Blob([");
    try appendUint8ArrayJs(allocator, &out, value.bytes);
    try out.appendSlice(allocator, "],{type:");
    try appendQuotedJs(allocator, &out, value.mime_type);
    try out.appendSlice(allocator, "})");
    return out.toOwnedSlice(allocator);
}

// --- FilePlugin ---

pub fn encodeFile(allocator: std.mem.Allocator, pool: *ValuePool, value: WebFile): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const opts = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, opts, "type", try pool.addString(allocator, value.mime_type));
    try pool.objectSet(allocator, opts, "lastModified", try pool.addNumber(allocator, @floatFromInt(value.last_modified)));
    try pool.objectSet(allocator, obj, "name", try pool.addString(allocator, value.name));
    try pool.objectSet(allocator, obj, "options", opts);
    try pool.objectSet(allocator, obj, "buffer", try pool.addArrayBuffer(allocator, value.bytes));
    return pool.addCustom(allocator, TAG_FILE, obj);
}

pub fn decodeFile(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebFile {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_FILE)) return SerovalPluginError.InvalidTag;
    const name = getStringProp(pool, v.inner_id, "name") ?? return SerovalPluginError.MissingField;
    const opts_id = findObjectProp(pool, v.inner_id, "options") ?? NO_VAL;
    const mime = getStringProp(pool, opts_id, "type") ?? "";
    const lm = getNumberProp(pool, opts_id, "lastModified") ?? 0.0;
    const buf_id = findObjectProp(pool, v.inner_id, "buffer") ?? return SerovalPluginError.MissingField;
    const buf_v = pool.get(buf_id);
    if (buf_v.kind != ValueKind.ArrayBuffer) return SerovalPluginError.InvalidPayload;
    return WebFile{
        name: try allocator.dupe(u8, name),
        mime_type: try allocator.dupe(u8, mime),
        last_modified: @intFromFloat(lm),
        bytes: try allocator.dupe(u8, buf_v.bytes),
        owned: true,
    };
}

pub fn serializeFile(allocator: std.mem.Allocator, value: WebFile): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new File([");
    try appendUint8ArrayJs(allocator, &out, value.bytes);
    try out.appendSlice(allocator, "],");
    try appendQuotedJs(allocator, &out, value.name);
    try out.appendSlice(allocator, ",{type:");
    try appendQuotedJs(allocator, &out, value.mime_type);
    const lm_str = try std.fmt.allocPrint(allocator, ",lastModified:{d}}})", .{value.last_modified});
    defer allocator.free(lm_str);
    try out.appendSlice(allocator, lm_str);
    return out.toOwnedSlice(allocator);
}

// --- FormDataPlugin ---

pub fn encodeFormData(allocator: std.mem.Allocator, pool: *ValuePool, value: WebFormData): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const arr = try pool.addArray(allocator, ObjectFlag.None);
    for (entry of value.entries.items) {
        const pair = try pool.addArray(allocator, ObjectFlag.None);
        try pool.arrayPush(allocator, pair, try pool.addString(allocator, entry.key));
        if (entry.is_file) {
            try pool.arrayPush(allocator, pair, try encodeFile(allocator, pool, entry.file_value));
        } else {
            try pool.arrayPush(allocator, pair, try pool.addString(allocator, entry.text_value));
        }
        try pool.arrayPush(allocator, arr, pair);
    }
    try pool.objectSet(allocator, obj, "entries", arr);
    return pool.addCustom(allocator, TAG_FORM_DATA, obj);
}

pub fn decodeFormData(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebFormData {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_FORM_DATA)) return SerovalPluginError.InvalidTag;
    const arr_id = findObjectProp(pool, v.inner_id, "entries") ?? return SerovalPluginError.MissingField;
    const arr_v = pool.get(arr_id);
    if (arr_v.kind != ValueKind.Array) return SerovalPluginError.InvalidPayload;
    let out = WebFormData{};
    errdefer out.deinit(allocator);
    for (pair_id of arr_v.items.items) {
        const pair_v = pool.get(pair_id);
        if (pair_v.kind != ValueKind.Array || pair_v.items.items.len < 2) continue;
        const k_v = pool.get(pair_v.items.items[0]);
        if (k_v.kind != ValueKind.String) continue;
        const val_id = pair_v.items.items[1];
        const val_v = pool.get(val_id);
        if (val_v.kind == ValueKind.String) {
            try out.appendText(allocator, k_v.str_val, val_v.str_val);
        } else if (val_v.kind == ValueKind.Custom) {
            let file = try decodeFile(allocator, pool, val_id);
            defer file.deinit(allocator);
            try out.appendFile(allocator, k_v.str_val, file);
        }
    }
    return out;
}

pub fn serializeFormData(allocator: std.mem.Allocator, value: WebFormData): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "((e)=>{const f=new FormData;for(const[k,v]of e)f.append(k,v);return f})([");
    let i: usize = 0;
    while (i < value.entries.items.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ',');
        try out.append(allocator, '[');
        try appendQuotedJs(allocator, &out, value.entries.items[i].key);
        try out.append(allocator, ',');
        if (value.entries.items[i].is_file) {
            const fjs = try serializeFile(allocator, value.entries.items[i].file_value);
            defer allocator.free(fjs);
            try out.appendSlice(allocator, fjs);
        } else {
            try appendQuotedJs(allocator, &out, value.entries.items[i].text_value);
        }
        try out.append(allocator, ']');
    }
    try out.appendSlice(allocator, "])");
    return out.toOwnedSlice(allocator);
}

// --- ImageDataPlugin ---

pub fn encodeImageData(allocator: std.mem.Allocator, pool: *ValuePool, value: WebImageData): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const opts = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, opts, "colorSpace", try pool.addString(allocator, value.color_space));
    try pool.objectSet(allocator, obj, "data", try pool.addArrayBuffer(allocator, value.data));
    try pool.objectSet(allocator, obj, "width", try pool.addNumber(allocator, @floatFromInt(value.width)));
    try pool.objectSet(allocator, obj, "height", try pool.addNumber(allocator, @floatFromInt(value.height)));
    try pool.objectSet(allocator, obj, "options", opts);
    return pool.addCustom(allocator, TAG_IMAGE_DATA, obj);
}

pub fn decodeImageData(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebImageData {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_IMAGE_DATA)) return SerovalPluginError.InvalidTag;
    const data_id = findObjectProp(pool, v.inner_id, "data") ?? return SerovalPluginError.MissingField;
    const data_v = pool.get(data_id);
    if (data_v.kind != ValueKind.ArrayBuffer) return SerovalPluginError.InvalidPayload;
    const w = getNumberProp(pool, v.inner_id, "width") ?? 0.0;
    const h = getNumberProp(pool, v.inner_id, "height") ?? 0.0;
    const opts_id = findObjectProp(pool, v.inner_id, "options") ?? NO_VAL;
    const cs = getStringProp(pool, opts_id, "colorSpace") ?? "srgb";
    return WebImageData{
        width: @intFromFloat(w),
        height: @intFromFloat(h),
        color_space: try allocator.dupe(u8, cs),
        data: try allocator.dupe(u8, data_v.bytes),
        owned: true,
    };
}

pub fn serializeImageData(allocator: std.mem.Allocator, value: WebImageData): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new ImageData(new Uint8ClampedArray(");
    try appendUint8ArrayJs(allocator, &out, value.data);
    const dims = try std.fmt.allocPrint(allocator, "),{d},{d},{{colorSpace:", .{ value.width, value.height });
    defer allocator.free(dims);
    try out.appendSlice(allocator, dims);
    try appendQuotedJs(allocator, &out, value.color_space);
    try out.appendSlice(allocator, "})");
    return out.toOwnedSlice(allocator);
}

// --- ReadableStreamPlugin ---

pub fn encodeReadableStream(allocator: std.mem.Allocator, pool: *ValuePool, value: WebReadableStream): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const chunks = try pool.addArray(allocator, ObjectFlag.None);
    for (c of value.chunks.items) {
        try pool.arrayPush(allocator, chunks, try pool.addArrayBuffer(allocator, c));
    }
    try pool.objectSet(allocator, obj, "chunks", chunks);
    try pool.objectSet(allocator, obj, "closed", try pool.addBool(allocator, value.closed));
    try pool.objectSet(allocator, obj, "errored", try pool.addBool(allocator, value.errored));
    if (value.error_message.len > 0) {
        try pool.objectSet(allocator, obj, "error", try pool.addString(allocator, value.error_message));
    }
    return pool.addCustom(allocator, TAG_READABLE_STREAM, obj);
}

pub fn decodeReadableStream(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebReadableStream {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_READABLE_STREAM)) return SerovalPluginError.InvalidTag;
    const chunks_id = findObjectProp(pool, v.inner_id, "chunks") ?? return SerovalPluginError.MissingField;
    const chunks_v = pool.get(chunks_id);
    if (chunks_v.kind != ValueKind.Array) return SerovalPluginError.InvalidPayload;
    let out = WebReadableStream{
        closed: getBoolProp(pool, v.inner_id, "closed") ?? true,
        errored: getBoolProp(pool, v.inner_id, "errored") ?? false,
        error_message: if (m := getStringProp(pool, v.inner_id, "error")) try allocator.dupe(u8, m) else "",
        owned: true,
    };
    errdefer out.deinit(allocator);
    for (cid of chunks_v.items.items) {
        const cv = pool.get(cid);
        if (cv.kind == ValueKind.ArrayBuffer) try out.pushChunk(allocator, cv.bytes);
    }
    return out;
}

// --- RequestPlugin & ResponsePlugin ---

pub fn encodeRequest(allocator: std.mem.Allocator, pool: *ValuePool, value: WebRequest): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const opts = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, opts, "method", try pool.addString(allocator, value.method));
    try pool.objectSet(allocator, opts, "mode", try pool.addString(allocator, value.mode));
    try pool.objectSet(allocator, opts, "credentials", try pool.addString(allocator, value.credentials));
    try pool.objectSet(allocator, opts, "cache", try pool.addString(allocator, value.cache));
    try pool.objectSet(allocator, opts, "redirect", try pool.addString(allocator, value.redirect));
    try pool.objectSet(allocator, opts, "referrer", try pool.addString(allocator, value.referrer));
    try pool.objectSet(allocator, opts, "referrerPolicy", try pool.addString(allocator, value.referrer_policy));
    try pool.objectSet(allocator, opts, "integrity", try pool.addString(allocator, value.integrity));
    try pool.objectSet(allocator, opts, "keepalive", try pool.addBool(allocator, value.keepalive));
    try pool.objectSet(allocator, opts, "headers", try encodeHeaders(allocator, pool, value.headers));
    if (b := value.body) {
        try pool.objectSet(allocator, opts, "body", try pool.addArrayBuffer(allocator, b));
    }
    try pool.objectSet(allocator, obj, "url", try pool.addString(allocator, value.url));
    try pool.objectSet(allocator, obj, "options", opts);
    return pool.addCustom(allocator, TAG_REQUEST, obj);
}

pub fn decodeRequest(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebRequest {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_REQUEST)) return SerovalPluginError.InvalidTag;
    const url = getStringProp(pool, v.inner_id, "url") ?? return SerovalPluginError.MissingField;
    const opts_id = findObjectProp(pool, v.inner_id, "options") ?? NO_VAL;
    let headers = WebHeaders{};
    if (hid := findObjectProp(pool, opts_id, "headers")) {
        headers = try decodeHeaders(allocator, pool, hid);
    }
    errdefer headers.deinit(allocator);
    let body_opt: ([]const u8)? = null;
    if (bid := findObjectProp(pool, opts_id, "body")) {
        const bv = pool.get(bid);
        if (bv.kind == ValueKind.ArrayBuffer) body_opt = try allocator.dupe(u8, bv.bytes);
    }
    return WebRequest{
        url: try allocator.dupe(u8, url),
        method: try allocator.dupe(u8, getStringProp(pool, opts_id, "method") ?? "GET"),
        mode: try allocator.dupe(u8, getStringProp(pool, opts_id, "mode") ?? "cors"),
        credentials: try allocator.dupe(u8, getStringProp(pool, opts_id, "credentials") ?? "same-origin"),
        cache: try allocator.dupe(u8, getStringProp(pool, opts_id, "cache") ?? "default"),
        redirect: try allocator.dupe(u8, getStringProp(pool, opts_id, "redirect") ?? "follow"),
        referrer: try allocator.dupe(u8, getStringProp(pool, opts_id, "referrer") ?? "about:client"),
        referrer_policy: try allocator.dupe(u8, getStringProp(pool, opts_id, "referrerPolicy") ?? ""),
        integrity: try allocator.dupe(u8, getStringProp(pool, opts_id, "integrity") ?? ""),
        keepalive: getBoolProp(pool, opts_id, "keepalive") ?? false,
        headers: headers,
        body: body_opt,
        owned: true,
    };
}

pub fn serializeRequest(allocator: std.mem.Allocator, value: WebRequest): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new Request(");
    try appendQuotedJs(allocator, &out, value.url);
    try out.appendSlice(allocator, ",{method:");
    try appendQuotedJs(allocator, &out, value.method);
    try out.appendSlice(allocator, ",headers:");
    const hjs = try serializeHeaders(allocator, value.headers);
    defer allocator.free(hjs);
    try out.appendSlice(allocator, hjs);
    if (b := value.body) {
        try out.appendSlice(allocator, ",body:");
        try appendUint8ArrayJs(allocator, &out, b);
    }
    try out.appendSlice(allocator, "})");
    return out.toOwnedSlice(allocator);
}

pub fn encodeResponse(allocator: std.mem.Allocator, pool: *ValuePool, value: WebResponse): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const opts = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, opts, "status", try pool.addNumber(allocator, @floatFromInt(value.status)));
    try pool.objectSet(allocator, opts, "statusText", try pool.addString(allocator, value.status_text));
    try pool.objectSet(allocator, opts, "headers", try encodeHeaders(allocator, pool, value.headers));
    if (b := value.body) {
        try pool.objectSet(allocator, obj, "body", try pool.addArrayBuffer(allocator, b));
    }
    try pool.objectSet(allocator, obj, "options", opts);
    return pool.addCustom(allocator, TAG_RESPONSE, obj);
}

pub fn decodeResponse(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebResponse {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_RESPONSE)) return SerovalPluginError.InvalidTag;
    const opts_id = findObjectProp(pool, v.inner_id, "options") ?? NO_VAL;
    let headers = WebHeaders{};
    if (hid := findObjectProp(pool, opts_id, "headers")) {
        headers = try decodeHeaders(allocator, pool, hid);
    }
    errdefer headers.deinit(allocator);
    let body_opt: ([]const u8)? = null;
    if (bid := findObjectProp(pool, v.inner_id, "body")) {
        const bv = pool.get(bid);
        if (bv.kind == ValueKind.ArrayBuffer) body_opt = try allocator.dupe(u8, bv.bytes);
    }
    return WebResponse{
        status: @intFromFloat(getNumberProp(pool, opts_id, "status") ?? 200.0),
        status_text: try allocator.dupe(u8, getStringProp(pool, opts_id, "statusText") ?? ""),
        headers: headers,
        body: body_opt,
        owned: true,
    };
}

pub fn serializeResponse(allocator: std.mem.Allocator, value: WebResponse): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new Response(");
    if (b := value.body) {
        try appendUint8ArrayJs(allocator, &out, b);
    } else {
        try out.appendSlice(allocator, "null");
    }
    const status_str = try std.fmt.allocPrint(allocator, ",{{status:{d},statusText:", .{value.status});
    defer allocator.free(status_str);
    try out.appendSlice(allocator, status_str);
    try appendQuotedJs(allocator, &out, value.status_text);
    try out.appendSlice(allocator, ",headers:");
    const hjs = try serializeHeaders(allocator, value.headers);
    defer allocator.free(hjs);
    try out.appendSlice(allocator, hjs);
    try out.appendSlice(allocator, "})");
    return out.toOwnedSlice(allocator);
}
