// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — specification/v1_0/json/{agent_to_renderer,renderer_to_agent,common_types}.json
// @agent/a2ui/protocol — Pure-CP, Zero-FFI, Strict-RAII A2UI v1.0 (v0.9-compatible) wire protocol & JSON/JSONL codec.

const std = @import("std");
import { OwnedStr, ManagedVec } from "cap:col";

pub const A2UI_SPEC_VERSION: []const u8 = "1.0";
pub const BASIC_V1_CATALOG_ID: []const u8 = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
pub const MCP_V1_CATALOG_ID: []const u8 = "https://a2ui.org/specification/v1_0/catalogs/mcp/catalog.json";

pub err A2uiProtocolError {
    OutOfMemory,
    InvalidJson,
    MissingField,
    InvalidFieldType,
    UnsupportedVersion,
    UnknownMessageKind,
    InvalidComponent,
}

// ============================================================================
// 1. Protocol Version & Message Kind Enums
// ============================================================================

pub enum A2uiVersion: u8 {
    V0_8 = 0,
    V0_9 = 1,
    V0_9_1 = 2,
    V1_0 = 3,

    fn asString(): []const u8 {
        return switch (_) {
            .V0_8 => "0.8",
            .V0_9 => "0.9",
            .V0_9_1 => "0.9.1",
            .V1_0 => "1.0",
        };
    }

    fn isLegacy(): bool {
        return _ != .V1_0;
    }

    static fn fromString(raw: []const u8): A2uiVersion? {
        const s = if (raw.len > 0 && (raw[0] == 'v' || raw[0] == 'V')) raw[1..] else raw;
        if (std.mem.eql(u8, s, "0.8")) return .V0_8;
        if (std.mem.eql(u8, s, "0.9")) return .V0_9;
        if (std.mem.eql(u8, s, "0.9.1")) return .V0_9_1;
        if (std.mem.eql(u8, s, "1.0")) return .V1_0;
        return null;
    }
}

pub enum AgentToRendererKind: u8 {
    CreateSurface = 0,
    UpdateComponents = 1,
    UpdateDataModel = 2,
    DeleteSurface = 3,
    CallRendererFunction = 4,
    AgentFunctionResponse = 5,

    fn asWireName(): []const u8 {
        return switch (_) {
            .CreateSurface => "createSurface",
            .UpdateComponents => "updateComponents",
            .UpdateDataModel => "updateDataModel",
            .DeleteSurface => "deleteSurface",
            .CallRendererFunction => "callRendererFunction",
            .AgentFunctionResponse => "agentFunctionResponse",
        };
    }

    static fn fromWireName(wire: []const u8): AgentToRendererKind? {
        if (std.mem.eql(u8, wire, "createSurface") || std.mem.eql(u8, wire, "beginRendering")) return .CreateSurface;
        if (std.mem.eql(u8, wire, "updateComponents") || std.mem.eql(u8, wire, "surfaceUpdate")) return .UpdateComponents;
        if (std.mem.eql(u8, wire, "updateDataModel") || std.mem.eql(u8, wire, "dataModelUpdate")) return .UpdateDataModel;
        if (std.mem.eql(u8, wire, "deleteSurface")) return .DeleteSurface;
        if (std.mem.eql(u8, wire, "callRendererFunction")) return .CallRendererFunction;
        if (std.mem.eql(u8, wire, "agentFunctionResponse")) return .AgentFunctionResponse;
        return null;
    }
}

pub enum RendererToAgentKind: u8 {
    Action = 0,
    CallAgentFunction = 1,
    RendererFunctionResponse = 2,
    Error = 3,

    fn asWireName(): []const u8 {
        return switch (_) {
            .Action => "action",
            .CallAgentFunction => "callAgentFunction",
            .RendererFunctionResponse => "rendererFunctionResponse",
            .Error => "error",
        };
    }

    static fn fromWireName(wire: []const u8): RendererToAgentKind? {
        if (std.mem.eql(u8, wire, "action") || std.mem.eql(u8, wire, "userAction")) return .Action;
        if (std.mem.eql(u8, wire, "callAgentFunction")) return .CallAgentFunction;
        if (std.mem.eql(u8, wire, "rendererFunctionResponse")) return .RendererFunctionResponse;
        if (std.mem.eql(u8, wire, "error")) return .Error;
        return null;
    }
}

// ============================================================================
// 2. Strongly-Typed Wire Structures (Strict-RAII)
// ============================================================================

pub struct PropEntry {
    pub key: OwnedStr,
    pub raw_value: OwnedStr,
    pub is_string: bool = false,
    pub str_value: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): PropEntry {
        return PropEntry{
            key: OwnedStr.init(alloc),
            raw_value: OwnedStr.init(alloc),
            is_string: false,
            str_value: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.key.~init();
        _.raw_value.~init();
        _.str_value.~init();
    }
}

pub struct ComponentNode {
    pub id: OwnedStr,
    pub component: OwnedStr,
    pub catalog_id: OwnedStr,
    pub raw_json: OwnedStr,
    pub props: ManagedVec<PropEntry>,
    pub child_refs: ManagedVec<OwnedStr>,

    pub static fn init(alloc: std.mem.Allocator): ComponentNode {
        return ComponentNode{
            id: OwnedStr.init(alloc),
            component: OwnedStr.init(alloc),
            catalog_id: OwnedStr.init(alloc),
            raw_json: OwnedStr.init(alloc),
            props: ManagedVec<PropEntry>.init(alloc),
            child_refs: ManagedVec<OwnedStr>.init(alloc),
        };
    }

    pub fn getProp(key: []const u8): (*const PropEntry)? {
        const items = _.props.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].key.asSlice(), key)) {
                return &items[i];
            }
        }
        return null;
    }

    pub fn hasProp(key: []const u8): bool {
        return _.getProp(key) != null;
    }

    pub fn getStringProp(key: []const u8): ([]const u8)? {
        if (p := _.getProp(key)) {
            if (p.is_string) return p.str_value.asSlice();
        }
        return null;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.props.len) : (i += 1) {
            _.props.items[i].~init();
        }
        _.props.~init();
        let j: usize = 0;
        while (j < _.child_refs.len) : (j += 1) {
            _.child_refs.items[j].~init();
        }
        _.child_refs.~init();
        _.id.~init();
        _.component.~init();
        _.catalog_id.~init();
        _.raw_json.~init();
    }
}

pub struct FunctionCallSpec {
    pub call: OwnedStr,
    pub catalog_id: OwnedStr,
    pub args_json: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): FunctionCallSpec {
        return FunctionCallSpec{
            call: OwnedStr.init(alloc),
            catalog_id: OwnedStr.init(alloc),
            args_json: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.call.~init();
        _.catalog_id.~init();
        _.args_json.~init();
    }
}

pub struct FunctionErrorSpec {
    pub has_error: bool = false,
    pub code: OwnedStr,
    pub message: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): FunctionErrorSpec {
        return FunctionErrorSpec{
            has_error: false,
            code: OwnedStr.init(alloc),
            message: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.code.~init();
        _.message.~init();
    }
}

pub struct FunctionResponseSpec {
    pub function_call_id: OwnedStr,
    pub has_value: bool = false,
    pub value_json: OwnedStr,
    pub err_spec: FunctionErrorSpec,

    pub static fn init(alloc: std.mem.Allocator): FunctionResponseSpec {
        return FunctionResponseSpec{
            function_call_id: OwnedStr.init(alloc),
            has_value: false,
            value_json: OwnedStr.init(alloc),
            err_spec: FunctionErrorSpec.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.function_call_id.~init();
        _.value_json.~init();
        _.err_spec.~init();
    }
}

pub struct CreateSurfacePayload {
    pub surface_id: OwnedStr,
    pub catalog_id: OwnedStr,
    pub send_data_model: bool = false,
    pub components: ManagedVec<ComponentNode>,
    pub has_data_model: bool = false,
    pub data_model_json: OwnedStr,
    pub has_metadata: bool = false,
    pub metadata_json: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): CreateSurfacePayload {
        return CreateSurfacePayload{
            surface_id: OwnedStr.init(alloc),
            catalog_id: OwnedStr.init(alloc),
            send_data_model: false,
            components: ManagedVec<ComponentNode>.init(alloc),
            has_data_model: false,
            data_model_json: OwnedStr.init(alloc),
            has_metadata: false,
            metadata_json: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.components.len) : (i += 1) {
            _.components.items[i].~init();
        }
        _.components.~init();
        _.surface_id.~init();
        _.catalog_id.~init();
        _.data_model_json.~init();
        _.metadata_json.~init();
    }
}

pub struct UpdateComponentsPayload {
    pub surface_id: OwnedStr,
    pub components: ManagedVec<ComponentNode>,

    pub static fn init(alloc: std.mem.Allocator): UpdateComponentsPayload {
        return UpdateComponentsPayload{
            surface_id: OwnedStr.init(alloc),
            components: ManagedVec<ComponentNode>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.components.len) : (i += 1) {
            _.components.items[i].~init();
        }
        _.components.~init();
        _.surface_id.~init();
    }
}

pub struct UpdateDataModelPayload {
    pub surface_id: OwnedStr,
    pub path: OwnedStr,
    pub value_json: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): UpdateDataModelPayload {
        return UpdateDataModelPayload{
            surface_id: OwnedStr.init(alloc),
            path: OwnedStr.init(alloc),
            value_json: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.surface_id.~init();
        _.path.~init();
        _.value_json.~init();
    }
}

pub struct DeleteSurfacePayload {
    pub surface_id: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): DeleteSurfacePayload {
        return DeleteSurfacePayload{
            surface_id: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.surface_id.~init();
    }
}

pub struct CallRendererFunctionPayload {
    pub surface_id: OwnedStr,
    pub function_call_id: OwnedStr,
    pub call_function: FunctionCallSpec,

    pub static fn init(alloc: std.mem.Allocator): CallRendererFunctionPayload {
        return CallRendererFunctionPayload{
            surface_id: OwnedStr.init(alloc),
            function_call_id: OwnedStr.init(alloc),
            call_function: FunctionCallSpec.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.surface_id.~init();
        _.function_call_id.~init();
        _.call_function.~init();
    }
}

pub struct AgentToRendererMessage {
    pub version: A2uiVersion = .V1_0,
    pub kind: AgentToRendererKind = .CreateSurface,
    pub create_surface: CreateSurfacePayload,
    pub update_components: UpdateComponentsPayload,
    pub update_data_model: UpdateDataModelPayload,
    pub delete_surface: DeleteSurfacePayload,
    pub call_renderer_function: CallRendererFunctionPayload,
    pub agent_function_response: FunctionResponseSpec,

    pub static fn init(alloc: std.mem.Allocator, kind: AgentToRendererKind): AgentToRendererMessage {
        return AgentToRendererMessage{
            version: .V1_0,
            kind: kind,
            create_surface: CreateSurfacePayload.init(alloc),
            update_components: UpdateComponentsPayload.init(alloc),
            update_data_model: UpdateDataModelPayload.init(alloc),
            delete_surface: DeleteSurfacePayload.init(alloc),
            call_renderer_function: CallRendererFunctionPayload.init(alloc),
            agent_function_response: FunctionResponseSpec.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.create_surface.~init();
        _.update_components.~init();
        _.update_data_model.~init();
        _.delete_surface.~init();
        _.call_renderer_function.~init();
        _.agent_function_response.~init();
    }
}

pub struct ActionPayload {
    pub name: OwnedStr,
    pub user_message: OwnedStr,
    pub surface_id: OwnedStr,
    pub source_component_id: OwnedStr,
    pub catalog_id: OwnedStr,
    pub timestamp: OwnedStr,
    pub context_json: OwnedStr,
    pub has_metadata: bool = false,
    pub metadata_json: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): ActionPayload {
        return ActionPayload{
            name: OwnedStr.init(alloc),
            user_message: OwnedStr.init(alloc),
            surface_id: OwnedStr.init(alloc),
            source_component_id: OwnedStr.init(alloc),
            catalog_id: OwnedStr.init(alloc),
            timestamp: OwnedStr.init(alloc),
            context_json: OwnedStr.init(alloc),
            has_metadata: false,
            metadata_json: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.name.~init();
        _.user_message.~init();
        _.surface_id.~init();
        _.source_component_id.~init();
        _.catalog_id.~init();
        _.timestamp.~init();
        _.context_json.~init();
        _.metadata_json.~init();
    }
}

pub struct CallAgentFunctionPayload {
    pub surface_id: OwnedStr,
    pub function_call_id: OwnedStr,
    pub call_function: FunctionCallSpec,

    pub static fn init(alloc: std.mem.Allocator): CallAgentFunctionPayload {
        return CallAgentFunctionPayload{
            surface_id: OwnedStr.init(alloc),
            function_call_id: OwnedStr.init(alloc),
            call_function: FunctionCallSpec.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.surface_id.~init();
        _.function_call_id.~init();
        _.call_function.~init();
    }
}

pub struct RendererErrorPayload {
    pub code: OwnedStr,
    pub message: OwnedStr,
    pub surface_id: OwnedStr,
    pub path: OwnedStr,
    pub function_call_id: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator): RendererErrorPayload {
        return RendererErrorPayload{
            code: OwnedStr.init(alloc),
            message: OwnedStr.init(alloc),
            surface_id: OwnedStr.init(alloc),
            path: OwnedStr.init(alloc),
            function_call_id: OwnedStr.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.code.~init();
        _.message.~init();
        _.surface_id.~init();
        _.path.~init();
        _.function_call_id.~init();
    }
}

pub struct RendererToAgentMessage {
    pub version: A2uiVersion = .V1_0,
    pub kind: RendererToAgentKind = .Action,
    pub action: ActionPayload,
    pub call_agent_function: CallAgentFunctionPayload,
    pub renderer_function_response: FunctionResponseSpec,
    pub err_payload: RendererErrorPayload,

    pub static fn init(alloc: std.mem.Allocator, kind: RendererToAgentKind): RendererToAgentMessage {
        return RendererToAgentMessage{
            version: .V1_0,
            kind: kind,
            action: ActionPayload.init(alloc),
            call_agent_function: CallAgentFunctionPayload.init(alloc),
            renderer_function_response: FunctionResponseSpec.init(alloc),
            err_payload: RendererErrorPayload.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.action.~init();
        _.call_agent_function.~init();
        _.renderer_function_response.~init();
        _.err_payload.~init();
    }
}

// ============================================================================
// 3. Low-Level Safe JSON Scanner & Escaper (Zero Raw Alloc)
// ============================================================================

fn setOwned(dst: *OwnedStr, src: []const u8): A2uiProtocolError!void {
    dst.clear();
    dst.appendSlice(src) catch return A2uiProtocolError.OutOfMemory;
}

pub fn appendJsonString(out: *OwnedStr, s: []const u8): A2uiProtocolError!void {
    out.appendByte('"') catch return A2uiProtocolError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice("\\\"") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice("\\\\") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch == 0x08) {
            out.appendSlice("\\b") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch == 0x0c) {
            out.appendSlice("\\f") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice("\\r") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice("\\t") catch return A2uiProtocolError.OutOfMemory;
        } else if (ch < 0x20) {
            const hex = "0123456789abcdef";
            out.appendSlice("\\u00") catch return A2uiProtocolError.OutOfMemory;
            out.appendByte(hex[(ch >> 4) & 0x0f]) catch return A2uiProtocolError.OutOfMemory;
            out.appendByte(hex[ch & 0x0f]) catch return A2uiProtocolError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return A2uiProtocolError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return A2uiProtocolError.OutOfMemory;
}

fn skipWs(src: []const u8, pos: usize): usize {
    let i = pos;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
    }
    return i;
}

fn hexDigitVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn appendUtf8Codepoint(out: *OwnedStr, cp: u21): A2uiProtocolError!void {
    if (cp < 0x80) {
        out.appendByte(cp as u8) catch return A2uiProtocolError.OutOfMemory;
    } else if (cp < 0x800) {
        out.appendByte((0xC0 | ((cp >> 6) & 0x1F)) as u8) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return A2uiProtocolError.OutOfMemory;
    } else if (cp < 0x10000) {
        out.appendByte((0xE0 | ((cp >> 12) & 0x0F)) as u8) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return A2uiProtocolError.OutOfMemory;
    } else {
        out.appendByte((0xF0 | ((cp >> 18) & 0x07)) as u8) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return A2uiProtocolError.OutOfMemory;
    }
}

fn parseJsonStringInto(src: []const u8, start_pos: usize, out: *OwnedStr): A2uiProtocolError!usize {
    if (start_pos >= src.len || src[start_pos] != '"') return A2uiProtocolError.InvalidJson;
    out.clear();
    let i = start_pos + 1;
    while (i < src.len) {
        const c = src[i];
        if (c == '"') {
            return i + 1;
        }
        if (c == '\\') {
            i += 1;
            if (i >= src.len) return A2uiProtocolError.InvalidJson;
            const esc = src[i];
            if (esc == '"') {
                out.appendByte('"') catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == '\\') {
                out.appendByte('\\') catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == '/') {
                out.appendByte('/') catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == 'b') {
                out.appendByte(0x08) catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == 'f') {
                out.appendByte(0x0c) catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == 'n') {
                out.appendByte('\n') catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == 'r') {
                out.appendByte('\r') catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == 't') {
                out.appendByte('\t') catch return A2uiProtocolError.OutOfMemory;
                i += 1;
            } else if (esc == 'u') {
                if (i + 4 >= src.len) return A2uiProtocolError.InvalidJson;
                const d0 = hexDigitVal(src[i + 1]) orelse return A2uiProtocolError.InvalidJson;
                const d1 = hexDigitVal(src[i + 2]) orelse return A2uiProtocolError.InvalidJson;
                const d2 = hexDigitVal(src[i + 3]) orelse return A2uiProtocolError.InvalidJson;
                const d3 = hexDigitVal(src[i + 4]) orelse return A2uiProtocolError.InvalidJson;
                const cp: u21 = ((d0 as u21) << 12) | ((d1 as u21) << 8) | ((d2 as u21) << 4) | (d3 as u21);
                appendUtf8Codepoint(out, cp)?;
                i += 5;
            } else {
                return A2uiProtocolError.InvalidJson;
            }
        } else {
            if (c < 0x20) return A2uiProtocolError.InvalidJson;
            out.appendByte(c) catch return A2uiProtocolError.OutOfMemory;
            i += 1;
        }
    }
    return A2uiProtocolError.InvalidJson;
}

fn scanJsonStringEnd(src: []const u8, start_pos: usize): A2uiProtocolError!usize {
    if (start_pos >= src.len || src[start_pos] != '"') return A2uiProtocolError.InvalidJson;
    let i = start_pos + 1;
    while (i < src.len) {
        const c = src[i];
        if (c == '"') return i + 1;
        if (c == '\\') {
            i += 2;
            if (i > src.len) return A2uiProtocolError.InvalidJson;
        } else {
            if (c < 0x20) return A2uiProtocolError.InvalidJson;
            i += 1;
        }
    }
    return A2uiProtocolError.InvalidJson;
}

fn scanJsonValueEnd(src: []const u8, start_pos: usize, depth: usize): A2uiProtocolError!usize {
    if (depth > 64) return A2uiProtocolError.InvalidJson;
    const p = skipWs(src, start_pos);
    if (p >= src.len) return A2uiProtocolError.InvalidJson;
    const c = src[p];
    if (c == '"') {
        return scanJsonStringEnd(src, p);
    }
    if (c == '{') {
        let i = skipWs(src, p + 1);
        if (i < src.len && src[i] == '}') return i + 1;
        while (i < src.len) {
            i = skipWs(src, i);
            if (i >= src.len || src[i] != '"') return A2uiProtocolError.InvalidJson;
            i = scanJsonStringEnd(src, i)?;
            i = skipWs(src, i);
            if (i >= src.len || src[i] != ':') return A2uiProtocolError.InvalidJson;
            i = scanJsonValueEnd(src, i + 1, depth + 1)?;
            i = skipWs(src, i);
            if (i >= src.len) return A2uiProtocolError.InvalidJson;
            if (src[i] == '}') return i + 1;
            if (src[i] != ',') return A2uiProtocolError.InvalidJson;
            i += 1;
        }
        return A2uiProtocolError.InvalidJson;
    }
    if (c == '[') {
        let i = skipWs(src, p + 1);
        if (i < src.len && src[i] == ']') return i + 1;
        while (i < src.len) {
            i = scanJsonValueEnd(src, i, depth + 1)?;
            i = skipWs(src, i);
            if (i >= src.len) return A2uiProtocolError.InvalidJson;
            if (src[i] == ']') return i + 1;
            if (src[i] != ',') return A2uiProtocolError.InvalidJson;
            i += 1;
        }
        return A2uiProtocolError.InvalidJson;
    }
    if (c == 't') {
        if (p + 4 <= src.len && std.mem.eql(u8, src[p .. p + 4], "true")) return p + 4;
        return A2uiProtocolError.InvalidJson;
    }
    if (c == 'f') {
        if (p + 5 <= src.len && std.mem.eql(u8, src[p .. p + 5], "false")) return p + 5;
        return A2uiProtocolError.InvalidJson;
    }
    if (c == 'n') {
        if (p + 4 <= src.len && std.mem.eql(u8, src[p .. p + 4], "null")) return p + 4;
        return A2uiProtocolError.InvalidJson;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        let i = p;
        if (src[i] == '-') i += 1;
        if (i >= src.len || src[i] < '0' || src[i] > '9') return A2uiProtocolError.InvalidJson;
        while (i < src.len && src[i] >= '0' && src[i] <= '9') : (i += 1) {}
        if (i < src.len && src[i] == '.') {
            i += 1;
            if (i >= src.len || src[i] < '0' || src[i] > '9') return A2uiProtocolError.InvalidJson;
            while (i < src.len && src[i] >= '0' && src[i] <= '9') : (i += 1) {}
        }
        if (i < src.len && (src[i] == 'e' || src[i] == 'E')) {
            i += 1;
            if (i < src.len && (src[i] == '+' || src[i] == '-')) i += 1;
            if (i >= src.len || src[i] < '0' || src[i] > '9') return A2uiProtocolError.InvalidJson;
            while (i < src.len && src[i] >= '0' && src[i] <= '9') : (i += 1) {}
        }
        return i;
    }
    return A2uiProtocolError.InvalidJson;
}

struct JsonFieldSpan {
    key_start: usize,
    key_end: usize,
    val_start: usize,
    val_end: usize,
}

fn scanObjectFields(alloc: std.mem.Allocator, obj_src: []const u8): A2uiProtocolError!ManagedVec<JsonFieldSpan> {
    let out = ManagedVec<JsonFieldSpan>.init(alloc);
    let i = skipWs(obj_src, 0);
    if (i >= obj_src.len || obj_src[i] != '{') return A2uiProtocolError.InvalidJson;
    i = skipWs(obj_src, i + 1);
    if (i < obj_src.len && obj_src[i] == '}') return out;

    while (i < obj_src.len) {
        i = skipWs(obj_src, i);
        if (i >= obj_src.len || obj_src[i] != '"') return A2uiProtocolError.InvalidJson;
        const ks = i;
        const ke = scanJsonStringEnd(obj_src, i)?;
        i = skipWs(obj_src, ke);
        if (i >= obj_src.len || obj_src[i] != ':') return A2uiProtocolError.InvalidJson;
        const vs = skipWs(obj_src, i + 1);
        const ve = scanJsonValueEnd(obj_src, vs, 0)?;
        out.push(JsonFieldSpan{
            key_start: ks,
            key_end: ke,
            val_start: vs,
            val_end: ve,
        }) catch return A2uiProtocolError.OutOfMemory;
        i = skipWs(obj_src, ve);
        if (i >= obj_src.len) return A2uiProtocolError.InvalidJson;
        if (obj_src[i] == '}') return out;
        if (obj_src[i] != ',') return A2uiProtocolError.InvalidJson;
        i += 1;
    }
    return A2uiProtocolError.InvalidJson;
}

fn scanArrayItems(alloc: std.mem.Allocator, arr_src: []const u8): A2uiProtocolError!ManagedVec<JsonFieldSpan> {
    let out = ManagedVec<JsonFieldSpan>.init(alloc);
    let i = skipWs(arr_src, 0);
    if (i >= arr_src.len || arr_src[i] != '[') return A2uiProtocolError.InvalidJson;
    i = skipWs(arr_src, i + 1);
    if (i < arr_src.len && arr_src[i] == ']') return out;

    while (i < arr_src.len) {
        const vs = skipWs(arr_src, i);
        const ve = scanJsonValueEnd(arr_src, vs, 0)?;
        out.push(JsonFieldSpan{
            key_start: 0,
            key_end: 0,
            val_start: vs,
            val_end: ve,
        }) catch return A2uiProtocolError.OutOfMemory;
        i = skipWs(arr_src, ve);
        if (i >= arr_src.len) return A2uiProtocolError.InvalidJson;
        if (arr_src[i] == ']') return out;
        if (arr_src[i] != ',') return A2uiProtocolError.InvalidJson;
        i += 1;
    }
    return A2uiProtocolError.InvalidJson;
}

fn parseBoolLiteral(raw: []const u8): A2uiProtocolError!bool {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (std.mem.eql(u8, s, "true")) return true;
    if (std.mem.eql(u8, s, "false")) return false;
    return A2uiProtocolError.InvalidFieldType;
}

// ============================================================================
// 4. v0.9 Compatibility Normalizer (`path` -> `@path`, `call` -> `@call`)
// ============================================================================

fn normalizeJsonValueInto(alloc: std.mem.Allocator, raw: []const u8, out: *OwnedStr, depth: usize): A2uiProtocolError!void {
    if (depth > 64) return A2uiProtocolError.InvalidJson;
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return A2uiProtocolError.InvalidJson;

    if (trimmed[0] == '{') {
        const fields = scanObjectFields(alloc, trimmed)?;
        // Detect v0.9 DataBinding `{"path": "..."}` (single key "path")
        // or v0.9 FunctionCall `{"call": "...", ...}` (has key "call" and no "@call" and no "component")
        let has_path: bool = false;
        let has_call: bool = false;
        let has_at_call: bool = false;
        let has_component: bool = false;
        let key_buf = OwnedStr.init(alloc);

        let k: usize = 0;
        while (k < fields.len) : (k += 1) {
            const sp = fields.items[k];
            * = parseJsonStringInto(trimmed, sp.key_start, *key_buf)?;
            const ks = key_buf.asSlice();
            if (std.mem.eql(u8, ks, "path")) has_path = true;
            if (std.mem.eql(u8, ks, "call")) has_call = true;
            if (std.mem.eql(u8, ks, "@call")) has_at_call = true;
            if (std.mem.eql(u8, ks, "component")) has_component = true;
        }

        const rewrite_path = has_path && fields.len == 1;
        const rewrite_call = has_call && !has_at_call && !has_component;

        out.appendByte('{') catch return A2uiProtocolError.OutOfMemory;
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            if (i > 0) out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
            const sp = fields.items[i];
            * = parseJsonStringInto(trimmed, sp.key_start, *key_buf)?;
            const ks = key_buf.asSlice();
            if (rewrite_path && std.mem.eql(u8, ks, "path")) {
                out.appendSlice("\"@path\":") catch return A2uiProtocolError.OutOfMemory;
            } else if (rewrite_call && std.mem.eql(u8, ks, "call")) {
                out.appendSlice("\"@call\":") catch return A2uiProtocolError.OutOfMemory;
            } else {
                appendJsonString(out, ks)?;
                out.appendByte(':') catch return A2uiProtocolError.OutOfMemory;
            }
            normalizeJsonValueInto(alloc, trimmed[sp.val_start..sp.val_end], out, depth + 1)?;
        }
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
        return;
    }

    if (trimmed[0] == '[') {
        const items = scanArrayItems(alloc, trimmed)?;
        out.appendByte('[') catch return A2uiProtocolError.OutOfMemory;
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (i > 0) out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
            const sp = items.items[i];
            normalizeJsonValueInto(alloc, trimmed[sp.val_start..sp.val_end], out, depth + 1)?;
        }
        out.appendByte(']') catch return A2uiProtocolError.OutOfMemory;
        return;
    }

    out.appendSlice(trimmed) catch return A2uiProtocolError.OutOfMemory;
}

pub fn normalizeLegacyBindingsJson(alloc: std.mem.Allocator, raw_json: []const u8): A2uiProtocolError!OwnedStr {
    let out = OwnedStr.init(alloc);
    normalizeJsonValueInto(alloc, raw_json, *out, 0)?;
    return out;
}

// ============================================================================
// 5. Component & FunctionCall Parsers
// ============================================================================

fn pushChildRef(alloc: std.mem.Allocator, refs: *ManagedVec<OwnedStr>, id_str: []const u8): A2uiProtocolError!void {
    if (id_str.len == 0) return;
    let s = OwnedStr.fromSlice(alloc, id_str) catch return A2uiProtocolError.OutOfMemory;
    refs.push(move s) catch return A2uiProtocolError.OutOfMemory;
}

fn extractChildRefsFromValue(alloc: std.mem.Allocator, prop_key: []const u8, val_raw: []const u8, refs: *ManagedVec<OwnedStr>): A2uiProtocolError!void {
    const v = std.mem.trim(u8, val_raw, " \t\r\n");
    if (v.len == 0) return;

    if (std.mem.eql(u8, prop_key, "child") || std.mem.eql(u8, prop_key, "trigger") || std.mem.eql(u8, prop_key, "content")) {
        if (v[0] == '"') {
            let tmp = OwnedStr.init(alloc);
            * = parseJsonStringInto(v, 0, *tmp)?;
            pushChildRef(alloc, refs, tmp.asSlice())?;
        }
        return;
    }

    if (std.mem.eql(u8, prop_key, "children")) {
        if (v[0] == '[') {
            const items = scanArrayItems(alloc, v)?;
            let tmp = OwnedStr.init(alloc);
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                const elem = std.mem.trim(u8, v[items.items[i].val_start..items.items[i].val_end], " \t\r\n");
                if (elem.len > 0 && elem[0] == '"') {
                    * = parseJsonStringInto(elem, 0, *tmp)?;
                    pushChildRef(alloc, refs, tmp.asSlice())?;
                }
            }
        } else if (v[0] == '{') {
            const fields = scanObjectFields(alloc, v)?;
            let kbuf = OwnedStr.init(alloc);
            let vbuf = OwnedStr.init(alloc);
            let i: usize = 0;
            while (i < fields.len) : (i += 1) {
                const sp = fields.items[i];
                * = parseJsonStringInto(v, sp.key_start, *kbuf)?;
                if (std.mem.eql(u8, kbuf.asSlice(), "componentId")) {
                    const elem = std.mem.trim(u8, v[sp.val_start..sp.val_end], " \t\r\n");
                    if (elem.len > 0 && elem[0] == '"') {
                        * = parseJsonStringInto(elem, 0, *vbuf)?;
                        pushChildRef(alloc, refs, vbuf.asSlice())?;
                    }
                }
            }
        }
        return;
    }

    if (std.mem.eql(u8, prop_key, "tabs") && v[0] == '[') {
        const items = scanArrayItems(alloc, v)?;
        let kbuf = OwnedStr.init(alloc);
        let vbuf = OwnedStr.init(alloc);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const elem = std.mem.trim(u8, v[items.items[i].val_start..items.items[i].val_end], " \t\r\n");
            if (elem.len > 0 && elem[0] == '{') {
                const fields = scanObjectFields(alloc, elem)?;
                let j: usize = 0;
                while (j < fields.len) : (j += 1) {
                    const sp = fields.items[j];
                    * = parseJsonStringInto(elem, sp.key_start, *kbuf)?;
                    if (std.mem.eql(u8, kbuf.asSlice(), "child")) {
                        const cv = std.mem.trim(u8, elem[sp.val_start..sp.val_end], " \t\r\n");
                        if (cv.len > 0 && cv[0] == '"') {
                            * = parseJsonStringInto(cv, 0, *vbuf)?;
                            pushChildRef(alloc, refs, vbuf.asSlice())?;
                        }
                    }
                }
            }
        }
    }
}

fn parseComponentNode(alloc: std.mem.Allocator, raw_obj: []const u8, normalize_legacy: bool): A2uiProtocolError!ComponentNode {
    let normalized = if (normalize_legacy) normalizeLegacyBindingsJson(alloc, raw_obj)? else OwnedStr.fromSlice(alloc, std.mem.trim(u8, raw_obj, " \t\r\n")) catch return A2uiProtocolError.OutOfMemory;
    const src = normalized.asSlice();
    const fields = scanObjectFields(alloc, src)?;

    let node = ComponentNode.init(alloc);
    setOwned(*node.raw_json, src)?;

    let key_buf = OwnedStr.init(alloc);
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const sp = fields.items[i];
        * = parseJsonStringInto(src, sp.key_start, *key_buf)?;
        const key_slice = key_buf.asSlice();
        const val_slice = std.mem.trim(u8, src[sp.val_start..sp.val_end], " \t\r\n");

        let entry = PropEntry.init(alloc);
        setOwned(*entry.key, key_slice)?;
        setOwned(*entry.raw_value, val_slice)?;
        if (val_slice.len > 0 && val_slice[0] == '"') {
            * = parseJsonStringInto(val_slice, 0, *entry.str_value)?;
            entry.is_string = true;
        }

        if (std.mem.eql(u8, key_slice, "id")) {
            if (!entry.is_string) return A2uiProtocolError.InvalidFieldType;
            setOwned(*node.id, entry.str_value.asSlice())?;
        } else if (std.mem.eql(u8, key_slice, "component")) {
            if (!entry.is_string) return A2uiProtocolError.InvalidFieldType;
            setOwned(*node.component, entry.str_value.asSlice())?;
        } else if (std.mem.eql(u8, key_slice, "@catalogId")) {
            if (!entry.is_string) return A2uiProtocolError.InvalidFieldType;
            setOwned(*node.catalog_id, entry.str_value.asSlice())?;
        }

        extractChildRefsFromValue(alloc, key_slice, val_slice, *node.child_refs)?;
        node.props.push(move entry) catch return A2uiProtocolError.OutOfMemory;
    }

    if (node.id.isEmpty() || node.component.isEmpty()) {
        return A2uiProtocolError.InvalidComponent;
    }
    return node;
}

fn parseComponentArray(alloc: std.mem.Allocator, raw_arr: []const u8, normalize_legacy: bool, out: *ManagedVec<ComponentNode>): A2uiProtocolError!void {
    const items = scanArrayItems(alloc, raw_arr)?;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const sp = items.items[i];
        let node = parseComponentNode(alloc, raw_arr[sp.val_start..sp.val_end], normalize_legacy)?;
        out.push(move node) catch return A2uiProtocolError.OutOfMemory;
    }
}

fn parseFunctionCallSpec(alloc: std.mem.Allocator, raw_obj: []const u8, normalize_legacy: bool, out: *FunctionCallSpec): A2uiProtocolError!void {
    let normalized = if (normalize_legacy) normalizeLegacyBindingsJson(alloc, raw_obj)? else OwnedStr.fromSlice(alloc, std.mem.trim(u8, raw_obj, " \t\r\n")) catch return A2uiProtocolError.OutOfMemory;
    const src = normalized.asSlice();
    const fields = scanObjectFields(alloc, src)?;
    let kbuf = OwnedStr.init(alloc);
    let vbuf = OwnedStr.init(alloc);

    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const sp = fields.items[i];
        * = parseJsonStringInto(src, sp.key_start, *kbuf)?;
        const ks = kbuf.asSlice();
        const vs = std.mem.trim(u8, src[sp.val_start..sp.val_end], " \t\r\n");
        if (std.mem.eql(u8, ks, "@call") || std.mem.eql(u8, ks, "call")) {
            * = parseJsonStringInto(vs, 0, *vbuf)?;
            setOwned(*out.call, vbuf.asSlice())?;
        } else if (std.mem.eql(u8, ks, "catalogId")) {
            * = parseJsonStringInto(vs, 0, *vbuf)?;
            setOwned(*out.catalog_id, vbuf.asSlice())?;
        } else if (std.mem.eql(u8, ks, "args")) {
            setOwned(*out.args_json, vs)?;
        }
    }
    if (out.call.isEmpty()) return A2uiProtocolError.MissingField;
}

fn parseFunctionResponseSpec(alloc: std.mem.Allocator, raw_obj: []const u8, out: *FunctionResponseSpec): A2uiProtocolError!void {
    const src = std.mem.trim(u8, raw_obj, " \t\r\n");
    const fields = scanObjectFields(alloc, src)?;
    let kbuf = OwnedStr.init(alloc);
    let vbuf = OwnedStr.init(alloc);

    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const sp = fields.items[i];
        * = parseJsonStringInto(src, sp.key_start, *kbuf)?;
        const ks = kbuf.asSlice();
        const vs = std.mem.trim(u8, src[sp.val_start..sp.val_end], " \t\r\n");
        if (std.mem.eql(u8, ks, "functionCallId")) {
            * = parseJsonStringInto(vs, 0, *vbuf)?;
            setOwned(*out.function_call_id, vbuf.asSlice())?;
        } else if (std.mem.eql(u8, ks, "value")) {
            out.has_value = true;
            setOwned(*out.value_json, vs)?;
        } else if (std.mem.eql(u8, ks, "error")) {
            out.err_spec.has_error = true;
            const efields = scanObjectFields(alloc, vs)?;
            let ek = OwnedStr.init(alloc);
            let ev = OwnedStr.init(alloc);
            let j: usize = 0;
            while (j < efields.len) : (j += 1) {
                const esp = efields.items[j];
                * = parseJsonStringInto(vs, esp.key_start, *ek)?;
                const evs = std.mem.trim(u8, vs[esp.val_start..esp.val_end], " \t\r\n");
                if (std.mem.eql(u8, ek.asSlice(), "code")) {
                    * = parseJsonStringInto(evs, 0, *ev)?;
                    setOwned(*out.err_spec.code, ev.asSlice())?;
                } else if (std.mem.eql(u8, ek.asSlice(), "message")) {
                    * = parseJsonStringInto(evs, 0, *ev)?;
                    setOwned(*out.err_spec.message, ev.asSlice())?;
                }
            }
        }
    }
    if (out.function_call_id.isEmpty()) return A2uiProtocolError.MissingField;
}

// ============================================================================
// 6. Agent-to-Renderer Parse / JSONL / Serialize
// ============================================================================

pub fn parseAgentMessage(alloc: std.mem.Allocator, json_text: []const u8): A2uiProtocolError!AgentToRendererMessage {
    const src = std.mem.trim(u8, json_text, " \t\r\n");
    const top_fields = scanObjectFields(alloc, src)?;

    let ver: A2uiVersion = .V1_0;
    let has_version: bool = false;
    let found_kind: AgentToRendererKind? = null;
    let body_start: usize = 0;
    let body_end: usize = 0;
    let is_legacy_key: bool = false;

    let kbuf = OwnedStr.init(alloc);
    let vbuf = OwnedStr.init(alloc);

    let i: usize = 0;
    while (i < top_fields.len) : (i += 1) {
        const sp = top_fields.items[i];
        * = parseJsonStringInto(src, sp.key_start, *kbuf)?;
        const ks = kbuf.asSlice();
        const vs = std.mem.trim(u8, src[sp.val_start..sp.val_end], " \t\r\n");
        if (std.mem.eql(u8, ks, "version")) {
            * = parseJsonStringInto(vs, 0, *vbuf)?;
            ver = A2uiVersion.fromString(vbuf.asSlice()) orelse return A2uiProtocolError.UnsupportedVersion;
            has_version = true;
        } else if (k := AgentToRendererKind.fromWireName(ks)) {
            found_kind = k;
            body_start = sp.val_start;
            body_end = sp.val_end;
            if (std.mem.eql(u8, ks, "beginRendering") || std.mem.eql(u8, ks, "surfaceUpdate") || std.mem.eql(u8, ks, "dataModelUpdate")) {
                is_legacy_key = true;
            }
        }
    }

    const kind = found_kind orelse return A2uiProtocolError.UnknownMessageKind;
    if (!has_version && is_legacy_key) {
        ver = .V0_9;
    }
    const normalize_legacy = ver.isLegacy() || is_legacy_key;

    let msg = AgentToRendererMessage.init(alloc, kind);
    msg.version = ver;

    const body = std.mem.trim(u8, src[body_start..body_end], " \t\r\n");
    const bfields = scanObjectFields(alloc, body)?;

    if (kind == .CreateSurface) {
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.create_surface.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "catalogId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.create_surface.catalog_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "sendDataModel")) {
                msg.create_surface.send_data_model = parseBoolLiteral(vs)?;
            } else if (std.mem.eql(u8, ks, "components")) {
                parseComponentArray(alloc, vs, normalize_legacy, *msg.create_surface.components)?;
            } else if (std.mem.eql(u8, ks, "dataModel")) {
                msg.create_surface.has_data_model = true;
                setOwned(*msg.create_surface.data_model_json, vs)?;
            } else if (std.mem.eql(u8, ks, "metadata")) {
                msg.create_surface.has_metadata = true;
                setOwned(*msg.create_surface.metadata_json, vs)?;
            }
        }
        if (msg.create_surface.surface_id.isEmpty()) return A2uiProtocolError.MissingField;
    } else if (kind == .UpdateComponents) {
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.update_components.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "components")) {
                parseComponentArray(alloc, vs, normalize_legacy, *msg.update_components.components)?;
            }
        }
        if (msg.update_components.surface_id.isEmpty()) return A2uiProtocolError.MissingField;
    } else if (kind == .UpdateDataModel) {
        let has_val: bool = false;
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.update_data_model.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "path")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.update_data_model.path, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "value") || std.mem.eql(u8, ks, "contents")) {
                has_val = true;
                setOwned(*msg.update_data_model.value_json, vs)?;
            }
        }
        if (msg.update_data_model.surface_id.isEmpty() || !has_val) return A2uiProtocolError.MissingField;
    } else if (kind == .DeleteSurface) {
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.delete_surface.surface_id, vbuf.asSlice())?;
            }
        }
        if (msg.delete_surface.surface_id.isEmpty()) return A2uiProtocolError.MissingField;
    } else if (kind == .CallRendererFunction) {
        let has_call: bool = false;
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.call_renderer_function.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "functionCallId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.call_renderer_function.function_call_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "callFunction")) {
                parseFunctionCallSpec(alloc, vs, normalize_legacy, *msg.call_renderer_function.call_function)?;
                has_call = true;
            }
        }
        if (msg.call_renderer_function.function_call_id.isEmpty() || !has_call) return A2uiProtocolError.MissingField;
    } else if (kind == .AgentFunctionResponse) {
        parseFunctionResponseSpec(alloc, body, *msg.agent_function_response)?;
    }

    return msg;
}

pub fn parseAgentJsonl(alloc: std.mem.Allocator, jsonl_text: []const u8): A2uiProtocolError!ManagedVec<AgentToRendererMessage> {
    let out = ManagedVec<AgentToRendererMessage>.init(alloc);
    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= jsonl_text.len) : (i += 1) {
        const at_end = (i == jsonl_text.len);
        const is_nl = !at_end && jsonl_text[i] == '\n';
        if (at_end || is_nl) {
            const line = std.mem.trim(u8, jsonl_text[line_start..i], " \t\r\n");
            if (line.len > 0) {
                let msg = parseAgentMessage(alloc, line)?;
                out.push(move msg) catch return A2uiProtocolError.OutOfMemory;
            }
            line_start = i + 1;
        }
    }
    return out;
}

fn appendComponentsArrayJson(out: *OwnedStr, components: []const ComponentNode): A2uiProtocolError!void {
    out.appendByte('[') catch return A2uiProtocolError.OutOfMemory;
    let i: usize = 0;
    while (i < components.len) : (i += 1) {
        if (i > 0) out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
        const c = &components[i];
        if (!c.raw_json.isEmpty()) {
            out.appendSlice(c.raw_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
        } else {
            out.appendSlice("{\"id\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(out, c.id.asSlice())?;
            out.appendSlice(",\"component\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(out, c.component.asSlice())?;
            if (!c.catalog_id.isEmpty()) {
                out.appendSlice(",\"@catalogId\":") catch return A2uiProtocolError.OutOfMemory;
                appendJsonString(out, c.catalog_id.asSlice())?;
            }
            let p: usize = 0;
            while (p < c.props.len) : (p += 1) {
                const pe = &c.props.items[p];
                const pk = pe.key.asSlice();
                if (!std.mem.eql(u8, pk, "id") && !std.mem.eql(u8, pk, "component") && !std.mem.eql(u8, pk, "@catalogId")) {
                    out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
                    appendJsonString(out, pk)?;
                    out.appendByte(':') catch return A2uiProtocolError.OutOfMemory;
                    out.appendSlice(pe.raw_value.asSlice()) catch return A2uiProtocolError.OutOfMemory;
                }
            }
            out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
        }
    }
    out.appendByte(']') catch return A2uiProtocolError.OutOfMemory;
}

fn appendFunctionCallJson(out: *OwnedStr, fc: *const FunctionCallSpec): A2uiProtocolError!void {
    out.appendSlice("{\"@call\":") catch return A2uiProtocolError.OutOfMemory;
    appendJsonString(out, fc.call.asSlice())?;
    if (!fc.catalog_id.isEmpty()) {
        out.appendSlice(",\"catalogId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(out, fc.catalog_id.asSlice())?;
    }
    if (!fc.args_json.isEmpty()) {
        out.appendSlice(",\"args\":") catch return A2uiProtocolError.OutOfMemory;
        out.appendSlice(fc.args_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
    }
    out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
}

fn appendFunctionResponseJson(out: *OwnedStr, fr: *const FunctionResponseSpec): A2uiProtocolError!void {
    out.appendSlice("{\"functionCallId\":") catch return A2uiProtocolError.OutOfMemory;
    appendJsonString(out, fr.function_call_id.asSlice())?;
    if (fr.err_spec.has_error) {
        out.appendSlice(",\"error\":{\"code\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(out, fr.err_spec.code.asSlice())?;
        out.appendSlice(",\"message\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(out, fr.err_spec.message.asSlice())?;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (fr.has_value) {
        out.appendSlice(",\"value\":") catch return A2uiProtocolError.OutOfMemory;
        out.appendSlice(fr.value_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
    } else {
        out.appendSlice(",\"value\":null") catch return A2uiProtocolError.OutOfMemory;
    }
    out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
}

pub fn serializeAgentMessage(alloc: std.mem.Allocator, msg: *const AgentToRendererMessage): A2uiProtocolError!OwnedStr {
    let out = OwnedStr.init(alloc);
    out.appendSlice("{\"version\":") catch return A2uiProtocolError.OutOfMemory;
    appendJsonString(*out, msg.version.asString())?;
    out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
    appendJsonString(*out, msg.kind.asWireName())?;
    out.appendByte(':') catch return A2uiProtocolError.OutOfMemory;

    if (msg.kind == .CreateSurface) {
        const cs = &msg.create_surface;
        out.appendSlice("{\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, cs.surface_id.asSlice())?;
        if (!cs.catalog_id.isEmpty()) {
            out.appendSlice(",\"catalogId\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, cs.catalog_id.asSlice())?;
        }
        if (cs.send_data_model) {
            out.appendSlice(",\"sendDataModel\":true") catch return A2uiProtocolError.OutOfMemory;
        }
        if (cs.components.len > 0) {
            out.appendSlice(",\"components\":") catch return A2uiProtocolError.OutOfMemory;
            appendComponentsArrayJson(*out, cs.components.asSlice())?;
        }
        if (cs.has_data_model) {
            out.appendSlice(",\"dataModel\":") catch return A2uiProtocolError.OutOfMemory;
            out.appendSlice(cs.data_model_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
        }
        if (cs.has_metadata) {
            out.appendSlice(",\"metadata\":") catch return A2uiProtocolError.OutOfMemory;
            out.appendSlice(cs.metadata_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
        }
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .UpdateComponents) {
        const uc = &msg.update_components;
        out.appendSlice("{\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, uc.surface_id.asSlice())?;
        out.appendSlice(",\"components\":") catch return A2uiProtocolError.OutOfMemory;
        appendComponentsArrayJson(*out, uc.components.asSlice())?;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .UpdateDataModel) {
        const ud = &msg.update_data_model;
        out.appendSlice("{\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, ud.surface_id.asSlice())?;
        if (!ud.path.isEmpty()) {
            out.appendSlice(",\"path\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, ud.path.asSlice())?;
        }
        out.appendSlice(",\"value\":") catch return A2uiProtocolError.OutOfMemory;
        out.appendSlice(if (ud.value_json.isEmpty()) "null" else ud.value_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .DeleteSurface) {
        out.appendSlice("{\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, msg.delete_surface.surface_id.asSlice())?;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .CallRendererFunction) {
        const cr = &msg.call_renderer_function;
        out.appendByte('{') catch return A2uiProtocolError.OutOfMemory;
        if (!cr.surface_id.isEmpty()) {
            out.appendSlice("\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, cr.surface_id.asSlice())?;
            out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
        }
        out.appendSlice("\"functionCallId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, cr.function_call_id.asSlice())?;
        out.appendSlice(",\"callFunction\":") catch return A2uiProtocolError.OutOfMemory;
        appendFunctionCallJson(*out, &cr.call_function)?;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .AgentFunctionResponse) {
        appendFunctionResponseJson(*out, &msg.agent_function_response)?;
    }

    out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    return out;
}

// ============================================================================
// 7. Renderer-to-Agent Parse & Serialize
// ============================================================================

pub fn parseRendererMessage(alloc: std.mem.Allocator, json_text: []const u8): A2uiProtocolError!RendererToAgentMessage {
    const src = std.mem.trim(u8, json_text, " \t\r\n");
    const top_fields = scanObjectFields(alloc, src)?;

    let ver: A2uiVersion = .V1_0;
    let found_kind: RendererToAgentKind? = null;
    let body_start: usize = 0;
    let body_end: usize = 0;

    let kbuf = OwnedStr.init(alloc);
    let vbuf = OwnedStr.init(alloc);

    let i: usize = 0;
    while (i < top_fields.len) : (i += 1) {
        const sp = top_fields.items[i];
        * = parseJsonStringInto(src, sp.key_start, *kbuf)?;
        const ks = kbuf.asSlice();
        const vs = std.mem.trim(u8, src[sp.val_start..sp.val_end], " \t\r\n");
        if (std.mem.eql(u8, ks, "version")) {
            * = parseJsonStringInto(vs, 0, *vbuf)?;
            ver = A2uiVersion.fromString(vbuf.asSlice()) orelse return A2uiProtocolError.UnsupportedVersion;
        } else if (k := RendererToAgentKind.fromWireName(ks)) {
            found_kind = k;
            body_start = sp.val_start;
            body_end = sp.val_end;
        }
    }

    const kind = found_kind orelse return A2uiProtocolError.UnknownMessageKind;
    let msg = RendererToAgentMessage.init(alloc, kind);
    msg.version = ver;

    const body = std.mem.trim(u8, src[body_start..body_end], " \t\r\n");
    const bfields = scanObjectFields(alloc, body)?;

    if (kind == .Action) {
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "name")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.action.name, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "userMessage")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.action.user_message, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.action.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "sourceComponentId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.action.source_component_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "catalogId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.action.catalog_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "timestamp")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.action.timestamp, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "context")) {
                setOwned(*msg.action.context_json, vs)?;
            } else if (std.mem.eql(u8, ks, "metadata")) {
                msg.action.has_metadata = true;
                setOwned(*msg.action.metadata_json, vs)?;
            }
        }
        if (msg.action.name.isEmpty() || msg.action.surface_id.isEmpty() || msg.action.source_component_id.isEmpty()) {
            return A2uiProtocolError.MissingField;
        }
    } else if (kind == .CallAgentFunction) {
        let has_call: bool = false;
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.call_agent_function.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "functionCallId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.call_agent_function.function_call_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "callFunction")) {
                parseFunctionCallSpec(alloc, vs, ver.isLegacy(), *msg.call_agent_function.call_function)?;
                has_call = true;
            }
        }
        if (msg.call_agent_function.surface_id.isEmpty() || msg.call_agent_function.function_call_id.isEmpty() || !has_call) {
            return A2uiProtocolError.MissingField;
        }
    } else if (kind == .RendererFunctionResponse) {
        parseFunctionResponseSpec(alloc, body, *msg.renderer_function_response)?;
    } else if (kind == .Error) {
        let j: usize = 0;
        while (j < bfields.len) : (j += 1) {
            const sp = bfields.items[j];
            * = parseJsonStringInto(body, sp.key_start, *kbuf)?;
            const ks = kbuf.asSlice();
            const vs = std.mem.trim(u8, body[sp.val_start..sp.val_end], " \t\r\n");
            if (std.mem.eql(u8, ks, "code")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.err_payload.code, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "message")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.err_payload.message, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "surfaceId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.err_payload.surface_id, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "path")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.err_payload.path, vbuf.asSlice())?;
            } else if (std.mem.eql(u8, ks, "functionCallId")) {
                * = parseJsonStringInto(vs, 0, *vbuf)?;
                setOwned(*msg.err_payload.function_call_id, vbuf.asSlice())?;
            }
        }
        if (msg.err_payload.code.isEmpty() || msg.err_payload.message.isEmpty()) {
            return A2uiProtocolError.MissingField;
        }
    }

    return msg;
}

pub fn serializeRendererMessage(alloc: std.mem.Allocator, msg: *const RendererToAgentMessage): A2uiProtocolError!OwnedStr {
    let out = OwnedStr.init(alloc);
    out.appendSlice("{\"version\":") catch return A2uiProtocolError.OutOfMemory;
    appendJsonString(*out, msg.version.asString())?;
    out.appendByte(',') catch return A2uiProtocolError.OutOfMemory;
    appendJsonString(*out, msg.kind.asWireName())?;
    out.appendByte(':') catch return A2uiProtocolError.OutOfMemory;

    if (msg.kind == .Action) {
        const a = &msg.action;
        out.appendSlice("{\"name\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, a.name.asSlice())?;
        if (!a.user_message.isEmpty()) {
            out.appendSlice(",\"userMessage\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, a.user_message.asSlice())?;
        }
        out.appendSlice(",\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, a.surface_id.asSlice())?;
        out.appendSlice(",\"sourceComponentId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, a.source_component_id.asSlice())?;
        if (!a.catalog_id.isEmpty()) {
            out.appendSlice(",\"catalogId\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, a.catalog_id.asSlice())?;
        }
        out.appendSlice(",\"timestamp\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, a.timestamp.asSlice())?;
        out.appendSlice(",\"context\":") catch return A2uiProtocolError.OutOfMemory;
        out.appendSlice(if (a.context_json.isEmpty()) "{}" else a.context_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
        if (a.has_metadata) {
            out.appendSlice(",\"metadata\":") catch return A2uiProtocolError.OutOfMemory;
            out.appendSlice(a.metadata_json.asSlice()) catch return A2uiProtocolError.OutOfMemory;
        }
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .CallAgentFunction) {
        const ca = &msg.call_agent_function;
        out.appendSlice("{\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, ca.surface_id.asSlice())?;
        out.appendSlice(",\"functionCallId\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, ca.function_call_id.asSlice())?;
        out.appendSlice(",\"callFunction\":") catch return A2uiProtocolError.OutOfMemory;
        appendFunctionCallJson(*out, &ca.call_function)?;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    } else if (msg.kind == .RendererFunctionResponse) {
        appendFunctionResponseJson(*out, &msg.renderer_function_response)?;
    } else if (msg.kind == .Error) {
        const e = &msg.err_payload;
        out.appendSlice("{\"code\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, e.code.asSlice())?;
        if (!e.surface_id.isEmpty()) {
            out.appendSlice(",\"surfaceId\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, e.surface_id.asSlice())?;
        }
        if (!e.path.isEmpty()) {
            out.appendSlice(",\"path\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, e.path.asSlice())?;
        }
        if (!e.function_call_id.isEmpty()) {
            out.appendSlice(",\"functionCallId\":") catch return A2uiProtocolError.OutOfMemory;
            appendJsonString(*out, e.function_call_id.asSlice())?;
        }
        out.appendSlice(",\"message\":") catch return A2uiProtocolError.OutOfMemory;
        appendJsonString(*out, e.message.asSlice())?;
        out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    }

    out.appendByte('}') catch return A2uiProtocolError.OutOfMemory;
    return out;
}
