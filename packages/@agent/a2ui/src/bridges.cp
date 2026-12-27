// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — python/a2ui_a2a/src/a2ui/a2a/{extension,parts,capabilities}.py & AG-UI/TUI/WUI bridge specs
// Pure-CP Strict-RAII Protocol & Renderer Bridges for @agent/a2ui:
// - A2uiA2aBridge (A2A Extension URI, DataPart pack/unpack, capability metadata)
// - A2uiAguiBridge (AG-UI CUSTOM a2ui.surface & RFC 6902 STATE_DELTA SSE frame encoder)
// - A2uiRenderTreeExporter (Neutral / @cap/opentui / CapCode WUI render instruction tree exporter)

import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub err BridgeError {
    OutOfMemory,
    InvalidJson,
    MissingField,
    UnsupportedMessage,
    InvalidA2aPart,
    InvalidPointer,
}

pub const A2UI_EXTENSION_BASE_URI: []const u8 = "https://a2ui.org/a2a-extension/a2ui";
pub const A2UI_EXTENSION_V1_0_URI: []const u8 = "https://a2ui.org/a2a-extension/a2ui/v1.0";
pub const A2UI_MIME_TYPE: []const u8 = "application/a2ui+json";
pub const A2UI_LEGACY_MIME_TYPE: []const u8 = "application/json+a2ui";
pub const AGUI_CUSTOM_SURFACE_EVENT: []const u8 = "a2ui.surface";
pub const MAX_RENDER_DEPTH: u32 = 64;

// ============================================================================
// 0. Internal RFC 8259 JSON Slice & Formatting Helpers (Zero Raw Alloc)
// ============================================================================

fn isWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn skipWs(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len && isWs(src[i])) : (i += 1) {}
    return i;
}

fn trimSlice(src: []const u8): []const u8 {
    let start: usize = 0;
    while (start < src.len && isWs(src[start])) : (start += 1) {}
    let end: usize = src.len;
    while (end > start && isWs(src[end - 1])) : (end -= 1) {}
    return src[start..end];
}

fn sliceHasPrefix(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return std.mem.eql(u8, haystack[0..prefix.len], prefix);
}

fn appendRaw(out: *OwnedBytes, data: []const u8): BridgeError!void {
    out.appendSlice(data) catch return error.OutOfMemory;
}

fn appendByte(out: *OwnedBytes, b: u8): BridgeError!void {
    out.appendByte(b) catch return error.OutOfMemory;
}

fn appendI64(out: *OwnedBytes, v: i64): BridgeError!void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return error.OutOfMemory;
    appendRaw(out, s)?;
}

fn appendU32(out: *OwnedBytes, v: u32): BridgeError!void {
    let buf: [16]u8 = undefined;
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{v}) catch return error.OutOfMemory;
    appendRaw(out, s)?;
}

fn appendJsonQuoted(out: *OwnedBytes, text: []const u8): BridgeError!void {
    appendByte(out, '"')?;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const ch = text[i];
        if (ch == '"') {
            appendRaw(out, "\\\"")?;
        } else if (ch == '\\') {
            appendRaw(out, "\\\\")?;
        } else if (ch == 0x08) {
            appendRaw(out, "\\b")?;
        } else if (ch == 0x0c) {
            appendRaw(out, "\\f")?;
        } else if (ch == '\n') {
            appendRaw(out, "\\n")?;
        } else if (ch == '\r') {
            appendRaw(out, "\\r")?;
        } else if (ch == '\t') {
            appendRaw(out, "\\t")?;
        } else if (ch < 0x20) {
            const hex = "0123456789abcdef";
            appendRaw(out, "\\u00")?;
            appendByte(out, hex[(ch >> 4) & 0x0f])?;
            appendByte(out, hex[ch & 0x0f])?;
        } else {
            appendByte(out, ch)?;
        }
    }
    appendByte(out, '"')?;
}

fn copyOwnedStr(alloc: std.mem.Allocator, s: []const u8): BridgeError!OwnedStr {
    return OwnedStr.fromSlice(alloc, s) catch return error.OutOfMemory;
}

fn scanJsonStringEnd(src: []const u8, pos: usize): BridgeError!usize {
    if (pos >= src.len || src[pos] != '"') return error.InvalidJson;
    let i = pos + 1;
    let escaped = false;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            continue;
        }
        if (c == '"') return i + 1;
        if (c < 0x20) return error.InvalidJson;
    }
    return error.InvalidJson;
}

fn scanJsonValueEnd(src: []const u8, start: usize): BridgeError!usize {
    const pos = skipWs(src, start);
    if (pos >= src.len) return error.InvalidJson;
    const ch = src[pos];
    if (ch == '"') return scanJsonStringEnd(src, pos);
    if (ch == '{' || ch == '[') {
        let depth: usize = 0;
        let in_str = false;
        let escaped = false;
        let i = pos;
        while (i < src.len) : (i += 1) {
            const c = src[i];
            if (in_str) {
                if (escaped) {
                    escaped = false;
                } else if (c == '\\') {
                    escaped = true;
                } else if (c == '"') {
                    in_str = false;
                }
                continue;
            }
            if (c == '"') {
                in_str = true;
            } else if (c == '{' || c == '[') {
                depth += 1;
            } else if (c == '}' || c == ']') {
                if (depth == 0) return error.InvalidJson;
                depth -= 1;
                if (depth == 0) return i + 1;
            }
        }
        return error.InvalidJson;
    }
    let i = pos;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (isWs(c) || c == ',' || c == '}' || c == ']') break;
    }
    if (i == pos) return error.InvalidJson;
    return i;
}

fn unescapeJsonString(alloc: std.mem.Allocator, quoted: []const u8): BridgeError!OwnedStr {
    if (quoted.len < 2 || quoted[0] != '"' || quoted[quoted.len - 1] != '"') {
        return error.InvalidJson;
    }
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    const inner = quoted[1 .. quoted.len - 1];
    let i: usize = 0;
    while (i < inner.len) : (i += 1) {
        const c = inner[i];
        if (c == '\\' && i + 1 < inner.len) {
            i += 1;
            const esc = inner[i];
            if (esc == '"') {
                appendByte(*out, '"')?;
            } else if (esc == '\\') {
                appendByte(*out, '\\')?;
            } else if (esc == '/') {
                appendByte(*out, '/')?;
            } else if (esc == 'b') {
                appendByte(*out, 0x08)?;
            } else if (esc == 'f') {
                appendByte(*out, 0x0c)?;
            } else if (esc == 'n') {
                appendByte(*out, '\n')?;
            } else if (esc == 'r') {
                appendByte(*out, '\r')?;
            } else if (esc == 't') {
                appendByte(*out, '\t')?;
            } else {
                appendByte(*out, esc)?;
            }
        } else {
            appendByte(*out, c)?;
        }
    }
    return out;
}

fn findJsonObjectField(obj_src: []const u8, target_key: []const u8): BridgeError!([]const u8)? {
    let pos = skipWs(obj_src, 0);
    if (pos >= obj_src.len || obj_src[pos] != '{') return error.InvalidJson;
    pos = skipWs(obj_src, pos + 1);
    if (pos < obj_src.len && obj_src[pos] == '}') return null;

    while (pos < obj_src.len) {
        pos = skipWs(obj_src, pos);
        if (pos >= obj_src.len) return error.InvalidJson;
        if (obj_src[pos] == '}') return null;
        if (obj_src[pos] != '"') return error.InvalidJson;

        const key_end = scanJsonStringEnd(obj_src, pos)?;
        const raw_key = obj_src[pos + 1 .. key_end - 1];
        pos = skipWs(obj_src, key_end);
        if (pos >= obj_src.len || obj_src[pos] != ':') return error.InvalidJson;
        pos = skipWs(obj_src, pos + 1);
        const val_end = scanJsonValueEnd(obj_src, pos)?;
        const val_slice = trimSlice(obj_src[pos..val_end]);

        if (std.mem.eql(u8, raw_key, target_key)) return val_slice;

        pos = skipWs(obj_src, val_end);
        if (pos >= obj_src.len) return error.InvalidJson;
        if (obj_src[pos] == ',') {
            pos += 1;
            continue;
        }
        if (obj_src[pos] == '}') return null;
        return error.InvalidJson;
    }
    return error.InvalidJson;
}

struct JsonKvSlice {
    key: []const u8,
    val: []const u8,
}

fn collectJsonObjectEntries(alloc: std.mem.Allocator, obj_src: []const u8): BridgeError!ManagedVec<JsonKvSlice> {
    let entries = ManagedVec<JsonKvSlice>.init(alloc);
    errdefer entries.deinit();

    let pos = skipWs(obj_src, 0);
    if (pos >= obj_src.len || obj_src[pos] != '{') return error.InvalidJson;
    pos = skipWs(obj_src, pos + 1);
    if (pos < obj_src.len && obj_src[pos] == '}') return entries;

    while (pos < obj_src.len) {
        pos = skipWs(obj_src, pos);
        if (pos >= obj_src.len) return error.InvalidJson;
        if (obj_src[pos] == '}') break;
        if (obj_src[pos] != '"') return error.InvalidJson;

        const key_end = scanJsonStringEnd(obj_src, pos)?;
        const raw_key = obj_src[pos + 1 .. key_end - 1];
        pos = skipWs(obj_src, key_end);
        if (pos >= obj_src.len || obj_src[pos] != ':') return error.InvalidJson;
        pos = skipWs(obj_src, pos + 1);
        const val_end = scanJsonValueEnd(obj_src, pos)?;
        const val_slice = trimSlice(obj_src[pos..val_end]);
        entries.push(JsonKvSlice{ key: raw_key, val: val_slice }) catch return error.OutOfMemory;

        pos = skipWs(obj_src, val_end);
        if (pos >= obj_src.len) return error.InvalidJson;
        if (obj_src[pos] == ',') {
            pos += 1;
            continue;
        }
        if (obj_src[pos] == '}') break;
        return error.InvalidJson;
    }
    return entries;
}

fn collectJsonArrayElements(alloc: std.mem.Allocator, arr_src: []const u8): BridgeError!ManagedVec<[]const u8> {
    let items = ManagedVec<[]const u8>.init(alloc);
    errdefer items.deinit();

    let pos = skipWs(arr_src, 0);
    if (pos >= arr_src.len || arr_src[pos] != '[') return error.InvalidJson;
    pos = skipWs(arr_src, pos + 1);
    if (pos < arr_src.len && arr_src[pos] == ']') return items;

    while (pos < arr_src.len) {
        pos = skipWs(arr_src, pos);
        if (pos >= arr_src.len) return error.InvalidJson;
        if (arr_src[pos] == ']') break;

        const val_end = scanJsonValueEnd(arr_src, pos)?;
        const elem = trimSlice(arr_src[pos..val_end]);
        items.push(elem) catch return error.OutOfMemory;

        pos = skipWs(arr_src, val_end);
        if (pos >= arr_src.len) return error.InvalidJson;
        if (arr_src[pos] == ',') {
            pos += 1;
            continue;
        }
        if (arr_src[pos] == ']') break;
        return error.InvalidJson;
    }
    return items;
}

fn appendEscapedJsonPointerToken(out: *OwnedBytes, token: []const u8): BridgeError!void {
    let i: usize = 0;
    while (i < token.len) : (i += 1) {
        const ch = token[i];
        if (ch == '~') {
            appendRaw(out, "~0")?;
        } else if (ch == '/') {
            appendRaw(out, "~1")?;
        } else {
            appendByte(out, ch)?;
        }
    }
}

// ============================================================================
// 1. A2uiA2aBridge (A2A Extension URI & DataPart Pack / Unpack)
// ============================================================================

pub struct A2aExtensionDecl {
    uri: OwnedStr,
    description: OwnedStr,
    accepts_inline_catalogs: bool,
    supported_catalog_ids: ManagedVec<OwnedStr>,

    pub fn toJson(alloc: std.mem.Allocator): BridgeError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"uri\":")?;
        appendJsonQuoted(*out, _.uri.asSlice())?;
        appendRaw(*out, ",\"description\":")?;
        appendJsonQuoted(*out, _.description.asSlice())?;

        const has_params = _.accepts_inline_catalogs || _.supported_catalog_ids.length() > 0;
        if (has_params) {
            appendRaw(*out, ",\"params\":{")?;
            let need_comma = false;
            if (_.accepts_inline_catalogs) {
                appendRaw(*out, "\"acceptsInlineCatalogs\":true")?;
                need_comma = true;
            }
            if (_.supported_catalog_ids.length() > 0) {
                if (need_comma) appendByte(*out, ',')?;
                appendRaw(*out, "\"supportedCatalogIds\":[")?;
                let i: usize = 0;
                const ids = _.supported_catalog_ids.asSlice();
                while (i < ids.len) : (i += 1) {
                    if (i > 0) appendByte(*out, ',')?;
                    appendJsonQuoted(*out, ids[i].asSlice())?;
                }
                appendByte(*out, ']')?;
            }
            appendByte(*out, '}')?;
        }
        appendByte(*out, '}')?;
        return out;
    }

    pub fn deinit(*_) {
        _.uri.deinit();
        _.description.deinit();
        let i: usize = 0;
        while (i < _.supported_catalog_ids.length()) : (i += 1) {
            if (ptr := _.supported_catalog_ids.atMut(i)) ptr.deinit();
        }
        _.supported_catalog_ids.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct A2aDataPart {
    mime_type: OwnedStr,
    data_json: OwnedStr,
    capabilities_json: OwnedStr,

    pub fn deinit(*_) {
        _.mime_type.deinit();
        _.data_json.deinit();
        _.capabilities_json.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct A2uiA2aBridge {
    /// Builds canonical A2UI A2A Extension URI, e.g. `https://a2ui.org/a2a-extension/a2ui/v1.0`.
    pub static fn extensionUriForVersion(alloc: std.mem.Allocator, version: []const u8): BridgeError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();
        const ver_num = if (version.len > 0 && version[0] == 'v') version[1..] else if (version.len > 0) version else "1.0";
        appendRaw(*out, A2UI_EXTENSION_BASE_URI)?;
        appendRaw(*out, "/v")?;
        appendRaw(*out, ver_num)?;
        return out;
    }

    /// Extracts version number (e.g. `"1.0"`) from an A2UI A2A extension URI, or null if unmatched.
    pub static fn extractVersionFromUri(uri: []const u8): ([]const u8)? {
        const prefix = "https://a2ui.org/a2a-extension/a2ui/v";
        if (!sliceHasPrefix(uri, prefix)) return null;
        return uri[prefix.len..];
    }

    pub static fn isA2uiMimeType(mime: []const u8): bool {
        return std.mem.eql(u8, mime, A2UI_MIME_TYPE) || std.mem.eql(u8, mime, A2UI_LEGACY_MIME_TYPE);
    }

    /// Creates an A2A AgentCard extension declaration for A2UI.
    pub static fn buildAgentExtension(
        alloc: std.mem.Allocator,
        version: []const u8,
        accepts_inline_catalogs: bool,
        supported_catalog_ids: []const []const u8,
    ): BridgeError!A2aExtensionDecl {
        let uri = A2uiA2aBridge.extensionUriForVersion(alloc, version)?;
        errdefer uri.deinit();
        let desc = copyOwnedStr(alloc, "Provides agent driven UI using the A2UI JSON format.")?;
        errdefer desc.deinit();
        let ids = ManagedVec<OwnedStr>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < ids.length()) : (k += 1) {
                if (ptr := ids.atMut(k)) ptr.deinit();
            }
            ids.deinit();
        }
        let i: usize = 0;
        while (i < supported_catalog_ids.len) : (i += 1) {
            let s = copyOwnedStr(alloc, supported_catalog_ids[i])?;
            ids.push(move s) catch return error.OutOfMemory;
        }
        return A2aExtensionDecl{
            uri: move uri,
            description: move desc,
            accepts_inline_catalogs: accepts_inline_catalogs,
            supported_catalog_ids: move ids,
        };
    }

    /// Packs an A2UI JSON object into an A2A `DataPart` envelope with `mimeType` and optional
    /// `metadata.a2uiClientCapabilities` (or custom mimeType override).
    pub static fn packDataPart(
        alloc: std.mem.Allocator,
        a2ui_data_json: []const u8,
        mime_type: []const u8,
        client_capabilities_json: []const u8,
    ): BridgeError!OwnedStr {
        const trimmed_data = trimSlice(a2ui_data_json);
        if (trimmed_data.len == 0 || trimmed_data[0] != '{') return error.InvalidJson;
        * = scanJsonValueEnd(trimmed_data, 0)?;

        const resolved_mime = if (mime_type.len > 0) mime_type else A2UI_LEGACY_MIME_TYPE;
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"kind\":\"data\",\"data\":")?;
        appendRaw(*out, trimmed_data)?;
        appendRaw(*out, ",\"metadata\":{\"mimeType\":")?;
        appendJsonQuoted(*out, resolved_mime)?;
        const trimmed_caps = trimSlice(client_capabilities_json);
        if (trimmed_caps.len > 0) {
            * = scanJsonValueEnd(trimmed_caps, 0)?;
            appendRaw(*out, ",\"a2uiClientCapabilities\":")?;
            appendRaw(*out, trimmed_caps)?;
        }
        appendRaw(*out, "}}")?;
        return out;
    }

    /// Unpacks and validates an A2A `DataPart` JSON object carrying A2UI payload + metadata.
    pub static fn unpackDataPart(alloc: std.mem.Allocator, part_json: []const u8): BridgeError!A2aDataPart {
        const trimmed = trimSlice(part_json);
        if (trimmed.len == 0 || trimmed[0] != '{') return error.InvalidA2aPart;

        const data_opt = findJsonObjectField(trimmed, "data")?;
        const data_raw = data_opt ?? return error.InvalidA2aPart;
        if (data_raw.len == 0 || data_raw[0] != '{') return error.InvalidA2aPart;

        const meta_opt = findJsonObjectField(trimmed, "metadata")?;
        const meta_raw = meta_opt ?? return error.InvalidA2aPart;
        if (meta_raw.len == 0 || meta_raw[0] != '{') return error.InvalidA2aPart;

        let mime_owned = OwnedStr.init(alloc);
        errdefer mime_owned.deinit();
        const mime_opt = findJsonObjectField(meta_raw, "mimeType")?;
        if (mime_raw := mime_opt) {
            mime_owned = unescapeJsonString(alloc, mime_raw)?;
        } else {
            const media_opt = findJsonObjectField(trimmed, "mediaType")?;
            if (media_raw := media_opt) {
                mime_owned = unescapeJsonString(alloc, media_raw)?;
            } else {
                return error.InvalidA2aPart;
            }
        }
        if (!A2uiA2aBridge.isA2uiMimeType(mime_owned.asSlice())) {
            return error.InvalidA2aPart;
        }

        let caps_owned = OwnedStr.init(alloc);
        errdefer caps_owned.deinit();
        const client_caps_opt = findJsonObjectField(meta_raw, "a2uiClientCapabilities")?;
        if (cc := client_caps_opt) {
            caps_owned = copyOwnedStr(alloc, cc)?;
        } else {
            const rend_caps_opt = findJsonObjectField(meta_raw, "a2uiRendererCapabilities")?;
            if (rc := rend_caps_opt) {
                caps_owned = copyOwnedStr(alloc, rc)?;
            }
        }

        let data_owned = copyOwnedStr(alloc, data_raw)?;
        return A2aDataPart{
            mime_type: move mime_owned,
            data_json: move data_owned,
            capabilities_json: move caps_owned,
        };
    }
}

// ============================================================================
// 2. A2uiAguiBridge (AG-UI CUSTOM & RFC 6902 STATE_DELTA SSE Bridge)
// ============================================================================

pub enum A2uiWireOp {
    CreateSurface,
    UpdateComponents,
    UpdateDataModel,
    DeleteSurface,
    CallRendererFunction,
    Unknown,
}

pub struct AguiSseOptions {
    thread_id: []const u8 = "",
    run_id: []const u8 = "",
    timestamp_ms: i64 = 0,
}

pub struct A2uiAguiBridge {
    /// Detects which A2UI envelope operation a message JSON carries.
    pub static fn detectWireOp(msg_json: []const u8): A2uiWireOp {
        const trimmed = trimSlice(msg_json);
        if (trimmed.len == 0 || trimmed[0] != '{') return .Unknown;
        if ((findJsonObjectField(trimmed, "createSurface") catch null) != null) return .CreateSurface;
        if ((findJsonObjectField(trimmed, "updateComponents") catch null) != null) return .UpdateComponents;
        if ((findJsonObjectField(trimmed, "updateDataModel") catch null) != null) return .UpdateDataModel;
        if ((findJsonObjectField(trimmed, "deleteSurface") catch null) != null) return .DeleteSurface;
        if ((findJsonObjectField(trimmed, "callRendererFunction") catch null) != null) return .CallRendererFunction;
        return .Unknown;
    }

    /// Encodes any A2UI message into an AG-UI `CUSTOM` (`name: "a2ui.surface"`) SSE frame.
    pub static fn toCustomSseFrame(
        alloc: std.mem.Allocator,
        a2ui_msg_json: []const u8,
        opts: AguiSseOptions,
    ): BridgeError!OwnedStr {
        const trimmed = trimSlice(a2ui_msg_json);
        if (trimmed.len == 0 || trimmed[0] != '{') return error.InvalidJson;
        * = scanJsonValueEnd(trimmed, 0)?;

        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "event: CUSTOM\ndata: {\"type\":\"CUSTOM\",\"name\":")?;
        appendJsonQuoted(*out, AGUI_CUSTOM_SURFACE_EVENT)?;
        appendRaw(*out, ",\"value\":")?;
        appendRaw(*out, trimmed)?;
        if (opts.thread_id.len > 0) {
            appendRaw(*out, ",\"thread_id\":")?;
            appendJsonQuoted(*out, opts.thread_id)?;
        }
        if (opts.run_id.len > 0) {
            appendRaw(*out, ",\"run_id\":")?;
            appendJsonQuoted(*out, opts.run_id)?;
        }
        appendRaw(*out, ",\"timestamp_ms\":")?;
        appendI64(*out, opts.timestamp_ms)?;
        appendRaw(*out, "}\n\n")?;
        return out;
    }

    /// Converts an A2UI `updateDataModel` message into an AG-UI `STATE_DELTA` (RFC 6902) SSE frame.
    pub static fn updateDataModelToStateDeltaSseFrame(
        alloc: std.mem.Allocator,
        a2ui_msg_json: []const u8,
        opts: AguiSseOptions,
    ): BridgeError!OwnedStr {
        const trimmed = trimSlice(a2ui_msg_json);
        if (trimmed.len == 0 || trimmed[0] != '{') return error.InvalidJson;

        const body_opt = findJsonObjectField(trimmed, "updateDataModel")?;
        const body = body_opt ?? return error.UnsupportedMessage;
        if (body.len == 0 || body[0] != '{') return error.InvalidJson;

        const sid_opt = findJsonObjectField(body, "surfaceId")?;
        const sid_raw = sid_opt ?? return error.MissingField;
        let sid = unescapeJsonString(alloc, sid_raw)?;
        defer sid.deinit();

        let rel_path = OwnedStr.init(alloc);
        defer rel_path.deinit();
        const path_opt = findJsonObjectField(body, "path")?;
        if (p_raw := path_opt) {
            rel_path = unescapeJsonString(alloc, p_raw)?;
        }

        // Build RFC 6901 target JSON Pointer: /surfaces/<surfaceId><rel_path>
        let full_path = OwnedStr.init(alloc);
        defer full_path.deinit();
        appendRaw(*full_path, "/surfaces/")?;
        appendEscapedJsonPointerToken(*full_path, sid.asSlice())?;
        const rp = rel_path.asSlice();
        if (rp.len > 0 && !std.mem.eql(u8, rp, "/")) {
            if (rp[0] != '/') appendByte(*full_path, '/')?;
            appendRaw(*full_path, rp)?;
        }

        const val_opt = findJsonObjectField(body, "value")?;
        const op_name = if (val_opt != null) "replace" else "remove";

        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "event: STATE_DELTA\ndata: {\"type\":\"STATE_DELTA\"")?;
        if (opts.thread_id.len > 0) {
            appendRaw(*out, ",\"thread_id\":")?;
            appendJsonQuoted(*out, opts.thread_id)?;
        }
        if (opts.run_id.len > 0) {
            appendRaw(*out, ",\"run_id\":")?;
            appendJsonQuoted(*out, opts.run_id)?;
        }
        appendRaw(*out, ",\"delta\":[{\"op\":")?;
        appendJsonQuoted(*out, op_name)?;
        appendRaw(*out, ",\"path\":")?;
        appendJsonQuoted(*out, full_path.asSlice())?;
        if (val_raw := val_opt) {
            * = scanJsonValueEnd(val_raw, 0)?;
            appendRaw(*out, ",\"value\":")?;
            appendRaw(*out, val_raw)?;
        }
        appendRaw(*out, "}],\"timestamp_ms\":")?;
        appendI64(*out, opts.timestamp_ms)?;
        appendRaw(*out, "}\n\n")?;
        return out;
    }

    /// Auto-routes A2UI messages: `updateDataModel` -> AG-UI `STATE_DELTA`,
    /// `createSurface`/`updateComponents`/`deleteSurface`/`callRendererFunction` -> AG-UI `CUSTOM`.
    pub static fn bridgeMessageToSseFrame(
        alloc: std.mem.Allocator,
        a2ui_msg_json: []const u8,
        opts: AguiSseOptions,
    ): BridgeError!OwnedStr {
        const wire_op = A2uiAguiBridge.detectWireOp(a2ui_msg_json);
        if (wire_op == .UpdateDataModel) {
            return A2uiAguiBridge.updateDataModelToStateDeltaSseFrame(alloc, a2ui_msg_json, opts);
        }
        if (wire_op == .Unknown) {
            return error.UnsupportedMessage;
        }
        return A2uiAguiBridge.toCustomSseFrame(alloc, a2ui_msg_json, opts);
    }
}

// ============================================================================
// 3. A2uiRenderTreeExporter (Neutral / @cap/opentui / CapCode WUI Render Tree)
// ============================================================================

pub enum RenderTarget {
    Neutral,
    OpenTui,
    CapCodeWui,

    fn asWireName(): []const u8 {
        if (_ == .OpenTui) return "opentui";
        if (_ == .CapCodeWui) return "capcode-wui";
        return "neutral";
    }
}

pub struct RenderInstruction {
    id: OwnedStr,
    source_component: OwnedStr,
    mapped_tag: OwnedStr,
    layout_direction: OwnedStr,
    label_or_text: OwnedStr,
    props_json: OwnedStr,
    child_ids: ManagedVec<OwnedStr>,
    depth: u32,

    pub fn deinit(*_) {
        _.id.deinit();
        _.source_component.deinit();
        _.mapped_tag.deinit();
        _.layout_direction.deinit();
        _.label_or_text.deinit();
        _.props_json.deinit();
        let i: usize = 0;
        while (i < _.child_ids.length()) : (i += 1) {
            if (ptr := _.child_ids.atMut(i)) ptr.deinit();
        }
        _.child_ids.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct ExportedRenderTree {
    surface_id: OwnedStr,
    root_id: OwnedStr,
    target: RenderTarget,
    nodes: ManagedVec<RenderInstruction>,

    pub fn nodeCount(): usize {
        return _.nodes.length();
    }

    /// Serializes the exported render instructions into a deterministic JSON payload
    /// ready for `@cap/opentui` or CapCode WUI frontends.
    pub fn toJson(alloc: std.mem.Allocator): BridgeError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"surfaceId\":")?;
        appendJsonQuoted(*out, _.surface_id.asSlice())?;
        appendRaw(*out, ",\"rootId\":")?;
        appendJsonQuoted(*out, _.root_id.asSlice())?;
        appendRaw(*out, ",\"target\":")?;
        appendJsonQuoted(*out, _.target.asWireName())?;
        appendRaw(*out, ",\"nodes\":[")?;

        let i: usize = 0;
        const list = _.nodes.asSlice();
        while (i < list.len) : (i += 1) {
            if (i > 0) appendByte(*out, ',')?;
            const n = list[i];
            appendRaw(*out, "{\"id\":")?;
            appendJsonQuoted(*out, n.id.asSlice())?;
            appendRaw(*out, ",\"component\":")?;
            appendJsonQuoted(*out, n.source_component.asSlice())?;
            appendRaw(*out, ",\"tag\":")?;
            appendJsonQuoted(*out, n.mapped_tag.asSlice())?;
            appendRaw(*out, ",\"layout\":")?;
            appendJsonQuoted(*out, n.layout_direction.asSlice())?;
            appendRaw(*out, ",\"depth\":")?;
            appendU32(*out, n.depth)?;
            if (n.label_or_text.length() > 0) {
                appendRaw(*out, ",\"text\":")?;
                appendJsonQuoted(*out, n.label_or_text.asSlice())?;
            }
            appendRaw(*out, ",\"children\":[")?;
            let ci: usize = 0;
            const kids = n.child_ids.asSlice();
            while (ci < kids.len) : (ci += 1) {
                if (ci > 0) appendByte(*out, ',')?;
                appendJsonQuoted(*out, kids[ci].asSlice())?;
            }
            appendRaw(*out, "],\"props\":")?;
            if (n.props_json.length() > 0) {
                appendRaw(*out, n.props_json.asSlice())?;
            } else {
                appendRaw(*out, "{}")?;
            }
            appendByte(*out, '}')?;
        }

        appendRaw(*out, "]}")?;
        return out;
    }

    pub fn deinit(*_) {
        _.surface_id.deinit();
        _.root_id.deinit();
        let i: usize = 0;
        while (i < _.nodes.length()) : (i += 1) {
            if (ptr := _.nodes.atMut(i)) ptr.deinit();
        }
        _.nodes.deinit();
    }

    ~init() {
        _.deinit();
    }
}

struct ParsedFlatNode {
    id: OwnedStr,
    component: OwnedStr,
    text: OwnedStr,
    props_json: OwnedStr,
    child_ids: ManagedVec<OwnedStr>,

    fn deinit(*_) {
        _.id.deinit();
        _.component.deinit();
        _.text.deinit();
        _.props_json.deinit();
        let i: usize = 0;
        while (i < _.child_ids.length()) : (i += 1) {
            if (ptr := _.child_ids.atMut(i)) ptr.deinit();
        }
        _.child_ids.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct A2uiRenderTreeExporter {
    /// Maps an A2UI component name to its target renderer tag (`@cap/opentui`, CapCode WUI, or Neutral).
    pub static fn mapComponentTag(component_name: []const u8, target: RenderTarget): []const u8 {
        if (target == .OpenTui) {
            if (std.mem.eql(u8, component_name, "Column") || std.mem.eql(u8, component_name, "Row") || std.mem.eql(u8, component_name, "Card")) {
                return "tui-box";
            }
            if (std.mem.eql(u8, component_name, "Text")) return "tui-text";
            if (std.mem.eql(u8, component_name, "Button")) return "tui-button";
            if (std.mem.eql(u8, component_name, "TextField")) return "tui-input";
            if (std.mem.eql(u8, component_name, "CheckBox")) return "tui-checkbox";
            if (std.mem.eql(u8, component_name, "List")) return "tui-list";
            if (std.mem.eql(u8, component_name, "Divider")) return "tui-divider";
            if (std.mem.eql(u8, component_name, "Tabs")) return "tui-tabs";
            if (std.mem.eql(u8, component_name, "Modal")) return "tui-modal";
            if (std.mem.eql(u8, component_name, "Image")) return "tui-image-placeholder";
            return "tui-custom";
        }
        if (target == .CapCodeWui) {
            if (std.mem.eql(u8, component_name, "Column")) return "cc-stack";
            if (std.mem.eql(u8, component_name, "Row")) return "cc-row";
            if (std.mem.eql(u8, component_name, "Card")) return "cc-card";
            if (std.mem.eql(u8, component_name, "Text")) return "cc-text";
            if (std.mem.eql(u8, component_name, "Button")) return "cc-button";
            if (std.mem.eql(u8, component_name, "TextField")) return "cc-input";
            if (std.mem.eql(u8, component_name, "CheckBox")) return "cc-checkbox";
            if (std.mem.eql(u8, component_name, "List")) return "cc-list";
            if (std.mem.eql(u8, component_name, "Divider")) return "cc-divider";
            if (std.mem.eql(u8, component_name, "Tabs")) return "cc-tabs";
            if (std.mem.eql(u8, component_name, "Modal")) return "cc-modal";
            if (std.mem.eql(u8, component_name, "Image")) return "cc-image";
            return "cc-custom";
        }
        return component_name;
    }

    pub static fn layoutDirectionFor(component_name: []const u8): []const u8 {
        if (std.mem.eql(u8, component_name, "Row")) return "row";
        if (std.mem.eql(u8, component_name, "Column") || std.mem.eql(u8, component_name, "Card") || std.mem.eql(u8, component_name, "List")) {
            return "column";
        }
        return "none";
    }

    static fn parseFlatNode(alloc: std.mem.Allocator, node_json: []const u8): BridgeError!ParsedFlatNode {
        const trimmed = trimSlice(node_json);
        if (trimmed.len == 0 || trimmed[0] != '{') return error.InvalidJson;

        let entries = collectJsonObjectEntries(alloc, trimmed)?;
        defer entries.deinit();

        let id_str = OwnedStr.init(alloc);
        errdefer id_str.deinit();
        let comp_str = OwnedStr.init(alloc);
        errdefer comp_str.deinit();
        let text_str = OwnedStr.init(alloc);
        errdefer text_str.deinit();
        let props = OwnedStr.init(alloc);
        errdefer props.deinit();
        let kids = ManagedVec<OwnedStr>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < kids.length()) : (k += 1) {
                if (ptr := kids.atMut(k)) ptr.deinit();
            }
            kids.deinit();
        }

        appendByte(*props, '{')?;
        let prop_count: usize = 0;

        let i: usize = 0;
        while (i < entries.length()) : (i += 1) {
            const e = entries.asSlice()[i];
            if (std.mem.eql(u8, e.key, "id")) {
                if (e.val.len >= 2 && e.val[0] == '"') {
                    id_str.deinit();
                    id_str = unescapeJsonString(alloc, e.val)?;
                }
                continue;
            }
            if (std.mem.eql(u8, e.key, "component")) {
                if (e.val.len >= 2 && e.val[0] == '"') {
                    comp_str.deinit();
                    comp_str = unescapeJsonString(alloc, e.val)?;
                }
                continue;
            }
            if (std.mem.eql(u8, e.key, "child")) {
                if (e.val.len >= 2 && e.val[0] == '"') {
                    let cid = unescapeJsonString(alloc, e.val)?;
                    kids.push(move cid) catch return error.OutOfMemory;
                }
                continue;
            }
            if (std.mem.eql(u8, e.key, "children")) {
                if (e.val.len > 0 && e.val[0] == '[') {
                    let arr = collectJsonArrayElements(alloc, e.val)?;
                    defer arr.deinit();
                    let ai: usize = 0;
                    while (ai < arr.length()) : (ai += 1) {
                        const elem = arr.asSlice()[ai];
                        if (elem.len >= 2 && elem[0] == '"') {
                            let cid = unescapeJsonString(alloc, elem)?;
                            kids.push(move cid) catch return error.OutOfMemory;
                        }
                    }
                } else if (e.val.len > 0 && e.val[0] == '{') {
                    const exp_opt = findJsonObjectField(e.val, "explicitList") catch null;
                    if (exp_raw := exp_opt) {
                        if (exp_raw.len > 0 && exp_raw[0] == '[') {
                            let arr = collectJsonArrayElements(alloc, exp_raw)?;
                            defer arr.deinit();
                            let ai: usize = 0;
                            while (ai < arr.length()) : (ai += 1) {
                                const elem = arr.asSlice()[ai];
                                if (elem.len >= 2 && elem[0] == '"') {
                                    let cid = unescapeJsonString(alloc, elem)?;
                                    kids.push(move cid) catch return error.OutOfMemory;
                                }
                            }
                        }
                    }
                }
                continue;
            }

            if ((std.mem.eql(u8, e.key, "text") || std.mem.eql(u8, e.key, "label") || std.mem.eql(u8, e.key, "title")) && text_str.length() == 0) {
                if (e.val.len >= 2 && e.val[0] == '"') {
                    text_str = unescapeJsonString(alloc, e.val)?;
                }
            }

            if (prop_count > 0) appendByte(*props, ',')?;
            appendJsonQuoted(*props, e.key)?;
            appendByte(*props, ':')?;
            appendRaw(*props, e.val)?;
            prop_count += 1;
        }
        appendByte(*props, '}')?;

        if (id_str.length() == 0) return error.MissingField;
        if (comp_str.length() == 0) {
            comp_str = copyOwnedStr(alloc, "Unknown")?;
        }

        return ParsedFlatNode{
            id: move id_str,
            component: move comp_str,
            text: move text_str,
            props_json: move props,
            child_ids: move kids,
        };
    }

    static fn emitSubtree(
        alloc: std.mem.Allocator,
        node_idx: usize,
        depth: u32,
        target: RenderTarget,
        flat_nodes: []const ParsedFlatNode,
        index_map: ManagedStringMap<usize>,
        visited: *ManagedStringMap<bool>,
        out_nodes: *ManagedVec<RenderInstruction>,
    ): BridgeError!void {
        if (depth > MAX_RENDER_DEPTH) return;
        const src = flat_nodes[node_idx];
        const nid = src.id.asSlice();
        if (visited.contains(nid)) return;
        visited.put(nid, true) catch return error.OutOfMemory;

        let id_copy = copyOwnedStr(alloc, nid)?;
        errdefer id_copy.deinit();
        let comp_copy = copyOwnedStr(alloc, src.component.asSlice())?;
        errdefer comp_copy.deinit();
        let tag_copy = copyOwnedStr(alloc, A2uiRenderTreeExporter.mapComponentTag(src.component.asSlice(), target))?;
        errdefer tag_copy.deinit();
        let layout_copy = copyOwnedStr(alloc, A2uiRenderTreeExporter.layoutDirectionFor(src.component.asSlice()))?;
        errdefer layout_copy.deinit();
        let text_copy = copyOwnedStr(alloc, src.text.asSlice())?;
        errdefer text_copy.deinit();
        let props_copy = copyOwnedStr(alloc, src.props_json.asSlice())?;
        errdefer props_copy.deinit();
        let kids_copy = ManagedVec<OwnedStr>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < kids_copy.length()) : (k += 1) {
                if (ptr := kids_copy.atMut(k)) ptr.deinit();
            }
            kids_copy.deinit();
        }
        let ki: usize = 0;
        const src_kids = src.child_ids.asSlice();
        while (ki < src_kids.len) : (ki += 1) {
            let kc = copyOwnedStr(alloc, src_kids[ki].asSlice())?;
            kids_copy.push(move kc) catch return error.OutOfMemory;
        }

        let instr = RenderInstruction{
            id: move id_copy,
            source_component: move comp_copy,
            mapped_tag: move tag_copy,
            layout_direction: move layout_copy,
            label_or_text: move text_copy,
            props_json: move props_copy,
            child_ids: move kids_copy,
            depth: depth,
        };
        out_nodes.push(move instr) catch return error.OutOfMemory;

        let ci: usize = 0;
        while (ci < src_kids.len) : (ci += 1) {
            if (child_idx := index_map.get(src_kids[ci].asSlice())) {
                A2uiRenderTreeExporter.emitSubtree(
                    alloc,
                    child_idx,
                    depth + 1,
                    target,
                    flat_nodes,
                    index_map,
                    visited,
                    out_nodes,
                )?;
            }
        }
    }

    /// Exports either a raw JSON array of `ComponentNode` objects OR an `updateComponents`
    /// envelope message into a topologically ordered `ExportedRenderTree`.
    pub static fn exportFromComponentsJson(
        alloc: std.mem.Allocator,
        surface_id: []const u8,
        components_or_msg_json: []const u8,
        root_id: []const u8,
        target: RenderTarget,
    ): BridgeError!ExportedRenderTree {
        const trimmed = trimSlice(components_or_msg_json);
        if (trimmed.len == 0) return error.InvalidJson;

        let arr_slice = trimmed;
        let resolved_surface = surface_id;
        let surface_from_msg = OwnedStr.init(alloc);
        defer surface_from_msg.deinit();

        if (trimmed[0] == '{') {
            let container = trimmed;
            if (upd := findJsonObjectField(trimmed, "updateComponents")?) {
                container = upd;
            }
            if (sid_raw := findJsonObjectField(container, "surfaceId")?) {
                if (resolved_surface.len == 0 && sid_raw.len >= 2 && sid_raw[0] == '"') {
                    surface_from_msg = unescapeJsonString(alloc, sid_raw)?;
                    resolved_surface = surface_from_msg.asSlice();
                }
            }
            const comps_opt = findJsonObjectField(container, "components")?;
            arr_slice = comps_opt ?? return error.MissingField;
        }

        if (arr_slice.len == 0 || arr_slice[0] != '[') return error.InvalidJson;

        let raw_elems = collectJsonArrayElements(alloc, arr_slice)?;
        defer raw_elems.deinit();

        let flat_nodes = ManagedVec<ParsedFlatNode>.init(alloc);
        defer {
            let i: usize = 0;
            while (i < flat_nodes.length()) : (i += 1) {
                if (ptr := flat_nodes.atMut(i)) ptr.deinit();
            }
            flat_nodes.deinit();
        }

        let index_map = ManagedStringMap<usize>.init(alloc);
        defer index_map.deinit();

        let i: usize = 0;
        while (i < raw_elems.length()) : (i += 1) {
            let parsed = A2uiRenderTreeExporter.parseFlatNode(alloc, raw_elems.asSlice()[i])?;
            const idx = flat_nodes.length();
            index_map.put(parsed.id.asSlice(), idx) catch return error.OutOfMemory;
            flat_nodes.push(move parsed) catch return error.OutOfMemory;
        }

        let eff_root = if (root_id.len > 0) root_id else "root";
        if (!index_map.contains(eff_root) && flat_nodes.length() > 0) {
            eff_root = flat_nodes.asSlice()[0].id.asSlice();
        }

        let out_nodes = ManagedVec<RenderInstruction>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < out_nodes.length()) : (k += 1) {
                if (ptr := out_nodes.atMut(k)) ptr.deinit();
            }
            out_nodes.deinit();
        }

        let visited = ManagedStringMap<bool>.init(alloc);
        defer visited.deinit();

        if (root_idx := index_map.get(eff_root)) {
            A2uiRenderTreeExporter.emitSubtree(
                alloc,
                root_idx,
                0,
                target,
                flat_nodes.asSlice(),
                index_map,
                *visited,
                *out_nodes,
            )?;
        }

        let sid_out = copyOwnedStr(alloc, resolved_surface)?;
        errdefer sid_out.deinit();
        let rid_out = copyOwnedStr(alloc, eff_root)?;
        return ExportedRenderTree{
            surface_id: move sid_out,
            root_id: move rid_out,
            target: target,
            nodes: move out_nodes,
        };
    }
}
