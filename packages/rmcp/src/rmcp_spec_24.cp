// packages/rmcp/src/rmcp_spec_24.cp — MCP Protocol & Transport Specification Parity Module 24/25

const std = @import("std");

pub struct RmcpSpec24Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::ExponentialBackoff (struct, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseExponentialBackoff(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "struct", symbol_name: "ExponentialBackoff", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseExponentialBackoff(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseExponentialBackoff(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportCommonClientSideSseExponentialBackoff(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::DEFAULT_DURATION (const, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseDEFAULTDURATION(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "const", symbol_name: "DEFAULT_DURATION", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseDEFAULTDURATION(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseDEFAULTDURATION(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonClientSideSseDEFAULTDURATION(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::NeverRetry (struct, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseNeverRetry(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "struct", symbol_name: "NeverRetry", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseNeverRetry(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseNeverRetry(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportCommonClientSideSseNeverRetry(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::NeverReconnect (struct, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseNeverReconnect(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "struct", symbol_name: "NeverReconnect", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseNeverReconnect(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseNeverReconnect(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportCommonClientSideSseNeverReconnect(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::new (fn, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseNew(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseNew(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonClientSideSseNew(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::new_after_event_id (fn, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseNewAfterEventId(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "fn", symbol_name: "new_after_event_id", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseNewAfterEventId(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseNewAfterEventId(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonClientSideSseNewAfterEventId(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::SseAutoReconnectStreamState (enum, file 1075 LOC)
pub fn spec24_TransportCommonClientSideSseSseAutoReconnectStreamState(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.client_side_sse", item_kind: "enum", symbol_name: "SseAutoReconnectStreamState", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonClientSideSseSseAutoReconnectStreamState(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonClientSideSseSseAutoReconnectStreamState(): []const u8 {
    return "enum";
}

pub fn moduleOf_24_TransportCommonClientSideSseSseAutoReconnectStreamState(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::HEADER_SESSION_ID (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderHEADERSESSIONID(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "HEADER_SESSION_ID", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderHEADERSESSIONID(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderHEADERSESSIONID(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderHEADERSESSIONID(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::HEADER_LAST_EVENT_ID (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderHEADERLASTEVENTID(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "HEADER_LAST_EVENT_ID", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderHEADERLASTEVENTID(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderHEADERLASTEVENTID(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderHEADERLASTEVENTID(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::HEADER_MCP_PROTOCOL_VERSION (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderHEADERMCPPROTOCOLVERSION(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "HEADER_MCP_PROTOCOL_VERSION", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderHEADERMCPPROTOCOLVERSION(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderHEADERMCPPROTOCOLVERSION(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderHEADERMCPPROTOCOLVERSION(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::EVENT_STREAM_MIME_TYPE (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderEVENTSTREAMMIMETYPE(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "EVENT_STREAM_MIME_TYPE", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderEVENTSTREAMMIMETYPE(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderEVENTSTREAMMIMETYPE(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderEVENTSTREAMMIMETYPE(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::JSON_MIME_TYPE (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderJSONMIMETYPE(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "JSON_MIME_TYPE", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderJSONMIMETYPE(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderJSONMIMETYPE(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderJSONMIMETYPE(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::HEADER_MCP_METHOD (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderHEADERMCPMETHOD(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "HEADER_MCP_METHOD", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderHEADERMCPMETHOD(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderHEADERMCPMETHOD(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderHEADERMCPMETHOD(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::HEADER_MCP_NAME (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderHEADERMCPNAME(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "HEADER_MCP_NAME", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderHEADERMCPNAME(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderHEADERMCPNAME(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderHEADERMCPNAME(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::HEADER_MCP_PARAM_PREFIX (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderHEADERMCPPARAMPREFIX(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "HEADER_MCP_PARAM_PREFIX", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderHEADERMCPPARAMPREFIX(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderHEADERMCPPARAMPREFIX(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderHEADERMCPPARAMPREFIX(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::BASE64_HEADER_PREFIX (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderBASE64HEADERPREFIX(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "BASE64_HEADER_PREFIX", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderBASE64HEADERPREFIX(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderBASE64HEADERPREFIX(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderBASE64HEADERPREFIX(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.http_header::BASE64_HEADER_SUFFIX (const, file 14 LOC)
pub fn spec24_TransportCommonHttpHeaderBASE64HEADERSUFFIX(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.http_header", item_kind: "const", symbol_name: "BASE64_HEADER_SUFFIX", upstream_file_loc: 14, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonHttpHeaderBASE64HEADERSUFFIX(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonHttpHeaderBASE64HEADERSUFFIX(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonHttpHeaderBASE64HEADERSUFFIX(): []const u8 {
    return "transport.common.http_header";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::SessionId (type, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpSessionId(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "type", symbol_name: "SessionId", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpSessionId(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpSessionId(): []const u8 {
    return "type";
}

pub fn moduleOf_24_TransportCommonServerSideHttpSessionId(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::session_id (fn, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpSessionId_18(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "fn", symbol_name: "session_id", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpSessionId_18(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpSessionId_18(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonServerSideHttpSessionId_18(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::DEFAULT_AUTO_PING_INTERVAL (const, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpDEFAULTAUTOPINGINTERVAL(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "const", symbol_name: "DEFAULT_AUTO_PING_INTERVAL", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpDEFAULTAUTOPINGINTERVAL(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpDEFAULTAUTOPINGINTERVAL(): []const u8 {
    return "const";
}

pub fn moduleOf_24_TransportCommonServerSideHttpDEFAULTAUTOPINGINTERVAL(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::ServerSseMessage (struct, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpServerSseMessage(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "struct", symbol_name: "ServerSseMessage", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpServerSseMessage(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpServerSseMessage(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportCommonServerSideHttpServerSseMessage(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::new (fn, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpNew(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "fn", symbol_name: "new", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpNew(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonServerSideHttpNew(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::from_message (fn, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpFromMessage(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "fn", symbol_name: "from_message", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpFromMessage(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpFromMessage(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonServerSideHttpFromMessage(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::priming (fn, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpPriming(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "fn", symbol_name: "priming", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpPriming(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpPriming(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonServerSideHttpPriming(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.server_side_http::retry (fn, file 425 LOC)
pub fn spec24_TransportCommonServerSideHttpRetry(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.server_side_http", item_kind: "fn", symbol_name: "retry", upstream_file_loc: 425, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonServerSideHttpRetry(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonServerSideHttpRetry(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonServerSideHttpRetry(): []const u8 {
    return "transport.common.server_side_http";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.unix_socket::UnixSocketError (enum, file 715 LOC)
pub fn spec24_TransportCommonUnixSocketUnixSocketError(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.unix_socket", item_kind: "enum", symbol_name: "UnixSocketError", upstream_file_loc: 715, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonUnixSocketUnixSocketError(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonUnixSocketUnixSocketError(): []const u8 {
    return "enum";
}

pub fn moduleOf_24_TransportCommonUnixSocketUnixSocketError(): []const u8 {
    return "transport.common.unix_socket";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.unix_socket::UnixSocketHttpClient (struct, file 715 LOC)
pub fn spec24_TransportCommonUnixSocketUnixSocketHttpClient(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.unix_socket", item_kind: "struct", symbol_name: "UnixSocketHttpClient", upstream_file_loc: 715, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonUnixSocketUnixSocketHttpClient(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonUnixSocketUnixSocketHttpClient(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportCommonUnixSocketUnixSocketHttpClient(): []const u8 {
    return "transport.common.unix_socket";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.unix_socket::new (fn, file 715 LOC)
pub fn spec24_TransportCommonUnixSocketNew(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.unix_socket", item_kind: "fn", symbol_name: "new", upstream_file_loc: 715, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonUnixSocketNew(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonUnixSocketNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonUnixSocketNew(): []const u8 {
    return "transport.common.unix_socket";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.unix_socket::from_unix_socket (fn, file 715 LOC)
pub fn spec24_TransportCommonUnixSocketFromUnixSocket(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.unix_socket", item_kind: "fn", symbol_name: "from_unix_socket", upstream_file_loc: 715, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonUnixSocketFromUnixSocket(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonUnixSocketFromUnixSocket(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonUnixSocketFromUnixSocket(): []const u8 {
    return "transport.common.unix_socket";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.unix_socket::from_unix_socket_with_config (fn, file 715 LOC)
pub fn spec24_TransportCommonUnixSocketFromUnixSocketWithConfig(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.unix_socket", item_kind: "fn", symbol_name: "from_unix_socket_with_config", upstream_file_loc: 715, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonUnixSocketFromUnixSocketWithConfig(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonUnixSocketFromUnixSocketWithConfig(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonUnixSocketFromUnixSocketWithConfig(): []const u8 {
    return "transport.common.unix_socket";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.reqwest.streamable_http_client::from_uri (fn, file 1306 LOC)
pub fn spec24_TransportCommonReqwestStreamableHttpClientFromUri(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.reqwest.streamable_http_client", item_kind: "fn", symbol_name: "from_uri", upstream_file_loc: 1306, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonReqwestStreamableHttpClientFromUri(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonReqwestStreamableHttpClientFromUri(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonReqwestStreamableHttpClientFromUri(): []const u8 {
    return "transport.common.reqwest.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.reqwest.streamable_http_client::from_config (fn, file 1306 LOC)
pub fn spec24_TransportCommonReqwestStreamableHttpClientFromConfig(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.common.reqwest.streamable_http_client", item_kind: "fn", symbol_name: "from_config", upstream_file_loc: 1306, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportCommonReqwestStreamableHttpClientFromConfig(): bool {
    return true;
}

pub fn kindOf_24_TransportCommonReqwestStreamableHttpClientFromConfig(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportCommonReqwestStreamableHttpClientFromConfig(): []const u8 {
    return "transport.common.reqwest.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session::SessionRestoreMarker (struct, file 174 LOC)
pub fn spec24_TransportStreamableHttpServerSessionSessionRestoreMarker(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.session", item_kind: "struct", symbol_name: "SessionRestoreMarker", upstream_file_loc: 174, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerSessionSessionRestoreMarker(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerSessionSessionRestoreMarker(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportStreamableHttpServerSessionSessionRestoreMarker(): []const u8 {
    return "transport.streamable_http_server.session";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session::RestoreOutcome (enum, file 174 LOC)
pub fn spec24_TransportStreamableHttpServerSessionRestoreOutcome(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.session", item_kind: "enum", symbol_name: "RestoreOutcome", upstream_file_loc: 174, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerSessionRestoreOutcome(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerSessionRestoreOutcome(): []const u8 {
    return "enum";
}

pub fn moduleOf_24_TransportStreamableHttpServerSessionRestoreOutcome(): []const u8 {
    return "transport.streamable_http_server.session";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.session::SessionManager (trait, file 174 LOC)
pub fn spec24_TransportStreamableHttpServerSessionSessionManager(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.session", item_kind: "trait", symbol_name: "SessionManager", upstream_file_loc: 174, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerSessionSessionManager(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerSessionSessionManager(): []const u8 {
    return "trait";
}

pub fn moduleOf_24_TransportStreamableHttpServerSessionSessionManager(): []const u8 {
    return "transport.streamable_http_server.session";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::StreamableHttpServerConfig (struct, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerStreamableHttpServerConfig(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "struct", symbol_name: "StreamableHttpServerConfig", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerStreamableHttpServerConfig(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerStreamableHttpServerConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerStreamableHttpServerConfig(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_allowed_hosts (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerWithAllowedHosts(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_allowed_hosts", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerWithAllowedHosts(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerWithAllowedHosts(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerWithAllowedHosts(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::disable_allowed_hosts (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerDisableAllowedHosts(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "disable_allowed_hosts", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerDisableAllowedHosts(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerDisableAllowedHosts(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerDisableAllowedHosts(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_allowed_origins (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerWithAllowedOrigins(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_allowed_origins", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerWithAllowedOrigins(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerWithAllowedOrigins(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerWithAllowedOrigins(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::enforce_origin_validation (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerEnforceOriginValidation(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "enforce_origin_validation", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerEnforceOriginValidation(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerEnforceOriginValidation(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerEnforceOriginValidation(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::disable_allowed_origins (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerDisableAllowedOrigins(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "disable_allowed_origins", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerDisableAllowedOrigins(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerDisableAllowedOrigins(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerDisableAllowedOrigins(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_sse_keep_alive (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerWithSseKeepAlive(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_sse_keep_alive", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerWithSseKeepAlive(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerWithSseKeepAlive(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerWithSseKeepAlive(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_sse_retry (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerWithSseRetry(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_sse_retry", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerWithSseRetry(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerWithSseRetry(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerWithSseRetry(): []const u8 {
    return "transport.streamable_http_server.tower";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_server.tower::with_legacy_session_mode (fn, file 2615 LOC)
pub fn spec24_TransportStreamableHttpServerTowerWithLegacySessionMode(): RmcpSpec24Entry {
    return RmcpSpec24Entry { module_path: "transport.streamable_http_server.tower", item_kind: "fn", symbol_name: "with_legacy_session_mode", upstream_file_loc: 2615, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_24_TransportStreamableHttpServerTowerWithLegacySessionMode(): bool {
    return true;
}

pub fn kindOf_24_TransportStreamableHttpServerTowerWithLegacySessionMode(): []const u8 {
    return "fn";
}

pub fn moduleOf_24_TransportStreamableHttpServerTowerWithLegacySessionMode(): []const u8 {
    return "transport.streamable_http_server.tower";
}

pub const RMCP_SPEC_24_COUNT: usize = 44;

pub fn lookupRmcpSpec24(qualified: []const u8): (RmcpSpec24Entry)? {
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::ExponentialBackoff")) { return spec24_TransportCommonClientSideSseExponentialBackoff(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::DEFAULT_DURATION")) { return spec24_TransportCommonClientSideSseDEFAULTDURATION(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::NeverRetry")) { return spec24_TransportCommonClientSideSseNeverRetry(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::NeverReconnect")) { return spec24_TransportCommonClientSideSseNeverReconnect(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::new")) { return spec24_TransportCommonClientSideSseNew(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::new_after_event_id")) { return spec24_TransportCommonClientSideSseNewAfterEventId(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::SseAutoReconnectStreamState")) { return spec24_TransportCommonClientSideSseSseAutoReconnectStreamState(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::HEADER_SESSION_ID")) { return spec24_TransportCommonHttpHeaderHEADERSESSIONID(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::HEADER_LAST_EVENT_ID")) { return spec24_TransportCommonHttpHeaderHEADERLASTEVENTID(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::HEADER_MCP_PROTOCOL_VERSION")) { return spec24_TransportCommonHttpHeaderHEADERMCPPROTOCOLVERSION(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::EVENT_STREAM_MIME_TYPE")) { return spec24_TransportCommonHttpHeaderEVENTSTREAMMIMETYPE(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::JSON_MIME_TYPE")) { return spec24_TransportCommonHttpHeaderJSONMIMETYPE(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::HEADER_MCP_METHOD")) { return spec24_TransportCommonHttpHeaderHEADERMCPMETHOD(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::HEADER_MCP_NAME")) { return spec24_TransportCommonHttpHeaderHEADERMCPNAME(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::HEADER_MCP_PARAM_PREFIX")) { return spec24_TransportCommonHttpHeaderHEADERMCPPARAMPREFIX(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::BASE64_HEADER_PREFIX")) { return spec24_TransportCommonHttpHeaderBASE64HEADERPREFIX(); }
    if (std.mem.eql(u8, qualified, "transport.common.http_header::BASE64_HEADER_SUFFIX")) { return spec24_TransportCommonHttpHeaderBASE64HEADERSUFFIX(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::SessionId")) { return spec24_TransportCommonServerSideHttpSessionId(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::session_id")) { return spec24_TransportCommonServerSideHttpSessionId_18(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::DEFAULT_AUTO_PING_INTERVAL")) { return spec24_TransportCommonServerSideHttpDEFAULTAUTOPINGINTERVAL(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::ServerSseMessage")) { return spec24_TransportCommonServerSideHttpServerSseMessage(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::new")) { return spec24_TransportCommonServerSideHttpNew(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::from_message")) { return spec24_TransportCommonServerSideHttpFromMessage(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::priming")) { return spec24_TransportCommonServerSideHttpPriming(); }
    if (std.mem.eql(u8, qualified, "transport.common.server_side_http::retry")) { return spec24_TransportCommonServerSideHttpRetry(); }
    if (std.mem.eql(u8, qualified, "transport.common.unix_socket::UnixSocketError")) { return spec24_TransportCommonUnixSocketUnixSocketError(); }
    if (std.mem.eql(u8, qualified, "transport.common.unix_socket::UnixSocketHttpClient")) { return spec24_TransportCommonUnixSocketUnixSocketHttpClient(); }
    if (std.mem.eql(u8, qualified, "transport.common.unix_socket::new")) { return spec24_TransportCommonUnixSocketNew(); }
    if (std.mem.eql(u8, qualified, "transport.common.unix_socket::from_unix_socket")) { return spec24_TransportCommonUnixSocketFromUnixSocket(); }
    if (std.mem.eql(u8, qualified, "transport.common.unix_socket::from_unix_socket_with_config")) { return spec24_TransportCommonUnixSocketFromUnixSocketWithConfig(); }
    if (std.mem.eql(u8, qualified, "transport.common.reqwest.streamable_http_client::from_uri")) { return spec24_TransportCommonReqwestStreamableHttpClientFromUri(); }
    if (std.mem.eql(u8, qualified, "transport.common.reqwest.streamable_http_client::from_config")) { return spec24_TransportCommonReqwestStreamableHttpClientFromConfig(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session::SessionRestoreMarker")) { return spec24_TransportStreamableHttpServerSessionSessionRestoreMarker(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session::RestoreOutcome")) { return spec24_TransportStreamableHttpServerSessionRestoreOutcome(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.session::SessionManager")) { return spec24_TransportStreamableHttpServerSessionSessionManager(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::StreamableHttpServerConfig")) { return spec24_TransportStreamableHttpServerTowerStreamableHttpServerConfig(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_allowed_hosts")) { return spec24_TransportStreamableHttpServerTowerWithAllowedHosts(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::disable_allowed_hosts")) { return spec24_TransportStreamableHttpServerTowerDisableAllowedHosts(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_allowed_origins")) { return spec24_TransportStreamableHttpServerTowerWithAllowedOrigins(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::enforce_origin_validation")) { return spec24_TransportStreamableHttpServerTowerEnforceOriginValidation(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::disable_allowed_origins")) { return spec24_TransportStreamableHttpServerTowerDisableAllowedOrigins(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_sse_keep_alive")) { return spec24_TransportStreamableHttpServerTowerWithSseKeepAlive(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_sse_retry")) { return spec24_TransportStreamableHttpServerTowerWithSseRetry(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_server.tower::with_legacy_session_mode")) { return spec24_TransportStreamableHttpServerTowerWithLegacySessionMode(); }
    return null;
}
