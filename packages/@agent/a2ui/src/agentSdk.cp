// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — blueprints/modules/a2ui_agent.blueprint.md & conformance/agent/{catalog_resolution,catalog_transformer,renderer_capabilities,streamed_answer}.yaml
// Pure-CP Strict-RAII Agent SDK for @agent/a2ui:
// - CatalogPruner (ComponentPruningTransformer / FunctionPruningTransformer)
// - CapabilityNegotiator (readRendererCapabilities / resolveNegotiatedCatalogs)
// - DirectJsonPromptGenerator (deterministic LLM system prompt builder)
// - DirectJsonStreamParser (incremental chunked TextPart / A2uiPart stream splitter)

import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub err AgentSdkError {
    OutOfMemory,
    InvalidJson,
    CatalogError,
    ValidationError,
    ParseError,
    UnclosedBlock,
    UnsupportedVersion,
}

pub const DEFAULT_OPEN_TAG: []const u8 = "<a2ui-json>";
pub const DEFAULT_CLOSE_TAG: []const u8 = "</a2ui-json>";
pub const LEGACY_SEPARATOR: []const u8 = "---a2ui_JSON---";
pub const FENCED_OPEN_TAG: []const u8 = "```a2ui";
pub const FENCED_CLOSE_TAG: []const u8 = "```";
pub const EXAMPLES_HEADING: []const u8 = "### Examples:\n\n";

// ============================================================================
// 0. Internal RFC 8259 JSON Slice Navigation & Escaping Helpers (Zero Raw Alloc)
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

fn appendRaw(out: *OwnedBytes, data: []const u8): AgentSdkError!void {
    out.appendSlice(data) catch return error.OutOfMemory;
}

fn appendByte(out: *OwnedBytes, b: u8): AgentSdkError!void {
    out.appendByte(b) catch return error.OutOfMemory;
}

fn appendJsonQuoted(out: *OwnedBytes, text: []const u8): AgentSdkError!void {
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

fn copyOwnedStr(alloc: std.mem.Allocator, s: []const u8): AgentSdkError!OwnedStr {
    return OwnedStr.fromSlice(alloc, s) catch return error.OutOfMemory;
}

/// Scans a JSON string literal starting at `pos` (pointing to opening `"`).
/// Returns index immediately after closing `"`.
fn scanJsonStringEnd(src: []const u8, pos: usize): AgentSdkError!usize {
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
        if (c == '"') {
            return i + 1;
        }
        if (c < 0x20) return error.InvalidJson;
    }
    return error.InvalidJson;
}

/// Scans any valid JSON value starting at `pos` and returns index right after it.
fn scanJsonValueEnd(src: []const u8, start: usize): AgentSdkError!usize {
    const pos = skipWs(src, start);
    if (pos >= src.len) return error.InvalidJson;
    const ch = src[pos];
    if (ch == '"') {
        return scanJsonStringEnd(src, pos);
    }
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
    // Primitive: true, false, null, number
    let i = pos;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (isWs(c) || c == ',' || c == '}' || c == ']') break;
    }
    if (i == pos) return error.InvalidJson;
    return i;
}

/// Unescapes a JSON string literal (including surrounding quotes) into `OwnedStr`.
fn unescapeJsonString(alloc: std.mem.Allocator, quoted: []const u8): AgentSdkError!OwnedStr {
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

/// Looks up a direct field in a JSON object slice. Returns raw value slice or null.
fn findJsonObjectField(obj_src: []const u8, target_key: []const u8): AgentSdkError!([]const u8)? {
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

        if (std.mem.eql(u8, raw_key, target_key)) {
            return val_slice;
        }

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

struct JsonKeyValueSlice {
    key: []const u8,
    val: []const u8,
}

/// Collects direct key/value slices of a JSON object.
fn collectJsonObjectEntries(
    alloc: std.mem.Allocator,
    obj_src: []const u8,
): AgentSdkError!ManagedVec<JsonKeyValueSlice> {
    let entries = ManagedVec<JsonKeyValueSlice>.init(alloc);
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

        entries.push(JsonKeyValueSlice{ key: raw_key, val: val_slice }) catch return error.OutOfMemory;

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

/// Collects direct element slices of a JSON array.
fn collectJsonArrayElements(
    alloc: std.mem.Allocator,
    arr_src: []const u8,
): AgentSdkError!ManagedVec<[]const u8> {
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

/// Validates that any local JSON pointer `$ref` (e.g. `#/$defs/Tone`, `#/components/Marquee`)
/// inside `catalog_json` resolves within the same catalog object.
fn validateLocalRefsInCatalog(alloc: std.mem.Allocator, catalog_json: []const u8): AgentSdkError!void {
    let i: usize = 0;
    while (i + 6 < catalog_json.len) : (i += 1) {
        if (catalog_json[i] == '"' && sliceHasPrefix(catalog_json[i..], "\"$ref\"")) {
            let p = skipWs(catalog_json, i + 6);
            if (p < catalog_json.len && catalog_json[p] == ':') {
                p = skipWs(catalog_json, p + 1);
                if (p < catalog_json.len && catalog_json[p] == '"') {
                    const ref_end = scanJsonStringEnd(catalog_json, p)?;
                    const ref_str = catalog_json[p + 1 .. ref_end - 1];
                    if (sliceHasPrefix(ref_str, "#/")) {
                        // Resolve JSON pointer segments against root catalog_json
                        let cur = catalog_json;
                        let seg_start: usize = 2;
                        while (seg_start <= ref_str.len) {
                            let seg_end = seg_start;
                            while (seg_end < ref_str.len && ref_str[seg_end] != '/') : (seg_end += 1) {}
                            const seg = ref_str[seg_start..seg_end];
                            if (seg.len > 0) {
                                const next_opt = findJsonObjectField(cur, seg) catch return error.CatalogError;
                                if (next_val := next_opt) {
                                    cur = next_val;
                                } else {
                                    * = alloc;
                                    return error.CatalogError;
                                }
                            }
                            if (seg_end >= ref_str.len) break;
                            seg_start = seg_end + 1;
                        }
                    }
                    i = ref_end;
                }
            }
        }
    }
}

/// Normalizes protocol version strings ("1.0"/"v1.0" -> "1.0", "0.9"/"v0.9" -> "v0.9", "0.9.1"/"v0.9.1" -> "v0.9", "0.8"/"v0.8" -> "v0.8").
pub fn normalizeCapabilitiesVersionKey(version: []const u8): AgentSdkError![]const u8 {
    if (std.mem.eql(u8, version, "1.0") || std.mem.eql(u8, version, "v1.0")) return "1.0";
    if (std.mem.eql(u8, version, "0.9") || std.mem.eql(u8, version, "v0.9") || std.mem.eql(u8, version, "0.9.1") || std.mem.eql(u8, version, "v0.9.1")) {
        return "v0.9";
    }
    if (std.mem.eql(u8, version, "0.8") || std.mem.eql(u8, version, "v0.8")) return "v0.8";
    return error.UnsupportedVersion;
}

fn normalizeProtocolVersionNumber(version: []const u8): []const u8 {
    if (version.len > 0 && version[0] == 'v') return version[1..];
    return version;
}

// ============================================================================
// 1. Catalog Models & CatalogPruner (Component / Function Pruning Transformers)
// ============================================================================

pub struct ComponentSpec {
    name: OwnedStr,
    description: OwnedStr,
    schema_json: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        description: []const u8,
        schema_json: []const u8,
    ): AgentSdkError!ComponentSpec {
        let n = copyOwnedStr(alloc, name)?;
        errdefer n.deinit();
        let d = copyOwnedStr(alloc, description)?;
        errdefer d.deinit();
        let s = copyOwnedStr(alloc, schema_json)?;
        return ComponentSpec{
            name: move n,
            description: move d,
            schema_json: move s,
        };
    }

    pub fn cloneSpec(alloc: std.mem.Allocator): AgentSdkError!ComponentSpec {
        return ComponentSpec.init(alloc, _.name.asSlice(), _.description.asSlice(), _.schema_json.asSlice());
    }

    pub fn deinit(*_) {
        _.name.deinit();
        _.description.deinit();
        _.schema_json.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct FunctionSpec {
    name: OwnedStr,
    description: OwnedStr,
    allowed_callers: OwnedStr,
    requires_user_activation: bool,
    schema_json: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        description: []const u8,
        allowed_callers: []const u8,
        requires_user_activation: bool,
        schema_json: []const u8,
    ): AgentSdkError!FunctionSpec {
        let n = copyOwnedStr(alloc, name)?;
        errdefer n.deinit();
        let d = copyOwnedStr(alloc, description)?;
        errdefer d.deinit();
        let c = copyOwnedStr(alloc, if (allowed_callers.len > 0) allowed_callers else "rendererOnly")?;
        errdefer c.deinit();
        let s = copyOwnedStr(alloc, schema_json)?;
        return FunctionSpec{
            name: move n,
            description: move d,
            allowed_callers: move c,
            requires_user_activation: requires_user_activation,
            schema_json: move s,
        };
    }

    /// True iff catalog `allowedCallers` is `"agentOnly"` or `"rendererOrAgent"` and not activation-gated.
    pub fn isAgentCallable(): bool {
        if (_.requires_user_activation) return false;
        const callers = _.allowed_callers.asSlice();
        return std.mem.eql(u8, callers, "agentOnly") || std.mem.eql(u8, callers, "rendererOrAgent");
    }

    pub fn cloneSpec(alloc: std.mem.Allocator): AgentSdkError!FunctionSpec {
        return FunctionSpec.init(
            alloc,
            _.name.asSlice(),
            _.description.asSlice(),
            _.allowed_callers.asSlice(),
            _.requires_user_activation,
            _.schema_json.asSlice(),
        );
    }

    pub fn deinit(*_) {
        _.name.deinit();
        _.description.deinit();
        _.allowed_callers.deinit();
        _.schema_json.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct CatalogDescriptor {
    alloc: std.mem.Allocator,
    catalog_id: OwnedStr,
    protocol_version: OwnedStr,
    components: ManagedVec<ComponentSpec>,
    functions: ManagedVec<FunctionSpec>,
    is_inline: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        catalog_id: []const u8,
        protocol_version: []const u8,
    ): AgentSdkError!CatalogDescriptor {
        let cid = copyOwnedStr(alloc, catalog_id)?;
        errdefer cid.deinit();
        let pver = copyOwnedStr(alloc, protocol_version)?;
        return CatalogDescriptor{
            alloc: alloc,
            catalog_id: move cid,
            protocol_version: move pver,
            components: ManagedVec<ComponentSpec>.init(alloc),
            functions: ManagedVec<FunctionSpec>.init(alloc),
            is_inline: false,
        };
    }

    /// Parses a JSON catalog document into a validated `CatalogDescriptor`.
    pub static fn fromCatalogJson(
        alloc: std.mem.Allocator,
        json_src: []const u8,
        expected_version: []const u8,
        is_inline: bool,
    ): AgentSdkError!CatalogDescriptor {
        const trimmed = trimSlice(json_src);
        if (trimmed.len == 0 || trimmed[0] != '{') return error.CatalogError;

        const cid_opt = findJsonObjectField(trimmed, "catalogId") catch return error.CatalogError;
        const cid_raw = cid_opt ?? return error.CatalogError;
        if (cid_raw.len < 2 || cid_raw[0] != '"') return error.CatalogError;
        let cid_str = unescapeJsonString(alloc, cid_raw) catch return error.CatalogError;
        defer cid_str.deinit();
        if (cid_str.length() == 0) return error.CatalogError;

        let resolved_ver = expected_version;
        let ver_owned = OwnedStr.init(alloc);
        defer ver_owned.deinit();
        const ver_opt = findJsonObjectField(trimmed, "protocolVersion") catch return error.CatalogError;
        if (ver_raw := ver_opt) {
            if (ver_raw.len < 2 || ver_raw[0] != '"') return error.CatalogError;
            ver_owned = unescapeJsonString(alloc, ver_raw) catch return error.CatalogError;
            if (expected_version.len > 0) {
                const exp_num = normalizeProtocolVersionNumber(expected_version);
                const doc_num = normalizeProtocolVersionNumber(ver_owned.asSlice());
                if (!std.mem.eql(u8, exp_num, doc_num)) {
                    return error.CatalogError;
                }
            }
            resolved_ver = ver_owned.asSlice();
        }
        if (resolved_ver.len == 0) return error.CatalogError;

        validateLocalRefsInCatalog(alloc, trimmed)?;

        let desc = CatalogDescriptor.init(alloc, cid_str.asSlice(), resolved_ver)?;
        errdefer desc.deinit();
        desc.is_inline = is_inline;

        const comps_opt = findJsonObjectField(trimmed, "components") catch return error.CatalogError;
        if (comps_raw := comps_opt) {
            if (comps_raw.len == 0 || comps_raw[0] != '{') return error.CatalogError;
            let comp_entries = collectJsonObjectEntries(alloc, comps_raw) catch return error.CatalogError;
            defer comp_entries.deinit();
            let i: usize = 0;
            while (i < comp_entries.length()) : (i += 1) {
                const entry = comp_entries.asSlice()[i];
                if (entry.val.len == 0 || entry.val[0] != '{') return error.CatalogError;
                let comp_desc = OwnedStr.init(alloc);
                defer comp_desc.deinit();
                const d_opt = findJsonObjectField(entry.val, "description") catch null;
                if (d_raw := d_opt) {
                    if (d_raw.len >= 2 && d_raw[0] == '"') {
                        comp_desc = unescapeJsonString(alloc, d_raw) catch OwnedStr.init(alloc);
                    }
                }
                desc.addComponent(entry.key, comp_desc.asSlice(), entry.val)?;
            }
        }

        const funcs_opt = findJsonObjectField(trimmed, "functions") catch return error.CatalogError;
        if (funcs_raw := funcs_opt) {
            if (funcs_raw.len == 0 || funcs_raw[0] != '{') return error.CatalogError;
            let func_entries = collectJsonObjectEntries(alloc, funcs_raw) catch return error.CatalogError;
            defer func_entries.deinit();
            let i: usize = 0;
            while (i < func_entries.length()) : (i += 1) {
                const entry = func_entries.asSlice()[i];
                if (entry.val.len == 0 || entry.val[0] != '{') return error.CatalogError;
                let f_desc = OwnedStr.init(alloc);
                defer f_desc.deinit();
                const fd_opt = findJsonObjectField(entry.val, "description") catch null;
                if (fd_raw := fd_opt) {
                    if (fd_raw.len >= 2 && fd_raw[0] == '"') {
                        f_desc = unescapeJsonString(alloc, fd_raw) catch OwnedStr.init(alloc);
                    }
                }
                let callers = OwnedStr.init(alloc);
                defer callers.deinit();
                const ac_opt = findJsonObjectField(entry.val, "allowedCallers") catch null;
                if (ac_raw := ac_opt) {
                    if (ac_raw.len >= 2 && ac_raw[0] == '"') {
                        callers = unescapeJsonString(alloc, ac_raw) catch OwnedStr.init(alloc);
                    }
                }
                let req_act = false;
                const ra_opt = findJsonObjectField(entry.val, "requiresUserActivation") catch null;
                if (ra_raw := ra_opt) {
                    req_act = std.mem.eql(u8, ra_raw, "true");
                }
                desc.addFunction(entry.key, f_desc.asSlice(), callers.asSlice(), req_act, entry.val)?;
            }
        }

        return desc;
    }

    pub fn addComponent(*_, name: []const u8, description: []const u8, schema_json: []const u8): AgentSdkError!void {
        if (_.hasComponent(name)) return;
        let spec = ComponentSpec.init(_.alloc, name, description, schema_json)?;
        _.components.push(move spec) catch return error.OutOfMemory;
    }

    pub fn addFunction(
        *_,
        name: []const u8,
        description: []const u8,
        allowed_callers: []const u8,
        requires_user_activation: bool,
        schema_json: []const u8,
    ): AgentSdkError!void {
        if (_.hasFunction(name)) return;
        let spec = FunctionSpec.init(_.alloc, name, description, allowed_callers, requires_user_activation, schema_json)?;
        _.functions.push(move spec) catch return error.OutOfMemory;
    }

    pub fn hasComponent(name: []const u8): bool {
        let i: usize = 0;
        const items = _.components.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].name.asSlice(), name)) return true;
        }
        return false;
    }

    pub fn hasFunction(name: []const u8): bool {
        let i: usize = 0;
        const items = _.functions.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].name.asSlice(), name)) return true;
        }
        return false;
    }

    pub fn componentCount(): usize {
        return _.components.length();
    }

    pub fn functionCount(): usize {
        return _.functions.length();
    }

    pub fn cloneCatalog(alloc: std.mem.Allocator): AgentSdkError!CatalogDescriptor {
        let out = CatalogDescriptor.init(alloc, _.catalog_id.asSlice(), _.protocol_version.asSlice())?;
        errdefer out.deinit();
        out.is_inline = _.is_inline;
        let i: usize = 0;
        const comps = _.components.asSlice();
        while (i < comps.len) : (i += 1) {
            let c = comps[i].cloneSpec(alloc)?;
            out.components.push(move c) catch return error.OutOfMemory;
        }
        let j: usize = 0;
        const funcs = _.functions.asSlice();
        while (j < funcs.len) : (j += 1) {
            let f = funcs[j].cloneSpec(alloc)?;
            out.functions.push(move f) catch return error.OutOfMemory;
        }
        return out;
    }

    pub fn deinit(*_) {
        _.catalog_id.deinit();
        _.protocol_version.deinit();
        let i: usize = 0;
        while (i < _.components.length()) : (i += 1) {
            if (ptr := _.components.atMut(i)) {
                ptr.deinit();
            }
        }
        _.components.deinit();
        let j: usize = 0;
        while (j < _.functions.length()) : (j += 1) {
            if (ptr := _.functions.atMut(j)) {
                ptr.deinit();
            }
        }
        _.functions.deinit();
    }

    ~init() {
        _.deinit();
    }
}

/// Catalog pruning transformer combining ComponentPruningTransformer and FunctionPruningTransformer.
pub struct CatalogPruner {
    alloc: std.mem.Allocator,
    prune_components: bool,
    allowed_components: ManagedVec<OwnedStr>,
    prune_functions: bool,
    allowed_functions: ManagedVec<OwnedStr>,

    pub static fn init(alloc: std.mem.Allocator): CatalogPruner {
        return CatalogPruner{
            alloc: alloc,
            prune_components: false,
            allowed_components: ManagedVec<OwnedStr>.init(alloc),
            prune_functions: false,
            allowed_functions: ManagedVec<OwnedStr>.init(alloc),
        };
    }

    pub static fn forComponents(alloc: std.mem.Allocator, names: []const []const u8): AgentSdkError!CatalogPruner {
        let p = CatalogPruner.init(alloc);
        errdefer p.deinit();
        p.prune_components = true;
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            p.allowComponent(names[i])?;
        }
        return p;
    }

    pub static fn forFunctions(alloc: std.mem.Allocator, names: []const []const u8): AgentSdkError!CatalogPruner {
        let p = CatalogPruner.init(alloc);
        errdefer p.deinit();
        p.prune_functions = true;
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            p.allowFunction(names[i])?;
        }
        return p;
    }

    pub fn enableComponentPruning(*_) {
        _.prune_components = true;
    }

    pub fn enableFunctionPruning(*_) {
        _.prune_functions = true;
    }

    pub fn allowComponent(*_, name: []const u8): AgentSdkError!void {
        _.prune_components = true;
        if (_.isComponentAllowed(name)) return;
        let s = copyOwnedStr(_.alloc, name)?;
        _.allowed_components.push(move s) catch return error.OutOfMemory;
    }

    pub fn allowFunction(*_, name: []const u8): AgentSdkError!void {
        _.prune_functions = true;
        if (_.isFunctionAllowed(name)) return;
        let s = copyOwnedStr(_.alloc, name)?;
        _.allowed_functions.push(move s) catch return error.OutOfMemory;
    }

    pub fn isComponentAllowed(name: []const u8): bool {
        if (!_.prune_components) return true;
        let i: usize = 0;
        const items = _.allowed_components.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].asSlice(), name)) return true;
        }
        return false;
    }

    pub fn isFunctionAllowed(name: []const u8): bool {
        if (!_.prune_functions) return true;
        let i: usize = 0;
        const items = _.allowed_functions.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].asSlice(), name)) return true;
        }
        return false;
    }

    /// Produces a pruned copy of `src`, preserving `catalog_id` and `protocol_version`.
    /// Unknown names in allowlists are ignored; empty allowlists keep nothing in that dimension.
    pub fn prune(alloc: std.mem.Allocator, src: CatalogDescriptor): AgentSdkError!CatalogDescriptor {
        let out = CatalogDescriptor.init(alloc, src.catalog_id.asSlice(), src.protocol_version.asSlice())?;
        errdefer out.deinit();
        out.is_inline = src.is_inline;

        let i: usize = 0;
        const comps = src.components.asSlice();
        while (i < comps.len) : (i += 1) {
            if (_.isComponentAllowed(comps[i].name.asSlice())) {
                let c = comps[i].cloneSpec(alloc)?;
                out.components.push(move c) catch return error.OutOfMemory;
            }
        }

        let j: usize = 0;
        const funcs = src.functions.asSlice();
        while (j < funcs.len) : (j += 1) {
            if (_.isFunctionAllowed(funcs[j].name.asSlice())) {
                let f = funcs[j].cloneSpec(alloc)?;
                out.functions.push(move f) catch return error.OutOfMemory;
            }
        }
        return out;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.allowed_components.length()) : (i += 1) {
            if (ptr := _.allowed_components.atMut(i)) ptr.deinit();
        }
        _.allowed_components.deinit();
        let j: usize = 0;
        while (j < _.allowed_functions.length()) : (j += 1) {
            if (ptr := _.allowed_functions.atMut(j)) ptr.deinit();
        }
        _.allowed_functions.deinit();
    }

    ~init() {
        _.deinit();
    }
}

// ============================================================================
// 2. CapabilityNegotiator (RendererCapabilities + resolveNegotiatedCatalogs)
// ============================================================================

pub struct RendererCapabilities {
    alloc: std.mem.Allocator,
    protocol_version: OwnedStr,
    supported_catalog_ids: ManagedVec<OwnedStr>,
    protocol_versions: ManagedVec<OwnedStr>,
    inline_catalogs: ManagedVec<CatalogDescriptor>,

    pub static fn init(alloc: std.mem.Allocator, protocol_version: []const u8): AgentSdkError!RendererCapabilities {
        let pv = copyOwnedStr(alloc, protocol_version)?;
        return RendererCapabilities{
            alloc: alloc,
            protocol_version: move pv,
            supported_catalog_ids: ManagedVec<OwnedStr>.init(alloc),
            protocol_versions: ManagedVec<OwnedStr>.init(alloc),
            inline_catalogs: ManagedVec<CatalogDescriptor>.init(alloc),
        };
    }

    pub fn addSupportedCatalogId(*_, catalog_id: []const u8): AgentSdkError!void {
        let i: usize = 0;
        const items = _.supported_catalog_ids.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].asSlice(), catalog_id)) return;
        }
        let s = copyOwnedStr(_.alloc, catalog_id)?;
        _.supported_catalog_ids.push(move s) catch return error.OutOfMemory;
    }

    pub fn addProtocolVersion(*_, ver: []const u8): AgentSdkError!void {
        let i: usize = 0;
        const items = _.protocol_versions.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].asSlice(), ver)) return;
        }
        let s = copyOwnedStr(_.alloc, ver)?;
        _.protocol_versions.push(move s) catch return error.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.protocol_version.deinit();
        let i: usize = 0;
        while (i < _.supported_catalog_ids.length()) : (i += 1) {
            if (ptr := _.supported_catalog_ids.atMut(i)) ptr.deinit();
        }
        _.supported_catalog_ids.deinit();
        let j: usize = 0;
        while (j < _.protocol_versions.length()) : (j += 1) {
            if (ptr := _.protocol_versions.atMut(j)) ptr.deinit();
        }
        _.protocol_versions.deinit();
        let k: usize = 0;
        while (k < _.inline_catalogs.length()) : (k += 1) {
            if (ptr := _.inline_catalogs.atMut(k)) ptr.deinit();
        }
        _.inline_catalogs.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct NegotiatedCatalogs {
    active_catalogs: ManagedVec<CatalogDescriptor>,
    default_catalog_id: OwnedStr,
    protocol_version: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator, protocol_version: []const u8): AgentSdkError!NegotiatedCatalogs {
        let pv = copyOwnedStr(alloc, protocol_version)?;
        return NegotiatedCatalogs{
            active_catalogs: ManagedVec<CatalogDescriptor>.init(alloc),
            default_catalog_id: OwnedStr.init(alloc),
            protocol_version: move pv,
        };
    }

    pub fn count(): usize {
        return _.active_catalogs.length();
    }

    pub fn hasActiveCatalog(catalog_id: []const u8): bool {
        let i: usize = 0;
        const items = _.active_catalogs.asSlice();
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].catalog_id.asSlice(), catalog_id)) return true;
        }
        return false;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.active_catalogs.length()) : (i += 1) {
            if (ptr := _.active_catalogs.atMut(i)) ptr.deinit();
        }
        _.active_catalogs.deinit();
        _.default_catalog_id.deinit();
        _.protocol_version.deinit();
    }

    ~init() {
        _.deinit();
    }
}

pub struct CapabilityNegotiator {
    /// Parses a version-specific capabilities entry object:
    /// `{ "supportedCatalogIds": [...], "inlineCatalogs": [...] }`.
    pub static fn parseVersionEntry(
        alloc: std.mem.Allocator,
        entry_json: []const u8,
        version_key: []const u8,
    ): AgentSdkError!RendererCapabilities {
        const trimmed = trimSlice(entry_json);
        if (trimmed.len == 0 || trimmed[0] != '{') return error.CatalogError;

        let entries = collectJsonObjectEntries(alloc, trimmed) catch return error.CatalogError;
        defer entries.deinit();

        let sup_raw_opt: ([]const u8)? = null;
        let inline_raw_opt: ([]const u8)? = null;

        let i: usize = 0;
        while (i < entries.length()) : (i += 1) {
            const e = entries.asSlice()[i];
            if (std.mem.eql(u8, e.key, "supportedCatalogIds")) {
                sup_raw_opt = e.val;
            } else if (std.mem.eql(u8, e.key, "inlineCatalogs")) {
                inline_raw_opt = e.val;
            } else {
                // Conformance: unknown property in version entry raises CatalogError
                return error.CatalogError;
            }
        }

        const sup_raw = sup_raw_opt ?? return error.CatalogError;
        if (sup_raw.len == 0 || sup_raw[0] != '[') return error.CatalogError;

        let caps = RendererCapabilities.init(alloc, version_key)?;
        errdefer caps.deinit();
        caps.addProtocolVersion(version_key)?;

        let sup_items = collectJsonArrayElements(alloc, sup_raw) catch return error.CatalogError;
        defer sup_items.deinit();
        let si: usize = 0;
        while (si < sup_items.length()) : (si += 1) {
            const elem = sup_items.asSlice()[si];
            if (elem.len < 2 || elem[0] != '"') return error.CatalogError;
            let cid = unescapeJsonString(alloc, elem) catch return error.CatalogError;
            defer cid.deinit();
            caps.addSupportedCatalogId(cid.asSlice())?;
        }

        if (inline_raw := inline_raw_opt) {
            if (inline_raw.len == 0 || inline_raw[0] != '[') return error.CatalogError;
            let inline_items = collectJsonArrayElements(alloc, inline_raw) catch return error.CatalogError;
            defer inline_items.deinit();
            let ii: usize = 0;
            while (ii < inline_items.length()) : (ii += 1) {
                const doc_slice = inline_items.asSlice()[ii];
                let cat = CatalogDescriptor.fromCatalogJson(alloc, doc_slice, version_key, true)?;
                caps.inline_catalogs.push(move cat) catch return error.OutOfMemory;
            }
        }

        return caps;
    }

    /// Reads and validates renderer capabilities from transport metadata JSON.
    /// Conforms to `conformance/agent/renderer_capabilities.yaml`.
    pub static fn readRendererCapabilities(
        alloc: std.mem.Allocator,
        metadata_json: []const u8,
        version: []const u8,
    ): AgentSdkError!RendererCapabilities? {
        const trimmed = trimSlice(metadata_json);
        if (trimmed.len == 0 || std.mem.eql(u8, trimmed, "null")) return null;
        if (trimmed[0] != '{') return error.CatalogError;

        const ver_key = normalizeCapabilitiesVersionKey(version) catch return error.CatalogError;
        const meta_key = if (std.mem.eql(u8, ver_key, "1.0")) "a2uiRendererCapabilities" else "a2uiClientCapabilities";

        const container_opt = findJsonObjectField(trimmed, meta_key) catch return error.CatalogError;
        const container_raw = container_opt ?? return null;
        if (std.mem.eql(u8, container_raw, "null")) return null;
        if (container_raw.len == 0 || container_raw[0] != '{') return error.CatalogError;

        const keyed_opt = findJsonObjectField(container_raw, ver_key) catch return error.CatalogError;
        if (keyed := keyed_opt) {
            if (std.mem.eql(u8, keyed, "null")) return null;
            return CapabilityNegotiator.parseVersionEntry(alloc, keyed, ver_key);
        }

        // v0.8 allows a bare capabilities object directly under `a2uiClientCapabilities`
        if (std.mem.eql(u8, ver_key, "v0.8")) {
            const bare_sup = findJsonObjectField(container_raw, "supportedCatalogIds") catch return error.CatalogError;
            if (bare_sup != null) {
                return CapabilityNegotiator.parseVersionEntry(alloc, container_raw, "v0.8");
            }
        }

        return null;
    }

    /// Resolves active catalogs from agent-registered catalogs and renderer capabilities.
    /// Conforms to `conformance/agent/catalog_resolution.yaml`.
    pub static fn resolveNegotiatedCatalogs(
        alloc: std.mem.Allocator,
        registered: []const CatalogDescriptor,
        caps_opt: RendererCapabilities?,
        accepts_inline_catalogs: bool,
    ): AgentSdkError!NegotiatedCatalogs {
        let base_version: []const u8 = "1.0";
        if (registered.len > 0) {
            base_version = registered[0].protocol_version.asSlice();
        } else if (caps := caps_opt) {
            if (caps.protocol_version.length() > 0) {
                base_version = caps.protocol_version.asSlice();
            }
        }

        let result = NegotiatedCatalogs.init(alloc, base_version)?;
        errdefer result.deinit();

        // Absent capabilities -> activate every registered catalog (empty if none registered)
        if (caps_opt == null) {
            let i: usize = 0;
            while (i < registered.len) : (i += 1) {
                let cloned = registered[i].cloneCatalog(alloc)?;
                result.active_catalogs.push(move cloned) catch return error.OutOfMemory;
            }
            if (result.active_catalogs.length() > 0) {
                result.default_catalog_id.deinit();
                result.default_catalog_id = copyOwnedStr(alloc, result.active_catalogs.asSlice()[0].catalog_id.asSlice())?;
            }
            return result;
        }

        const caps = caps_opt.?;

        // Check protocol version compatibility when agent holds registered catalogs
        if (registered.len > 0 && caps.protocol_version.length() > 0) {
            const reg_key = normalizeCapabilitiesVersionKey(base_version) catch return error.ValidationError;
            const cap_key = normalizeCapabilitiesVersionKey(caps.protocol_version.asSlice()) catch return error.ValidationError;
            if (!std.mem.eql(u8, reg_key, cap_key)) {
                return error.ValidationError;
            }
        }

        // Intersection in renderer preference order (deduplicated)
        let si: usize = 0;
        const sup_ids = caps.supported_catalog_ids.asSlice();
        while (si < sup_ids.len) : (si += 1) {
            const want_id = sup_ids[si].asSlice();
            if (result.hasActiveCatalog(want_id)) continue;
            let ri: usize = 0;
            while (ri < registered.len) : (ri += 1) {
                if (std.mem.eql(u8, registered[ri].catalog_id.asSlice(), want_id)) {
                    let cloned = registered[ri].cloneCatalog(alloc)?;
                    result.active_catalogs.push(move cloned) catch return error.OutOfMemory;
                    break;
                }
            }
        }

        // Append inline catalogs if agent accepts them; drop duplicates in favor of earlier active catalog
        if (accepts_inline_catalogs) {
            let ii: usize = 0;
            const inlines = caps.inline_catalogs.asSlice();
            while (ii < inlines.len) : (ii += 1) {
                const inline_id = inlines[ii].catalog_id.asSlice();
                if (result.hasActiveCatalog(inline_id)) continue;
                let cloned = inlines[ii].cloneCatalog(alloc)?;
                result.active_catalogs.push(move cloned) catch return error.OutOfMemory;
            }
        }

        if (result.active_catalogs.length() == 0) {
            return error.CatalogError;
        }

        result.default_catalog_id.deinit();
        result.default_catalog_id = copyOwnedStr(alloc, result.active_catalogs.asSlice()[0].catalog_id.asSlice())?;
        return result;
    }
}

// ============================================================================
// 3. DirectJsonPromptGenerator (Deterministic LLM System Prompt Builder)
// ============================================================================

pub enum PromptFenceStyle {
    XmlTag,      // <a2ui-json> ... </a2ui-json>
    Separator,   // ---a2ui_JSON---
    FencedCode,  // ```a2ui ... ```
}

pub struct DirectJsonPromptGenerator {
    protocol_version: OwnedStr,
    fence_style: PromptFenceStyle,
    include_schemas: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        protocol_version: []const u8,
        fence_style: PromptFenceStyle,
        include_schemas: bool,
    ): AgentSdkError!DirectJsonPromptGenerator {
        let pv = copyOwnedStr(alloc, if (protocol_version.len > 0) protocol_version else "1.0")?;
        return DirectJsonPromptGenerator{
            protocol_version: move pv,
            fence_style: fence_style,
            include_schemas: include_schemas,
        };
    }

    pub fn generateBaseRules(alloc: std.mem.Allocator): AgentSdkError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "### A2UI Direct JSON Output Rules (Protocol ")?;
        appendRaw(*out, _.protocol_version.asSlice())?;
        appendRaw(*out, ")\n\n")?;
        appendRaw(*out, "- Emit conversational text normally and wrap every A2UI JSON payload block using the required delimiter.\n")?;
        if (_.fence_style == .XmlTag) {
            appendRaw(*out, "- Delimiter: wrap each JSON array or JSONL message block inside `<a2ui-json>` and `</a2ui-json>` tags.\n")?;
        } else if (_.fence_style == .Separator) {
            appendRaw(*out, "- Delimiter: place `---a2ui_JSON---` on its own line before the JSON/JSONL A2UI payload.\n")?;
        } else {
            appendRaw(*out, "- Delimiter: wrap each JSON payload inside a fenced ```a2ui ... ``` code block.\n")?;
        }
        appendRaw(*out, "- Valid envelope messages: `createSurface`, `updateComponents`, `updateDataModel`, `deleteSurface`, `callRendererFunction`.\n")?;
        appendRaw(*out, "- Every message MUST include `\"version\": ")?;
        appendJsonQuoted(*out, _.protocol_version.asSlice())?;
        appendRaw(*out, "` and reference only negotiated catalog components and agent-callable functions.\n")?;
        appendRaw(*out, "- Output strictly valid RFC 8259 JSON without trailing commas or comments.")?;
        return out;
    }

    pub fn generateCatalogInstructions(
        alloc: std.mem.Allocator,
        catalogs: []const CatalogDescriptor,
    ): AgentSdkError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        if (catalogs.len == 0) return out;
        appendRaw(*out, "### Active UI Catalogs\n")?;

        let i: usize = 0;
        while (i < catalogs.len) : (i += 1) {
            const cat = catalogs[i];
            appendRaw(*out, "\n#### Catalog: `")?;
            appendRaw(*out, cat.catalog_id.asSlice())?;
            appendRaw(*out, "` (v")?;
            appendRaw(*out, normalizeProtocolVersionNumber(cat.protocol_version.asSlice()))?;
            appendRaw(*out, ")\n")?;

            // Components allowlist
            appendRaw(*out, "- Allowed Components: ")?;
            const comps = cat.components.asSlice();
            if (comps.len == 0) {
                appendRaw(*out, "(none)\n")?;
            } else {
                let ci: usize = 0;
                while (ci < comps.len) : (ci += 1) {
                    if (ci > 0) appendRaw(*out, ", ")?;
                    appendRaw(*out, comps[ci].name.asSlice())?;
                }
                appendByte(*out, '\n')?;
                if (_.include_schemas) {
                    let si: usize = 0;
                    while (si < comps.len) : (si += 1) {
                        if (comps[si].schema_json.length() > 0) {
                            appendRaw(*out, "  - `")?;
                            appendRaw(*out, comps[si].name.asSlice())?;
                            appendRaw(*out, "`: ")?;
                            appendRaw(*out, comps[si].schema_json.asSlice())?;
                            appendByte(*out, '\n')?;
                        }
                    }
                }
            }

            // Agent-callable functions only
            let callable_count: usize = 0;
            const funcs = cat.functions.asSlice();
            let fi: usize = 0;
            while (fi < funcs.len) : (fi += 1) {
                if (funcs[fi].isAgentCallable()) callable_count += 1;
            }
            appendRaw(*out, "- Agent-Callable Functions: ")?;
            if (callable_count == 0) {
                appendRaw(*out, "(none)\n")?;
            } else {
                let emitted: usize = 0;
                let fk: usize = 0;
                while (fk < funcs.len) : (fk += 1) {
                    if (!funcs[fk].isAgentCallable()) continue;
                    if (emitted > 0) appendRaw(*out, ", ")?;
                    appendRaw(*out, funcs[fk].name.asSlice())?;
                    emitted += 1;
                }
                appendByte(*out, '\n')?;
            }
        }
        return out;
    }

    pub fn generateExamples(
        alloc: std.mem.Allocator,
        example_payloads: []const []const u8,
    ): AgentSdkError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();
        if (example_payloads.len == 0) return out;

        appendRaw(*out, EXAMPLES_HEADING)?;
        let i: usize = 0;
        while (i < example_payloads.len) : (i += 1) {
            if (i > 0) appendRaw(*out, "\n\n")?;
            if (_.fence_style == .XmlTag) {
                appendRaw(*out, DEFAULT_OPEN_TAG)?;
                appendByte(*out, '\n')?;
                appendRaw(*out, example_payloads[i])?;
                appendByte(*out, '\n')?;
                appendRaw(*out, DEFAULT_CLOSE_TAG)?;
            } else if (_.fence_style == .Separator) {
                appendRaw(*out, LEGACY_SEPARATOR)?;
                appendByte(*out, '\n')?;
                appendRaw(*out, example_payloads[i])?;
            } else {
                appendRaw(*out, FENCED_OPEN_TAG)?;
                appendByte(*out, '\n')?;
                appendRaw(*out, example_payloads[i])?;
                appendByte(*out, '\n')?;
                appendRaw(*out, FENCED_CLOSE_TAG)?;
            }
        }
        return out;
    }

    pub fn generate(
        alloc: std.mem.Allocator,
        catalogs: []const CatalogDescriptor,
        example_payloads: []const []const u8,
    ): AgentSdkError!OwnedStr {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();

        let base = _.generateBaseRules(alloc)?;
        defer base.deinit();
        appendRaw(*out, base.asSlice())?;

        let cat_inst = _.generateCatalogInstructions(alloc, catalogs)?;
        defer cat_inst.deinit();
        if (cat_inst.length() > 0) {
            appendRaw(*out, "\n\n")?;
            appendRaw(*out, cat_inst.asSlice())?;
        }

        let ex = _.generateExamples(alloc, example_payloads)?;
        defer ex.deinit();
        if (ex.length() > 0) {
            appendRaw(*out, "\n\n")?;
            appendRaw(*out, ex.asSlice())?;
        }

        return out;
    }

    pub fn deinit(*_) {
        _.protocol_version.deinit();
    }

    ~init() {
        _.deinit();
    }
}

// ============================================================================
// 4. DirectJsonStreamParser (Incremental TextPart / A2uiPart Stream Splitter)
// ============================================================================

pub enum StreamPartKind {
    Text,
    A2ui,
    Error,
}

pub struct StreamResponsePart {
    kind: StreamPartKind,
    content: OwnedStr,
    is_final: bool,

    pub static fn textPart(alloc: std.mem.Allocator, text: []const u8, is_final: bool): AgentSdkError!StreamResponsePart {
        let c = copyOwnedStr(alloc, text)?;
        return StreamResponsePart{
            kind: .Text,
            content: move c,
            is_final: is_final,
        };
    }

    pub static fn a2uiPart(alloc: std.mem.Allocator, json_obj: []const u8, is_final: bool): AgentSdkError!StreamResponsePart {
        let c = copyOwnedStr(alloc, json_obj)?;
        return StreamResponsePart{
            kind: .A2ui,
            content: move c,
            is_final: is_final,
        };
    }

    pub static fn errorPart(alloc: std.mem.Allocator, msg: []const u8): AgentSdkError!StreamResponsePart {
        let c = copyOwnedStr(alloc, msg)?;
        return StreamResponsePart{
            kind: .Error,
            content: move c,
            is_final: true,
        };
    }

    pub fn deinit(*_) {
        _.content.deinit();
    }

    ~init() {
        _.deinit();
    }
}

enum ActiveBlockMode {
    None,
    XmlTag,
    FencedA2ui,
    LegacySeparator,
}

struct OpenTagHit {
    pos: usize,
    tag_len: usize,
    mode: ActiveBlockMode,
}

/// Incremental LLM response stream parser that losslessly splits conversational `TextPart`
/// and complete A2UI JSON object `A2uiPart` payloads across arbitrary chunk boundaries.
pub struct DirectJsonStreamParser {
    alloc: std.mem.Allocator,
    mode: ActiveBlockMode,
    text_buf: OwnedStr,
    payload_buf: OwnedStr,
    obj_buf: OwnedStr,
    brace_depth: usize,
    in_string: bool,
    escaped: bool,
    finished: bool,

    pub static fn init(alloc: std.mem.Allocator): DirectJsonStreamParser {
        return DirectJsonStreamParser{
            alloc: alloc,
            mode: .None,
            text_buf: OwnedStr.init(alloc),
            payload_buf: OwnedStr.init(alloc),
            obj_buf: OwnedStr.init(alloc),
            brace_depth: 0,
            in_string: false,
            escaped: false,
            finished: false,
        };
    }

    pub fn isInBlock(): bool {
        return _.mode != .None && !_.finished;
    }

    fn flushText(
        *_,
        raw_text: []const u8,
        out_parts: *ManagedVec<StreamResponsePart>,
    ): AgentSdkError!void {
        if (raw_text.len == 0) return;
        let part = StreamResponsePart.textPart(_.alloc, raw_text, true)?;
        out_parts.push(move part) catch return error.OutOfMemory;
    }

    fn feedJsonByte(
        *_,
        ch: u8,
        out_parts: *ManagedVec<StreamResponsePart>,
    ): AgentSdkError!void {
        if (_.brace_depth == 0) {
            if (ch == '{') {
                _.obj_buf.clearRetainingCapacity();
                appendByte(*_.obj_buf, ch)?;
                _.brace_depth = 1;
                _.in_string = false;
                _.escaped = false;
            }
            // Ignore outer array brackets '[', ']', commas, and whitespace between JSON objects
            return;
        }

        appendByte(*_.obj_buf, ch)?;
        if (_.in_string) {
            if (_.escaped) {
                _.escaped = false;
            } else if (ch == '\\') {
                _.escaped = true;
            } else if (ch == '"') {
                _.in_string = false;
            }
            return;
        }

        if (ch == '"') {
            _.in_string = true;
        } else if (ch == '{') {
            _.brace_depth += 1;
        } else if (ch == '}') {
            _.brace_depth -= 1;
            if (_.brace_depth == 0) {
                let part = StreamResponsePart.a2uiPart(_.alloc, _.obj_buf.asSlice(), true)?;
                out_parts.push(move part) catch return error.OutOfMemory;
                _.obj_buf.clearRetainingCapacity();
            }
        }
    }

    /// Returns the length of the longest suffix of `buf` that is a strict prefix of any open delimiter.
    static fn trailingOpenPrefixLen(buf: []const u8): usize {
        let best: usize = 0;
        const tags: [3][]const u8 = [DEFAULT_OPEN_TAG, LEGACY_SEPARATOR, FENCED_OPEN_TAG];
        let ti: usize = 0;
        while (ti < tags.len) : (ti += 1) {
            const tag = tags[ti];
            const max_k = if (buf.len < tag.len - 1) buf.len else tag.len - 1;
            let k: usize = max_k;
            while (k > best) : (k -= 1) {
                if (std.mem.eql(u8, buf[buf.len - k ..], tag[0..k])) {
                    best = k;
                    break;
                }
            }
        }
        return best;
    }

    static fn findEarliestOpenTag(buf: []const u8): OpenTagHit? {
        let found = false;
        let best_pos: usize = 0;
        let best_len: usize = 0;
        let best_mode: ActiveBlockMode = .None;

        if (p1 := std.mem.indexOf(u8, buf, DEFAULT_OPEN_TAG)) {
            found = true;
            best_pos = p1;
            best_len = DEFAULT_OPEN_TAG.len;
            best_mode = .XmlTag;
        }
        if (p2 := std.mem.indexOf(u8, buf, LEGACY_SEPARATOR)) {
            if (!found || p2 < best_pos) {
                found = true;
                best_pos = p2;
                best_len = LEGACY_SEPARATOR.len;
                best_mode = .LegacySeparator;
            }
        }
        if (p3 := std.mem.indexOf(u8, buf, FENCED_OPEN_TAG)) {
            if (!found || p3 < best_pos) {
                found = true;
                best_pos = p3;
                best_len = FENCED_OPEN_TAG.len;
                best_mode = .FencedA2ui;
            }
        }

        if (!found) return null;
        return OpenTagHit{ pos: best_pos, tag_len: best_len, mode: best_mode };
    }

    static fn closeTagForMode(mode: ActiveBlockMode): []const u8 {
        if (mode == .XmlTag) return DEFAULT_CLOSE_TAG;
        if (mode == .FencedA2ui) return FENCED_CLOSE_TAG;
        return "";
    }

    static fn trailingClosePrefixLen(buf: []const u8, close_tag: []const u8): usize {
        if (close_tag.len <= 1) return 0;
        const max_k = if (buf.len < close_tag.len - 1) buf.len else close_tag.len - 1;
        let k = max_k;
        while (k > 0) : (k -= 1) {
            if (std.mem.eql(u8, buf[buf.len - k ..], close_tag[0..k])) {
                return k;
            }
        }
        return 0;
    }

    fn processBuffers(*_, out_parts: *ManagedVec<StreamResponsePart>): AgentSdkError!void {
        while (true) {
            if (_.mode == .None) {
                const slice = _.text_buf.asSlice();
                if (slice.len == 0) break;

                if (hit := DirectJsonStreamParser.findEarliestOpenTag(slice)) {
                    if (hit.pos > 0) {
                        _.flushText(slice[0..hit.pos], out_parts)?;
                    }
                    const rest_start = hit.pos + hit.tag_len;
                    let rem = copyOwnedStr(_.alloc, slice[rest_start..])?;
                    defer rem.deinit();
                    _.text_buf.clearRetainingCapacity();
                    _.mode = hit.mode;
                    _.brace_depth = 0;
                    _.in_string = false;
                    _.escaped = false;
                    _.obj_buf.clearRetainingCapacity();
                    appendRaw(*_.payload_buf, rem.asSlice())?;
                    continue;
                }

                const hold = DirectJsonStreamParser.trailingOpenPrefixLen(slice);
                const safe_len = slice.len - hold;
                if (safe_len > 0) {
                    _.flushText(slice[0..safe_len], out_parts)?;
                    let tail = copyOwnedStr(_.alloc, slice[safe_len..])?;
                    defer tail.deinit();
                    _.text_buf.clearRetainingCapacity();
                    appendRaw(*_.text_buf, tail.asSlice())?;
                }
                break;
            } else {
                const p_slice = _.payload_buf.asSlice();
                if (p_slice.len == 0) break;

                const close_tag = DirectJsonStreamParser.closeTagForMode(_.mode);
                if (close_tag.len == 0) {
                    // LegacySeparator mode: stream JSON objects until finish()
                    let i: usize = 0;
                    while (i < p_slice.len) : (i += 1) {
                        _.feedJsonByte(p_slice[i], out_parts)?;
                    }
                    _.payload_buf.clearRetainingCapacity();
                    break;
                }

                // Scan for close tag only outside JSON string literals
                let close_pos_opt: usize? = null;
                let scan_idx: usize = 0;
                let tmp_in_str = _.in_string;
                let tmp_esc = _.escaped;
                while (scan_idx < p_slice.len) : (scan_idx += 1) {
                    if (!tmp_in_str && p_slice.len - scan_idx >= close_tag.len &&
                        std.mem.eql(u8, p_slice[scan_idx .. scan_idx + close_tag.len], close_tag))
                    {
                        close_pos_opt = scan_idx;
                        break;
                    }
                    const ch = p_slice[scan_idx];
                    if (tmp_in_str) {
                        if (tmp_esc) {
                            tmp_esc = false;
                        } else if (ch == '\\') {
                            tmp_esc = true;
                        } else if (ch == '"') {
                            tmp_in_str = false;
                        }
                    } else if (ch == '"') {
                        tmp_in_str = true;
                    }
                }

                if (close_pos := close_pos_opt) {
                    let i: usize = 0;
                    while (i < close_pos) : (i += 1) {
                        _.feedJsonByte(p_slice[i], out_parts)?;
                    }
                    if (_.brace_depth > 0) {
                        let err_part = StreamResponsePart.errorPart(_.alloc, "Unbalanced JSON object before closing A2UI tag")?;
                        out_parts.push(move err_part) catch return error.OutOfMemory;
                        _.brace_depth = 0;
                        _.obj_buf.clearRetainingCapacity();
                    }
                    const after_close = close_pos + close_tag.len;
                    let rem = copyOwnedStr(_.alloc, p_slice[after_close..])?;
                    defer rem.deinit();
                    _.payload_buf.clearRetainingCapacity();
                    _.mode = .None;
                    appendRaw(*_.text_buf, rem.asSlice())?;
                    continue;
                }

                const hold = DirectJsonStreamParser.trailingClosePrefixLen(p_slice, close_tag);
                const safe_len = p_slice.len - hold;
                if (safe_len > 0) {
                    let i: usize = 0;
                    while (i < safe_len) : (i += 1) {
                        _.feedJsonByte(p_slice[i], out_parts)?;
                    }
                    let tail = copyOwnedStr(_.alloc, p_slice[safe_len..])?;
                    defer tail.deinit();
                    _.payload_buf.clearRetainingCapacity();
                    appendRaw(*_.payload_buf, tail.asSlice())?;
                }
                break;
            }
        }
    }

    /// Feeds an incremental LLM token chunk into the parser and appends ready parts to `out_parts`.
    pub fn pushChunk(*_, chunk: []const u8, out_parts: *ManagedVec<StreamResponsePart>): AgentSdkError!void {
        if (_.finished || chunk.len == 0) return;
        if (_.mode == .None) {
            appendRaw(*_.text_buf, chunk)?;
        } else {
            appendRaw(*_.payload_buf, chunk)?;
        }
        _.processBuffers(out_parts)?;
    }

    /// Finalizes the stream, flushing held-back text and reporting unclosed blocks as `Error` parts.
    pub fn finish(*_, out_parts: *ManagedVec<StreamResponsePart>): AgentSdkError!void {
        if (_.finished) return;
        _.finished = true;

        if (_.mode == .None) {
            if (_.text_buf.length() > 0) {
                _.flushText(_.text_buf.asSlice(), out_parts)?;
                _.text_buf.clearRetainingCapacity();
            }
            return;
        }

        // Flush remaining payload bytes
        const p_slice = _.payload_buf.asSlice();
        let i: usize = 0;
        while (i < p_slice.len) : (i += 1) {
            _.feedJsonByte(p_slice[i], out_parts)?;
        }
        _.payload_buf.clearRetainingCapacity();

        if (_.mode == .XmlTag || _.mode == .FencedA2ui) {
            let err_part = StreamResponsePart.errorPart(_.alloc, "Unclosed A2UI block at end of stream")?;
            out_parts.push(move err_part) catch return error.OutOfMemory;
        } else if (_.brace_depth > 0) {
            let err_part = StreamResponsePart.errorPart(_.alloc, "Truncated JSON object at end of A2UI stream")?;
            out_parts.push(move err_part) catch return error.OutOfMemory;
        }
        _.mode = .None;
        _.brace_depth = 0;
        _.obj_buf.clearRetainingCapacity();
    }

    /// Convenience one-shot parser for complete LLM responses.
    pub static fn parseAll(
        alloc: std.mem.Allocator,
        full_text: []const u8,
    ): AgentSdkError!ManagedVec<StreamResponsePart> {
        let parts = ManagedVec<StreamResponsePart>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < parts.length()) : (i += 1) {
                if (ptr := parts.atMut(i)) ptr.deinit();
            }
            parts.deinit();
        }
        let parser = DirectJsonStreamParser.init(alloc);
        defer parser.deinit();
        parser.pushChunk(full_text, *parts)?;
        parser.finish(*parts)?;
        return parts;
    }

    pub fn deinit(*_) {
        _.text_buf.deinit();
        _.payload_buf.deinit();
        _.obj_buf.deinit();
    }

    ~init() {
        _.deinit();
    }
}
