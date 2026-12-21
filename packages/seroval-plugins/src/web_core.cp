const std = @import("std");
import {
    ValuePool,
    ValueKind,
    SerovalConstant,
    ObjectFlag,
    NO_VAL,
    escapeJsString,
} from "../../seroval/src/index.cp";
import {
    SerovalPluginError,
    TAG_URL,
    TAG_URL_SEARCH_PARAMS,
    TAG_HEADERS,
    TAG_DOM_EXCEPTION,
    TAG_EVENT,
    TAG_CUSTOM_EVENT,
    TAG_ABORT_SIGNAL,
} from "./tags.cp";
import {
    WebURL,
    WebURLSearchParams,
    WebHeaders,
    WebDOMException,
    WebEvent,
    WebCustomEvent,
    WebAbortSignal,
} from "./types.cp";

pub fn findObjectProp(pool: *const ValuePool, obj_id: usize, key: []const u8): usize? {
    if (obj_id == NO_VAL) return null;
    const v = pool.get(obj_id);
    if (v.kind != ValueKind.Object) return null;
    for (prop of v.props.items) {
        if (std.mem.eql(u8, prop.key, key)) return prop.value_id;
    }
    return null;
}

pub fn getStringProp(pool: *const ValuePool, obj_id: usize, key: []const u8): ([]const u8)? {
    const pid = findObjectProp(pool, obj_id, key) ?? return null;
    const v = pool.get(pid);
    if (v.kind != ValueKind.String) return null;
    return v.str_val;
}

pub fn getBoolProp(pool: *const ValuePool, obj_id: usize, key: []const u8): bool? {
    const pid = findObjectProp(pool, obj_id, key) ?? return null;
    const v = pool.get(pid);
    if (v.kind != ValueKind.Constant) return null;
    if (v.constant == SerovalConstant.True) return true;
    if (v.constant == SerovalConstant.False) return false;
    return null;
}

pub fn getNumberProp(pool: *const ValuePool, obj_id: usize, key: []const u8): f64? {
    const pid = findObjectProp(pool, obj_id, key) ?? return null;
    const v = pool.get(pid);
    if (v.kind != ValueKind.Number) return null;
    return v.num_val;
}

pub fn appendQuotedJs(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    const escaped = try escapeJsString(allocator, s);
    defer { unsafe { allocator.free(escaped); } }
    try out.append(allocator, '"');
    try out.appendSlice(allocator, escaped);
    try out.append(allocator, '"');
}

// --- URLPlugin ---

pub fn encodeURL(allocator: std.mem.Allocator, pool: *ValuePool, value: WebURL): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const href_id = try pool.addString(allocator, value.href);
    try pool.objectSet(allocator, obj, "value", href_id);
    return pool.addCustom(allocator, TAG_URL, obj);
}

pub fn decodeURL(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebURL {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_URL)) return SerovalPluginError.InvalidTag;
    const href = getStringProp(pool, v.inner_id, "value") ?? return SerovalPluginError.MissingField;
    return WebURL{ href: try unsafe { allocator.dupe(u8, href) }, owned: true };
}

pub fn serializeURL(allocator: std.mem.Allocator, value: WebURL): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new URL(");
    try appendQuotedJs(allocator, &out, value.href);
    try out.append(allocator, ')');
    return out.toOwnedSlice(allocator);
}

// --- URLSearchParamsPlugin ---

pub fn encodeURLSearchParams(allocator: std.mem.Allocator, pool: *ValuePool, value: WebURLSearchParams): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const q_id = try pool.addString(allocator, value.query);
    try pool.objectSet(allocator, obj, "value", q_id);
    return pool.addCustom(allocator, TAG_URL_SEARCH_PARAMS, obj);
}

pub fn decodeURLSearchParams(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebURLSearchParams {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_URL_SEARCH_PARAMS)) return SerovalPluginError.InvalidTag;
    const query = getStringProp(pool, v.inner_id, "value") ?? return SerovalPluginError.MissingField;
    return WebURLSearchParams{ query: try unsafe { allocator.dupe(u8, query) }, owned: true };
}

pub fn serializeURLSearchParams(allocator: std.mem.Allocator, value: WebURLSearchParams): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new URLSearchParams(");
    try appendQuotedJs(allocator, &out, value.query);
    try out.append(allocator, ')');
    return out.toOwnedSlice(allocator);
}

// --- HeadersPlugin ---

pub fn encodeHeaders(allocator: std.mem.Allocator, pool: *ValuePool, value: WebHeaders): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const arr = try pool.addArray(allocator, ObjectFlag.None);
    for (entry of value.entries.items) {
        const pair = try pool.addArray(allocator, ObjectFlag.None);
        const k_id = try pool.addString(allocator, entry.name);
        const v_id = try pool.addString(allocator, entry.value);
        try pool.arrayPush(allocator, pair, k_id);
        try pool.arrayPush(allocator, pair, v_id);
        try pool.arrayPush(allocator, arr, pair);
    }
    try pool.objectSet(allocator, obj, "value", arr);
    return pool.addCustom(allocator, TAG_HEADERS, obj);
}

pub fn decodeHeaders(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebHeaders {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_HEADERS)) return SerovalPluginError.InvalidTag;
    const arr_id = findObjectProp(pool, v.inner_id, "value") ?? return SerovalPluginError.MissingField;
    const arr_v = pool.get(arr_id);
    if (arr_v.kind != ValueKind.Array) return SerovalPluginError.InvalidPayload;
    let out = WebHeaders{};
    errdefer out.deinit(allocator);
    for (pair_id of arr_v.items.items) {
        const pair_v = pool.get(pair_id);
        if (pair_v.kind != ValueKind.Array || pair_v.items.items.len < 2) continue;
        const k_v = pool.get(pair_v.items.items[0]);
        const val_v = pool.get(pair_v.items.items[1]);
        if (k_v.kind == ValueKind.String && val_v.kind == ValueKind.String) {
            try out.append(allocator, k_v.str_val, val_v.str_val);
        }
    }
    return out;
}

pub fn serializeHeaders(allocator: std.mem.Allocator, value: WebHeaders): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new Headers([");
    let i: usize = 0;
    while (i < value.entries.items.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ',');
        try out.append(allocator, '[');
        try appendQuotedJs(allocator, &out, value.entries.items[i].name);
        try out.append(allocator, ',');
        try appendQuotedJs(allocator, &out, value.entries.items[i].value);
        try out.append(allocator, ']');
    }
    try out.appendSlice(allocator, "])");
    return out.toOwnedSlice(allocator);
}

// --- DOMExceptionPlugin ---

pub fn encodeDOMException(allocator: std.mem.Allocator, pool: *ValuePool, value: WebDOMException): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const name_id = try pool.addString(allocator, value.name);
    const msg_id = try pool.addString(allocator, value.message);
    try pool.objectSet(allocator, obj, "name", name_id);
    try pool.objectSet(allocator, obj, "message", msg_id);
    return pool.addCustom(allocator, TAG_DOM_EXCEPTION, obj);
}

pub fn decodeDOMException(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebDOMException {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_DOM_EXCEPTION)) return SerovalPluginError.InvalidTag;
    const name = getStringProp(pool, v.inner_id, "name") ?? "Error";
    const msg = getStringProp(pool, v.inner_id, "message") ?? "";
    return WebDOMException{
        name: try unsafe { allocator.dupe(u8, name) },
        message: try unsafe { allocator.dupe(u8, msg) },
        owned: true,
    };
}

pub fn serializeDOMException(allocator: std.mem.Allocator, value: WebDOMException): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new DOMException(");
    try appendQuotedJs(allocator, &out, value.message);
    try out.append(allocator, ',');
    try appendQuotedJs(allocator, &out, value.name);
    try out.append(allocator, ')');
    return out.toOwnedSlice(allocator);
}

// --- EventPlugin ---

pub fn encodeEvent(allocator: std.mem.Allocator, pool: *ValuePool, value: WebEvent): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const t_id = try pool.addString(allocator, value.event_type);
    const opts = try pool.addObject(allocator, false, ObjectFlag.None);
    const b_id = try pool.addBool(allocator, value.bubbles);
    const c_id = try pool.addBool(allocator, value.cancelable);
    const comp_id = try pool.addBool(allocator, value.composed);
    try pool.objectSet(allocator, opts, "bubbles", b_id);
    try pool.objectSet(allocator, opts, "cancelable", c_id);
    try pool.objectSet(allocator, opts, "composed", comp_id);
    try pool.objectSet(allocator, obj, "type", t_id);
    try pool.objectSet(allocator, obj, "options", opts);
    return pool.addCustom(allocator, TAG_EVENT, obj);
}

pub fn decodeEvent(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebEvent {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_EVENT)) return SerovalPluginError.InvalidTag;
    const ev_type = getStringProp(pool, v.inner_id, "type") ?? return SerovalPluginError.MissingField;
    const opts_id = findObjectProp(pool, v.inner_id, "options") ?? NO_VAL;
    return WebEvent{
        event_type: try unsafe { allocator.dupe(u8, ev_type) },
        bubbles: getBoolProp(pool, opts_id, "bubbles") ?? false,
        cancelable: getBoolProp(pool, opts_id, "cancelable") ?? false,
        composed: getBoolProp(pool, opts_id, "composed") ?? false,
        owned: true,
    };
}

pub fn serializeEvent(allocator: std.mem.Allocator, value: WebEvent): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new Event(");
    try appendQuotedJs(allocator, &out, value.event_type);
    try out.appendSlice(allocator, ",{bubbles:");
    try out.appendSlice(allocator, if (value.bubbles) "!0" else "!1");
    try out.appendSlice(allocator, ",cancelable:");
    try out.appendSlice(allocator, if (value.cancelable) "!0" else "!1");
    try out.appendSlice(allocator, ",composed:");
    try out.appendSlice(allocator, if (value.composed) "!0" else "!1");
    try out.appendSlice(allocator, "})");
    return out.toOwnedSlice(allocator);
}

// --- CustomEventPlugin ---

pub fn encodeCustomEvent(allocator: std.mem.Allocator, pool: *ValuePool, value: WebCustomEvent): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    const t_id = try pool.addString(allocator, value.event_type);
    const opts = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, opts, "bubbles", try pool.addBool(allocator, value.bubbles));
    try pool.objectSet(allocator, opts, "cancelable", try pool.addBool(allocator, value.cancelable));
    try pool.objectSet(allocator, opts, "composed", try pool.addBool(allocator, value.composed));
    if (value.has_detail) {
        try pool.objectSet(allocator, opts, "detail", try pool.addString(allocator, value.detail));
    }
    try pool.objectSet(allocator, obj, "type", t_id);
    try pool.objectSet(allocator, obj, "options", opts);
    return pool.addCustom(allocator, TAG_CUSTOM_EVENT, obj);
}

pub fn decodeCustomEvent(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebCustomEvent {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_CUSTOM_EVENT)) return SerovalPluginError.InvalidTag;
    const ev_type = getStringProp(pool, v.inner_id, "type") ?? return SerovalPluginError.MissingField;
    const opts_id = findObjectProp(pool, v.inner_id, "options") ?? NO_VAL;
    const detail_opt = getStringProp(pool, opts_id, "detail");
    return WebCustomEvent{
        event_type: try unsafe { allocator.dupe(u8, ev_type) },
        bubbles: getBoolProp(pool, opts_id, "bubbles") ?? false,
        cancelable: getBoolProp(pool, opts_id, "cancelable") ?? false,
        composed: getBoolProp(pool, opts_id, "composed") ?? false,
        detail: if (d := detail_opt) try unsafe { allocator.dupe(u8, d) } else "",
        has_detail: detail_opt != null,
        owned: true,
    };
}

pub fn serializeCustomEvent(allocator: std.mem.Allocator, value: WebCustomEvent): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "new CustomEvent(");
    try appendQuotedJs(allocator, &out, value.event_type);
    try out.appendSlice(allocator, ",{bubbles:");
    try out.appendSlice(allocator, if (value.bubbles) "!0" else "!1");
    try out.appendSlice(allocator, ",cancelable:");
    try out.appendSlice(allocator, if (value.cancelable) "!0" else "!1");
    try out.appendSlice(allocator, ",composed:");
    try out.appendSlice(allocator, if (value.composed) "!0" else "!1");
    if (value.has_detail) {
        try out.appendSlice(allocator, ",detail:");
        try appendQuotedJs(allocator, &out, value.detail);
    }
    try out.appendSlice(allocator, "})");
    return out.toOwnedSlice(allocator);
}

// --- AbortSignalPlugin ---

pub fn encodeAbortSignal(allocator: std.mem.Allocator, pool: *ValuePool, value: WebAbortSignal): !usize {
    const obj = try pool.addObject(allocator, false, ObjectFlag.None);
    try pool.objectSet(allocator, obj, "aborted", try pool.addBool(allocator, value.aborted));
    if (value.has_reason) {
        try pool.objectSet(allocator, obj, "reason", try pool.addString(allocator, value.reason));
    }
    return pool.addCustom(allocator, TAG_ABORT_SIGNAL, obj);
}

pub fn decodeAbortSignal(allocator: std.mem.Allocator, pool: *const ValuePool, custom_id: usize): !WebAbortSignal {
    const v = pool.get(custom_id);
    if (v.kind != ValueKind.Custom || !std.mem.eql(u8, v.custom_tag, TAG_ABORT_SIGNAL)) return SerovalPluginError.InvalidTag;
    const reason_opt = getStringProp(pool, v.inner_id, "reason");
    return WebAbortSignal{
        aborted: getBoolProp(pool, v.inner_id, "aborted") ?? false,
        reason: if (r := reason_opt) try unsafe { allocator.dupe(u8, r) } else "",
        has_reason: reason_opt != null,
        owned: true,
    };
}

pub fn serializeAbortSignal(allocator: std.mem.Allocator, value: WebAbortSignal): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    if (value.aborted) {
        try out.appendSlice(allocator, "AbortSignal.abort(");
        if (value.has_reason) try appendQuotedJs(allocator, &out, value.reason);
        try out.append(allocator, ')');
    } else {
        try out.appendSlice(allocator, "(new AbortController).signal");
    }
    return out.toOwnedSlice(allocator);
}
