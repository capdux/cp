// packages/rmcp/src/model_core.cp — MCP ProtocolVersion, JSON-RPC 2.0 Messages, ErrorCode, ErrorData, Implementation & Capabilities

const std = @import("std");

pub const RMCP_VERSION: []const u8 = "3.13.0";
pub const JSONRPC_VERSION: []const u8 = "2.0";

pub const PROTOCOL_V_2024_11_05: []const u8 = "2024-11-05";
pub const PROTOCOL_V_2025_03_26: []const u8 = "2025-03-26";
pub const PROTOCOL_V_2025_06_18: []const u8 = "2025-06-18";
pub const PROTOCOL_V_2025_11_25: []const u8 = "2025-11-25";
pub const LATEST_PROTOCOL_VERSION: []const u8 = PROTOCOL_V_2025_11_25;

pub enum ProtocolVersion {
    V2024_11_05,
    V2025_03_26,
    V2025_06_18,
    V2025_11_25,
}

pub fn protocolVersionStr(v: ProtocolVersion): []const u8 {
    switch (v) {
        ProtocolVersion.V2024_11_05 => return PROTOCOL_V_2024_11_05,
        ProtocolVersion.V2025_03_26 => return PROTOCOL_V_2025_03_26,
        ProtocolVersion.V2025_06_18 => return PROTOCOL_V_2025_06_18,
        ProtocolVersion.V2025_11_25 => return PROTOCOL_V_2025_11_25,
    }
}

pub fn parseProtocolVersion(s: []const u8): (ProtocolVersion)? {
    if (std.mem.eql(u8, s, PROTOCOL_V_2024_11_05)) { return ProtocolVersion.V2024_11_05; }
    if (std.mem.eql(u8, s, PROTOCOL_V_2025_03_26)) { return ProtocolVersion.V2025_03_26; }
    if (std.mem.eql(u8, s, PROTOCOL_V_2025_06_18)) { return ProtocolVersion.V2025_06_18; }
    if (std.mem.eql(u8, s, PROTOCOL_V_2025_11_25)) { return ProtocolVersion.V2025_11_25; }
    return null;
}

// Standard JSON-RPC 2.0 & MCP Error Codes
pub const ERR_PARSE_ERROR: i32 = -32700;
pub const ERR_INVALID_REQUEST: i32 = -32600;
pub const ERR_METHOD_NOT_FOUND: i32 = -32601;
pub const ERR_INVALID_PARAMS: i32 = -32602;
pub const ERR_INTERNAL_ERROR: i32 = -32603;
pub const ERR_RESOURCE_NOT_FOUND: i32 = -32002;
pub const ERR_URL_ELICITATION_REQUIRED: i32 = -32042;

pub struct ErrorData {
    pub code: i32;
    pub message: []const u8;
    pub data_json: ([]const u8)?;

    pub static fn init(code: i32, msg: []const u8): ErrorData {
        return ErrorData { code: code, message: msg, data_json: null };
    }
    pub static fn parseError(msg: []const u8): ErrorData { return ErrorData.init(ERR_PARSE_ERROR, msg); }
    pub static fn invalidRequest(msg: []const u8): ErrorData { return ErrorData.init(ERR_INVALID_REQUEST, msg); }
    pub static fn methodNotFound(msg: []const u8): ErrorData { return ErrorData.init(ERR_METHOD_NOT_FOUND, msg); }
    pub static fn invalidParams(msg: []const u8): ErrorData { return ErrorData.init(ERR_INVALID_PARAMS, msg); }
    pub static fn internalError(msg: []const u8): ErrorData { return ErrorData.init(ERR_INTERNAL_ERROR, msg); }
    pub static fn resourceNotFound(msg: []const u8): ErrorData { return ErrorData.init(ERR_RESOURCE_NOT_FOUND, msg); }
}

pub enum RequestIdKind {
    Number,
    String,
}

pub struct RequestId {
    pub kind: RequestIdKind;
    pub num_val: i64;
    pub str_val: []const u8;

    pub static fn number(n: i64): RequestId {
        return RequestId { kind: RequestIdKind.Number, num_val: n, str_val: "" };
    }
    pub static fn string(s: []const u8): RequestId {
        return RequestId { kind: RequestIdKind.String, num_val: 0, str_val: s };
    }
    pub fn equals(other: RequestId): bool {
        if (_.kind != other.kind) { return false; }
        if (_.kind == RequestIdKind.Number) { return _.num_val == other.num_val; }
        return std.mem.eql(u8, _.str_val, other.str_val);
    }
}

pub struct JsonRpcRequest {
    pub id: RequestId;
    pub method: []const u8;
    pub params_json: []const u8;

    pub static fn init(id: RequestId, method: []const u8, params_json: []const u8): JsonRpcRequest {
        return JsonRpcRequest { id: id, method: method, params_json: params_json };
    }

    pub fn formatJson(out: []u8): usize {
        if (_.id.kind == RequestIdKind.Number) {
            let s = std.fmt.bufPrint(out, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"{s}\",\"params\":{s}}}", .{ _.id.num_val, _.method, _.params_json }) catch return 0;
            return s.len;
        }
        let s = std.fmt.bufPrint(out, "{{\"jsonrpc\":\"2.0\",\"id\":\"{s}\",\"method\":\"{s}\",\"params\":{s}}}", .{ _.id.str_val, _.method, _.params_json }) catch return 0;
        return s.len;
    }
}

pub struct JsonRpcResponse {
    pub id: RequestId;
    pub is_error: bool;
    pub result_json: []const u8;
    pub err: ErrorData;

    pub static fn ok(id: RequestId, result_json: []const u8): JsonRpcResponse {
        return JsonRpcResponse {
            id: id,
            is_error: false,
            result_json: result_json,
            err: ErrorData.init(0, ""),
        };
    }

    pub static fn fail(id: RequestId, err: ErrorData): JsonRpcResponse {
        return JsonRpcResponse {
            id: id,
            is_error: true,
            result_json: "null",
            err: err,
        };
    }

    pub fn formatJson(out: []u8): usize {
        if (_.is_error) {
            let s = std.fmt.bufPrint(out, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"error\":{{\"code\":{d},\"message\":\"{s}\"}}}}", .{ _.id.num_val, _.err.code, _.err.message }) catch return 0;
            return s.len;
        }
        let s = std.fmt.bufPrint(out, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"result\":{s}}}", .{ _.id.num_val, _.result_json }) catch return 0;
        return s.len;
    }
}

pub struct JsonRpcNotification {
    pub method: []const u8;
    pub params_json: []const u8;

    pub static fn init(method: []const u8, params_json: []const u8): JsonRpcNotification {
        return JsonRpcNotification { method: method, params_json: params_json };
    }
}

pub struct Implementation {
    pub impl_name: []const u8;
    pub impl_version: []const u8;
    pub title: ([]const u8)?;
    pub website_url: ([]const u8)?;

    pub static fn init(in_name: []const u8, in_ver: []const u8): Implementation {
        return Implementation { impl_name: in_name, impl_version: in_ver, title: null, website_url: null };
    }
}

pub struct ClientCapabilities {
    pub roots_list_changed: bool;
    pub sampling_enabled: bool;
    pub elicitation_enabled: bool;
    pub tasks_enabled: bool;
    pub experimental_enabled: bool;

    pub static fn init(): ClientCapabilities { return std.mem.zeroes(ClientCapabilities); }
    pub fn withRoots(*_, list_changed: bool): *ClientCapabilities { _.roots_list_changed = list_changed; return _; }
    pub fn withSampling(*_): *ClientCapabilities { _.sampling_enabled = true; return _; }
    pub fn withElicitation(*_): *ClientCapabilities { _.elicitation_enabled = true; return _; }
    pub fn withTasks(*_): *ClientCapabilities { _.tasks_enabled = true; return _; }
}

pub struct ServerCapabilities {
    pub tools_enabled: bool;
    pub tools_list_changed: bool;
    pub resources_enabled: bool;
    pub resources_subscribe: bool;
    pub resources_list_changed: bool;
    pub prompts_enabled: bool;
    pub prompts_list_changed: bool;
    pub logging_enabled: bool;
    pub completions_enabled: bool;
    pub tasks_enabled: bool;

    pub static fn init(): ServerCapabilities { return std.mem.zeroes(ServerCapabilities); }
    pub fn enableTools(*_, list_changed: bool): *ServerCapabilities { _.tools_enabled = true; _.tools_list_changed = list_changed; return _; }
    pub fn enableResources(*_, subscribe: bool, list_changed: bool): *ServerCapabilities { _.resources_enabled = true; _.resources_subscribe = subscribe; _.resources_list_changed = list_changed; return _; }
    pub fn enablePrompts(*_, list_changed: bool): *ServerCapabilities { _.prompts_enabled = true; _.prompts_list_changed = list_changed; return _; }
    pub fn enableLogging(*_): *ServerCapabilities { _.logging_enabled = true; return _; }
    pub fn enableCompletions(*_): *ServerCapabilities { _.completions_enabled = true; return _; }
    pub fn enableTasks(*_): *ServerCapabilities { _.tasks_enabled = true; return _; }
}

pub struct InitializeRequestParam {
    pub protocol_version: ProtocolVersion;
    pub capabilities: ClientCapabilities;
    pub client_info: Implementation;

    pub static fn init(client_info: Implementation): InitializeRequestParam {
        return InitializeRequestParam {
            protocol_version: ProtocolVersion.V2025_11_25,
            capabilities: ClientCapabilities.init(),
            client_info: client_info,
        };
    }
}

pub struct InitializeResult {
    pub protocol_version: ProtocolVersion;
    pub capabilities: ServerCapabilities;
    pub server_info: Implementation;
    pub instructions: ([]const u8)?;

    pub static fn init(server_info: Implementation, caps: ServerCapabilities): InitializeResult {
        return InitializeResult {
            protocol_version: ProtocolVersion.V2025_11_25,
            capabilities: caps,
            server_info: server_info,
            instructions: null,
        };
    }
}

pub enum LoggingLevel {
    Debug,
    Info,
    Notice,
    Warning,
    Error,
    Critical,
    Alert,
    Emergency,
}

pub fn loggingLevelStr(lvl: LoggingLevel): []const u8 {
    switch (lvl) {
        LoggingLevel.Debug => return "debug",
        LoggingLevel.Info => return "info",
        LoggingLevel.Notice => return "notice",
        LoggingLevel.Warning => return "warning",
        LoggingLevel.Error => return "error",
        LoggingLevel.Critical => return "critical",
        LoggingLevel.Alert => return "alert",
        LoggingLevel.Emergency => return "emergency",
    }
}
