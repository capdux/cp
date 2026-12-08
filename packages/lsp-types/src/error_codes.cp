// LSP and JSON-RPC 2.0 Error Codes (`lsp-types::error_codes`)
// Mirrors `lsp-types@0.97.0/src/error_codes.rs` + standard JSON-RPC 2.0 codes.

/// JSON-RPC 2.0 standard error codes
pub const PARSE_ERROR: i64 = -32700;
pub const INVALID_REQUEST: i64 = -32600;
pub const METHOD_NOT_FOUND: i64 = -32601;
pub const INVALID_PARAMS: i64 = -32602;
pub const INTERNAL_ERROR: i64 = -32603;

/// Start range of JSON-RPC reserved server error codes.
pub const JSONRPC_RESERVED_ERROR_RANGE_START: i64 = -32099;

/// Defined in the LSP specification in the JSON-RPC server-error range.
/// Indicates that a request was received before `initialize` completed.
pub const SERVER_NOT_INITIALIZED: i64 = -32002;

/// Defined in the LSP specification in the JSON-RPC server-error range.
pub const UNKNOWN_ERROR_CODE: i64 = -32001;

/// End range of JSON-RPC reserved server error codes.
pub const JSONRPC_RESERVED_ERROR_RANGE_END: i64 = -32000;

/// Start range of LSP reserved error codes (@since 3.16.0).
pub const LSP_RESERVED_ERROR_RANGE_START: i64 = -32899;

/// A request failed but it was syntactically correct (@since 3.17.0).
pub const REQUEST_FAILED: i64 = -32803;

/// The server cancelled the request (@since 3.17.0).
pub const SERVER_CANCELLED: i64 = -32802;

/// The server detected that the content of a document got modified outside normal conditions.
pub const CONTENT_MODIFIED: i64 = -32801;

/// The client has canceled a request and a server has detected the cancel.
pub const REQUEST_CANCELLED: i64 = -32800;

/// End range of LSP reserved error codes (@since 3.16.0).
pub const LSP_RESERVED_ERROR_RANGE_END: i64 = -32800;

/// Returns a human-readable symbolic name for a known JSON-RPC / LSP error code.
pub fn errorCodeName(code: i64): []const u8 {
    return switch (code) {
        PARSE_ERROR => "ParseError",
        INVALID_REQUEST => "InvalidRequest",
        METHOD_NOT_FOUND => "MethodNotFound",
        INVALID_PARAMS => "InvalidParams",
        INTERNAL_ERROR => "InternalError",
        SERVER_NOT_INITIALIZED => "ServerNotInitialized",
        UNKNOWN_ERROR_CODE => "UnknownErrorCode",
        REQUEST_FAILED => "RequestFailed",
        SERVER_CANCELLED => "ServerCancelled",
        CONTENT_MODIFIED => "ContentModified",
        REQUEST_CANCELLED => "RequestCancelled",
        else => "UnknownError",
    };
}

/// Returns true if `code` falls within the JSON-RPC reserved server error range [-32099, -32000].
pub fn isServerErrorCode(code: i64): bool {
    return code >= JSONRPC_RESERVED_ERROR_RANGE_START && code <= JSONRPC_RESERVED_ERROR_RANGE_END;
}

/// Returns true if `code` falls within the LSP reserved error range [-32899, -32800].
pub fn isLspReservedErrorCode(code: i64): bool {
    return code >= LSP_RESERVED_ERROR_RANGE_START && code <= LSP_RESERVED_ERROR_RANGE_END;
}
