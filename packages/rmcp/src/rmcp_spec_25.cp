// packages/rmcp/src/rmcp_spec_25.cp — MCP Protocol & Transport Specification Parity Module 25/25

const std = @import("std");

pub struct RmcpSpec25Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_json_response (fn, file 2615 LOC)
pub fn spec25_TransportStreamableHttpServerTowerWithJsonResponse(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_json_response", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerTowerWithJsonResponse(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerTowerWithJsonResponse(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerTowerWithJsonResponse(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_cancellation_token (fn, file 2615 LOC)
pub fn spec25_TransportStreamableHttpServerTowerWithCancellationToken(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_cancellation_token", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerTowerWithCancellationToken(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerTowerWithCancellationToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerTowerWithCancellationToken(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_max_request_body_bytes (fn, file 2615 LOC)
pub fn spec25_TransportStreamableHttpServerTowerWithMaxRequestBodyBytes(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_max_request_body_bytes", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerTowerWithMaxRequestBodyBytes(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerTowerWithMaxRequestBodyBytes(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerTowerWithMaxRequestBodyBytes(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_stateless_protocol_metadata_required (fn, file 2615 LOC)
pub fn spec25_TransportStreamableHttpServerTowerWithStatelessProtocolMetadataRequired(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_stateless_protocol_metadata_required", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerTowerWithStatelessProtocolMetadataRequired(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerTowerWithStatelessProtocolMetadataRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerTowerWithStatelessProtocolMetadataRequired(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::StreamableHttpService (struct, file 2615 LOC)
pub fn spec25_TransportStreamableHttpServerTowerStreamableHttpService(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.tower", item_kind: "struct", symbol_name: "StreamableHttpService", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerTowerStreamableHttpService(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerTowerStreamableHttpService(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerTowerStreamableHttpService(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::new (fn, file 2615 LOC)
pub fn spec25_TransportStreamableHttpServerTowerNew(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "new", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerTowerNew(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerTowerNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerTowerNew(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::LocalSessionManager (struct, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalLocalSessionManager(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "struct", symbol_name: "LocalSessionManager", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalLocalSessionManager(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalLocalSessionManager(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalLocalSessionManager(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::with_event_store (fn, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalWithEventStore(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "fn", symbol_name: "with_event_store", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalWithEventStore(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalWithEventStore(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalWithEventStore(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::LocalSessionManagerError (enum, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalLocalSessionManagerError(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "enum", symbol_name: "LocalSessionManagerError", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalLocalSessionManagerError(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalLocalSessionManagerError(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalLocalSessionManagerError(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::EventId (struct, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalEventId(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "struct", symbol_name: "EventId", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalEventId(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalEventId(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalEventId(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::EventIdParseError (enum, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalEventIdParseError(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "enum", symbol_name: "EventIdParseError", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalEventIdParseError(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalEventIdParseError(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalEventIdParseError(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::LocalSessionWorker (struct, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalLocalSessionWorker(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "struct", symbol_name: "LocalSessionWorker", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalLocalSessionWorker(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalLocalSessionWorker(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalLocalSessionWorker(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::id (fn, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalId(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "fn", symbol_name: "id", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalId(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalId(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalId(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::SessionError (enum, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalSessionError(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "enum", symbol_name: "SessionError", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalSessionError(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalSessionError(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalSessionError(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::StreamableHttpMessageReceiver (struct, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalStreamableHttpMessageReceiver(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "struct", symbol_name: "StreamableHttpMessageReceiver", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalStreamableHttpMessageReceiver(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalStreamableHttpMessageReceiver(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalStreamableHttpMessageReceiver(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::SessionEvent (enum, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalSessionEvent(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "enum", symbol_name: "SessionEvent", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalSessionEvent(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalSessionEvent(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalSessionEvent(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::SessionQuitReason (enum, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalSessionQuitReason(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "enum", symbol_name: "SessionQuitReason", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalSessionQuitReason(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalSessionQuitReason(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalSessionQuitReason(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::LocalSessionHandle (struct, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalLocalSessionHandle(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "struct", symbol_name: "LocalSessionHandle", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalLocalSessionHandle(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalLocalSessionHandle(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalLocalSessionHandle(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::SessionTransport (type, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalSessionTransport(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "type", symbol_name: "SessionTransport", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalSessionTransport(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalSessionTransport(): []const u8 {
    return "type";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalSessionTransport(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::LocalSessionWorkerError (enum, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalLocalSessionWorkerError(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "enum", symbol_name: "LocalSessionWorkerError", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalLocalSessionWorkerError(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalLocalSessionWorkerError(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalLocalSessionWorkerError(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::SessionConfig (struct, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalSessionConfig(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "struct", symbol_name: "SessionConfig", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalSessionConfig(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalSessionConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalSessionConfig(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::DEFAULT_CHANNEL_CAPACITY (const, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalDEFAULTCHANNELCAPACITY(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "const", symbol_name: "DEFAULT_CHANNEL_CAPACITY", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalDEFAULTCHANNELCAPACITY(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalDEFAULTCHANNELCAPACITY(): []const u8 {
    return "const";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalDEFAULTCHANNELCAPACITY(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::DEFAULT_KEEP_ALIVE (const, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalDEFAULTKEEPALIVE(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "const", symbol_name: "DEFAULT_KEEP_ALIVE", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalDEFAULTKEEPALIVE(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalDEFAULTKEEPALIVE(): []const u8 {
    return "const";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalDEFAULTKEEPALIVE(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::DEFAULT_SSE_RETRY (const, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalDEFAULTSSERETRY(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "const", symbol_name: "DEFAULT_SSE_RETRY", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalDEFAULTSSERETRY(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalDEFAULTSSERETRY(): []const u8 {
    return "const";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalDEFAULTSSERETRY(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::DEFAULT_COMPLETED_CACHE_TTL (const, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalDEFAULTCOMPLETEDCACHETTL(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "const", symbol_name: "DEFAULT_COMPLETED_CACHE_TTL", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalDEFAULTCOMPLETEDCACHETTL(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalDEFAULTCOMPLETEDCACHETTL(): []const u8 {
    return "const";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalDEFAULTCOMPLETEDCACHETTL(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::DEFAULT_INIT_TIMEOUT (const, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalDEFAULTINITTIMEOUT(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "const", symbol_name: "DEFAULT_INIT_TIMEOUT", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalDEFAULTINITTIMEOUT(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalDEFAULTINITTIMEOUT(): []const u8 {
    return "const";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalDEFAULTINITTIMEOUT(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.local::create_local_session (fn, file 2139 LOC)
pub fn spec25_TransportStreamableHttpServerSessionLocalCreateLocalSession(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.local", item_kind: "fn", symbol_name: "create_local_session", upstream_file_loc: 2139, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionLocalCreateLocalSession(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionLocalCreateLocalSession(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionLocalCreateLocalSession(): []const u8 {
    return "transport.streamable_http_server.session.local";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.never::ErrorSessionManagementNotSupported (struct, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionNeverErrorSessionManagementNotSupported(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.never", item_kind: "struct", symbol_name: "ErrorSessionManagementNotSupported", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionNeverErrorSessionManagementNotSupported(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionNeverErrorSessionManagementNotSupported(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionNeverErrorSessionManagementNotSupported(): []const u8 {
    return "transport.streamable_http_server.session.never";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.never::NeverSessionManager (struct, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionNeverNeverSessionManager(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.never", item_kind: "struct", symbol_name: "NeverSessionManager", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionNeverNeverSessionManager(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionNeverNeverSessionManager(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionNeverNeverSessionManager(): []const u8 {
    return "transport.streamable_http_server.session.never";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.never::with_event_store (fn, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionNeverWithEventStore(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.never", item_kind: "fn", symbol_name: "with_event_store", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionNeverWithEventStore(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionNeverWithEventStore(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionNeverWithEventStore(): []const u8 {
    return "transport.streamable_http_server.session.never";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.never::NeverTransport (enum, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionNeverNeverTransport(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.never", item_kind: "enum", symbol_name: "NeverTransport", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionNeverNeverTransport(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionNeverNeverTransport(): []const u8 {
    return "enum";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionNeverNeverTransport(): []const u8 {
    return "transport.streamable_http_server.session.never";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::EventId (type, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreEventId(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "type", symbol_name: "EventId", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreEventId(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreEventId(): []const u8 {
    return "type";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreEventId(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::StreamId (type, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreStreamId(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "type", symbol_name: "StreamId", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreStreamId(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreStreamId(): []const u8 {
    return "type";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreStreamId(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::EventStream (type, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreEventStream(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "type", symbol_name: "EventStream", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreEventStream(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreEventStream(): []const u8 {
    return "type";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreEventStream(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::EventStoreError (type, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreEventStoreError(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "type", symbol_name: "EventStoreError", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreEventStoreError(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreEventStoreError(): []const u8 {
    return "type";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreEventStoreError(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::EventStore (trait, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreEventStore(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "trait", symbol_name: "EventStore", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreEventStore(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreEventStore(): []const u8 {
    return "trait";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreEventStore(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::SessionState (struct, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreSessionState(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "struct", symbol_name: "SessionState", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreSessionState(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreSessionState(): []const u8 {
    return "struct";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreSessionState(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::new (fn, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreNew(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "fn", symbol_name: "new", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreNew(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreNew(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::SessionStoreError (type, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreSessionStoreError(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "type", symbol_name: "SessionStoreError", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreSessionStoreError(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreSessionStoreError(): []const u8 {
    return "type";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreSessionStoreError(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session.store::SessionStore (trait, file 126 LOC)
pub fn spec25_TransportStreamableHttpServerSessionStoreSessionStore(): RmcpSpec25Entry {
    return RmcpSpec25Entry { module_path: "transport.streamable_http_server.session.store", item_kind: "trait", symbol_name: "SessionStore", upstream_file_loc: 126, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_25_TransportStreamableHttpServerSessionStoreSessionStore(): bool {
    return true;
}

pub fn kindOf_25_TransportStreamableHttpServerSessionStoreSessionStore(): []const u8 {
    return "trait";
}

pub fn moduleOf_25_TransportStreamableHttpServerSessionStoreSessionStore(): []const u8 {
    return "transport.streamable_http_server.session.store";
}

pub const RMCP_SPEC_25_COUNT: usize = 40;

pub fn lookupRmcpSpec25(qualified: []const u8): (RmcpSpec25Entry)? {
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_json_response")) { return spec25_TransportStreamableHttpServerTowerWithJsonResponse(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_cancellation_token")) { return spec25_TransportStreamableHttpServerTowerWithCancellationToken(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_max_request_body_bytes")) { return spec25_TransportStreamableHttpServerTowerWithMaxRequestBodyBytes(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_stateless_protocol_metadata_required")) { return spec25_TransportStreamableHttpServerTowerWithStatelessProtocolMetadataRequired(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::StreamableHttpService")) { return spec25_TransportStreamableHttpServerTowerStreamableHttpService(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::new")) { return spec25_TransportStreamableHttpServerTowerNew(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::LocalSessionManager")) { return spec25_TransportStreamableHttpServerSessionLocalLocalSessionManager(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::with_event_store")) { return spec25_TransportStreamableHttpServerSessionLocalWithEventStore(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::LocalSessionManagerError")) { return spec25_TransportStreamableHttpServerSessionLocalLocalSessionManagerError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::EventId")) { return spec25_TransportStreamableHttpServerSessionLocalEventId(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::EventIdParseError")) { return spec25_TransportStreamableHttpServerSessionLocalEventIdParseError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::LocalSessionWorker")) { return spec25_TransportStreamableHttpServerSessionLocalLocalSessionWorker(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::id")) { return spec25_TransportStreamableHttpServerSessionLocalId(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::SessionError")) { return spec25_TransportStreamableHttpServerSessionLocalSessionError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::StreamableHttpMessageReceiver")) { return spec25_TransportStreamableHttpServerSessionLocalStreamableHttpMessageReceiver(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::SessionEvent")) { return spec25_TransportStreamableHttpServerSessionLocalSessionEvent(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::SessionQuitReason")) { return spec25_TransportStreamableHttpServerSessionLocalSessionQuitReason(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::LocalSessionHandle")) { return spec25_TransportStreamableHttpServerSessionLocalLocalSessionHandle(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::SessionTransport")) { return spec25_TransportStreamableHttpServerSessionLocalSessionTransport(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::LocalSessionWorkerError")) { return spec25_TransportStreamableHttpServerSessionLocalLocalSessionWorkerError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::SessionConfig")) { return spec25_TransportStreamableHttpServerSessionLocalSessionConfig(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::DEFAULT_CHANNEL_CAPACITY")) { return spec25_TransportStreamableHttpServerSessionLocalDEFAULTCHANNELCAPACITY(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::DEFAULT_KEEP_ALIVE")) { return spec25_TransportStreamableHttpServerSessionLocalDEFAULTKEEPALIVE(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::DEFAULT_SSE_RETRY")) { return spec25_TransportStreamableHttpServerSessionLocalDEFAULTSSERETRY(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::DEFAULT_COMPLETED_CACHE_TTL")) { return spec25_TransportStreamableHttpServerSessionLocalDEFAULTCOMPLETEDCACHETTL(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::DEFAULT_INIT_TIMEOUT")) { return spec25_TransportStreamableHttpServerSessionLocalDEFAULTINITTIMEOUT(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.local::create_local_session")) { return spec25_TransportStreamableHttpServerSessionLocalCreateLocalSession(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.never::ErrorSessionManagementNotSupported")) { return spec25_TransportStreamableHttpServerSessionNeverErrorSessionManagementNotSupported(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.never::NeverSessionManager")) { return spec25_TransportStreamableHttpServerSessionNeverNeverSessionManager(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.never::with_event_store")) { return spec25_TransportStreamableHttpServerSessionNeverWithEventStore(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.never::NeverTransport")) { return spec25_TransportStreamableHttpServerSessionNeverNeverTransport(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::EventId")) { return spec25_TransportStreamableHttpServerSessionStoreEventId(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::StreamId")) { return spec25_TransportStreamableHttpServerSessionStoreStreamId(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::EventStream")) { return spec25_TransportStreamableHttpServerSessionStoreEventStream(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::EventStoreError")) { return spec25_TransportStreamableHttpServerSessionStoreEventStoreError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::EventStore")) { return spec25_TransportStreamableHttpServerSessionStoreEventStore(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::SessionState")) { return spec25_TransportStreamableHttpServerSessionStoreSessionState(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::new")) { return spec25_TransportStreamableHttpServerSessionStoreNew(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::SessionStoreError")) { return spec25_TransportStreamableHttpServerSessionStoreSessionStoreError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session.store::SessionStore")) { return spec25_TransportStreamableHttpServerSessionStoreSessionStore(); }
    return null;
}
