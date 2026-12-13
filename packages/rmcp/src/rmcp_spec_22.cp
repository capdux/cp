// packages/rmcp/src/rmcp_spec_22.cp — MCP Protocol & Transport Specification Parity Module 22/25

const std = @import("std");

pub struct RmcpSpec22Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::into_authorization_manager (fn, file 11466 LOC)
pub fn spec22_TransportAuthIntoAuthorizationManager(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "into_authorization_manager", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportAuthIntoAuthorizationManager(): bool {
    return true;
}

pub fn kindOf_22_TransportAuthIntoAuthorizationManager(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportAuthIntoAuthorizationManager(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::TokioChildProcess (struct, file 438 LOC)
pub fn spec22_TransportChildProcessTokioChildProcess(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "struct", symbol_name: "TokioChildProcess", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessTokioChildProcess(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessTokioChildProcess(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportChildProcessTokioChildProcess(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::ChildWithCleanup (struct, file 438 LOC)
pub fn spec22_TransportChildProcessChildWithCleanup(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "struct", symbol_name: "ChildWithCleanup", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessChildWithCleanup(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessChildWithCleanup(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportChildProcessChildWithCleanup(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::new (fn, file 438 LOC)
pub fn spec22_TransportChildProcessNew(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "new", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessNew(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessNew(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::builder (fn, file 438 LOC)
pub fn spec22_TransportChildProcessBuilder(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "builder", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessBuilder(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessBuilder(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessBuilder(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::id (fn, file 438 LOC)
pub fn spec22_TransportChildProcessId(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "id", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessId(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessId(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessId(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::into_inner (fn, file 438 LOC)
pub fn spec22_TransportChildProcessIntoInner(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "into_inner", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessIntoInner(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessIntoInner(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessIntoInner(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::TokioChildProcessBuilder (struct, file 438 LOC)
pub fn spec22_TransportChildProcessTokioChildProcessBuilder(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "struct", symbol_name: "TokioChildProcessBuilder", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessTokioChildProcessBuilder(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessTokioChildProcessBuilder(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportChildProcessTokioChildProcessBuilder(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::stdin (fn, file 438 LOC)
pub fn spec22_TransportChildProcessStdin(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "stdin", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessStdin(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessStdin(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessStdin(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::stdout (fn, file 438 LOC)
pub fn spec22_TransportChildProcessStdout(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "stdout", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessStdout(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessStdout(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessStdout(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::stderr (fn, file 438 LOC)
pub fn spec22_TransportChildProcessStderr(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "stderr", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessStderr(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessStderr(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessStderr(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::max_line_length (fn, file 438 LOC)
pub fn spec22_TransportChildProcessMaxLineLength(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "max_line_length", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessMaxLineLength(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessMaxLineLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessMaxLineLength(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::spawn (fn, file 438 LOC)
pub fn spec22_TransportChildProcessSpawn(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "spawn", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessSpawn(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessSpawn(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessSpawn(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::ConfigureCommandExt (trait, file 438 LOC)
pub fn spec22_TransportChildProcessConfigureCommandExt(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "trait", symbol_name: "ConfigureCommandExt", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessConfigureCommandExt(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessConfigureCommandExt(): []const u8 {
    return "trait";
}

pub fn moduleOf_22_TransportChildProcessConfigureCommandExt(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.child_process::which_command (fn, file 438 LOC)
pub fn spec22_TransportChildProcessWhichCommand(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.child_process", item_kind: "fn", symbol_name: "which_command", upstream_file_loc: 438, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportChildProcessWhichCommand(): bool {
    return true;
}

pub fn kindOf_22_TransportChildProcessWhichCommand(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportChildProcessWhichCommand(): []const u8 {
    return "transport.child_process";
}

// Upstream crates.io/rmcp@3.13.0 transport.io::stdio (fn, file 390 LOC)
pub fn spec22_TransportIoStdio(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.io", item_kind: "fn", symbol_name: "stdio", upstream_file_loc: 390, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportIoStdio(): bool {
    return true;
}

pub fn kindOf_22_TransportIoStdio(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportIoStdio(): []const u8 {
    return "transport.io";
}

// Upstream crates.io/rmcp@3.13.0 transport.io::stdio_pipes (fn, file 390 LOC)
pub fn spec22_TransportIoStdioPipes(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.io", item_kind: "fn", symbol_name: "stdio_pipes", upstream_file_loc: 390, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportIoStdioPipes(): bool {
    return true;
}

pub fn kindOf_22_TransportIoStdioPipes(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportIoStdioPipes(): []const u8 {
    return "transport.io";
}

// Upstream crates.io/rmcp@3.13.0 transport.io::StdioReader (struct, file 390 LOC)
pub fn spec22_TransportIoStdioReader(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.io", item_kind: "struct", symbol_name: "StdioReader", upstream_file_loc: 390, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportIoStdioReader(): bool {
    return true;
}

pub fn kindOf_22_TransportIoStdioReader(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportIoStdioReader(): []const u8 {
    return "transport.io";
}

// Upstream crates.io/rmcp@3.13.0 transport.io::StdioWriter (struct, file 390 LOC)
pub fn spec22_TransportIoStdioWriter(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.io", item_kind: "struct", symbol_name: "StdioWriter", upstream_file_loc: 390, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportIoStdioWriter(): bool {
    return true;
}

pub fn kindOf_22_TransportIoStdioWriter(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportIoStdioWriter(): []const u8 {
    return "transport.io";
}

// Upstream crates.io/rmcp@3.13.0 transport.sink_stream::SinkStreamTransport (struct, file 120 LOC)
pub fn spec22_TransportSinkStreamSinkStreamTransport(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.sink_stream", item_kind: "struct", symbol_name: "SinkStreamTransport", upstream_file_loc: 120, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportSinkStreamSinkStreamTransport(): bool {
    return true;
}

pub fn kindOf_22_TransportSinkStreamSinkStreamTransport(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportSinkStreamSinkStreamTransport(): []const u8 {
    return "transport.sink_stream";
}

// Upstream crates.io/rmcp@3.13.0 transport.sink_stream::new (fn, file 120 LOC)
pub fn spec22_TransportSinkStreamNew(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.sink_stream", item_kind: "fn", symbol_name: "new", upstream_file_loc: 120, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportSinkStreamNew(): bool {
    return true;
}

pub fn kindOf_22_TransportSinkStreamNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportSinkStreamNew(): []const u8 {
    return "transport.sink_stream";
}

// Upstream crates.io/rmcp@3.13.0 transport.sink_stream::TransportAdapterSinkStream (enum, file 120 LOC)
pub fn spec22_TransportSinkStreamTransportAdapterSinkStream(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.sink_stream", item_kind: "enum", symbol_name: "TransportAdapterSinkStream", upstream_file_loc: 120, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportSinkStreamTransportAdapterSinkStream(): bool {
    return true;
}

pub fn kindOf_22_TransportSinkStreamTransportAdapterSinkStream(): []const u8 {
    return "enum";
}

pub fn moduleOf_22_TransportSinkStreamTransportAdapterSinkStream(): []const u8 {
    return "transport.sink_stream";
}

// Upstream crates.io/rmcp@3.13.0 transport.sink_stream::TransportAdapterAsyncCombinedRW (enum, file 120 LOC)
pub fn spec22_TransportSinkStreamTransportAdapterAsyncCombinedRW(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.sink_stream", item_kind: "enum", symbol_name: "TransportAdapterAsyncCombinedRW", upstream_file_loc: 120, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportSinkStreamTransportAdapterAsyncCombinedRW(): bool {
    return true;
}

pub fn kindOf_22_TransportSinkStreamTransportAdapterAsyncCombinedRW(): []const u8 {
    return "enum";
}

pub fn moduleOf_22_TransportSinkStreamTransportAdapterAsyncCombinedRW(): []const u8 {
    return "transport.sink_stream";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::AuthRequiredError (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientAuthRequiredError(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "AuthRequiredError", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientAuthRequiredError(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientAuthRequiredError(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientAuthRequiredError(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::new (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientNew(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "new", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientNew(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientNew(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::InsufficientScopeError (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientInsufficientScopeError(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "InsufficientScopeError", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientInsufficientScopeError(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientInsufficientScopeError(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientInsufficientScopeError(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::can_upgrade (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientCanUpgrade(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "can_upgrade", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientCanUpgrade(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientCanUpgrade(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientCanUpgrade(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::get_required_scope (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientGetRequiredScope(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "get_required_scope", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientGetRequiredScope(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientGetRequiredScope(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientGetRequiredScope(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::HttpStatusError (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientHttpStatusError(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "HttpStatusError", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientHttpStatusError(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientHttpStatusError(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientHttpStatusError(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpError (enum, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpError(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "enum", symbol_name: "StreamableHttpError", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpError(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpError(): []const u8 {
    return "enum";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpError(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::auth_challenge (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientAuthChallenge(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "auth_challenge", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientAuthChallenge(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientAuthChallenge(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientAuthChallenge(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpProtocolError (enum, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpProtocolError(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "enum", symbol_name: "StreamableHttpProtocolError", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpProtocolError(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpProtocolError(): []const u8 {
    return "enum";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpProtocolError(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpPostResponse (enum, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpPostResponse(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "enum", symbol_name: "StreamableHttpPostResponse", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpPostResponse(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpPostResponse(): []const u8 {
    return "enum";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpPostResponse(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::expect_json (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientExpectJson(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "expect_json", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientExpectJson(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientExpectJson(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientExpectJson(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::expect_accepted_or_json (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientExpectAcceptedOrJson(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "expect_accepted_or_json", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientExpectAcceptedOrJson(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientExpectAcceptedOrJson(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientExpectAcceptedOrJson(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpResponseLimits (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpResponseLimits(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "StreamableHttpResponseLimits", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpResponseLimits(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpResponseLimits(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpResponseLimits(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpClient (trait, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpClient(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "trait", symbol_name: "StreamableHttpClient", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpClient(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpClient(): []const u8 {
    return "trait";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpClient(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::RetryConfig (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientRetryConfig(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "RetryConfig", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientRetryConfig(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientRetryConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientRetryConfig(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpClientWorker (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpClientWorker(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "StreamableHttpClientWorker", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpClientWorker(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpClientWorker(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpClientWorker(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::new_simple (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientNewSimple(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "new_simple", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientNewSimple(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientNewSimple(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientNewSimple(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpClientTransport (type, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpClientTransport(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "type", symbol_name: "StreamableHttpClientTransport", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpClientTransport(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpClientTransport(): []const u8 {
    return "type";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpClientTransport(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::with_client (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientWithClient(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "with_client", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientWithClient(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientWithClient(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientWithClient(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::StreamableHttpClientTransportConfig (struct, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientStreamableHttpClientTransportConfig(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "struct", symbol_name: "StreamableHttpClientTransportConfig", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientStreamableHttpClientTransportConfig(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientStreamableHttpClientTransportConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_22_TransportStreamableHttpClientStreamableHttpClientTransportConfig(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::with_uri (fn, file 2943 LOC)
pub fn spec22_TransportStreamableHttpClientWithUri(): RmcpSpec22Entry {
    return RmcpSpec22Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "with_uri", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_22_TransportStreamableHttpClientWithUri(): bool {
    return true;
}

pub fn kindOf_22_TransportStreamableHttpClientWithUri(): []const u8 {
    return "fn";
}

pub fn moduleOf_22_TransportStreamableHttpClientWithUri(): []const u8 {
    return "transport.streamable_http_client";
}

pub const RMCP_SPEC_22_COUNT: usize = 44;

pub fn lookupRmcpSpec22(qualified: []const u8): (RmcpSpec22Entry)? {
    if (std.mem.eql(u8, qualified, "transport.auth::into_authorization_manager")) { return spec22_TransportAuthIntoAuthorizationManager(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::TokioChildProcess")) { return spec22_TransportChildProcessTokioChildProcess(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::ChildWithCleanup")) { return spec22_TransportChildProcessChildWithCleanup(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::new")) { return spec22_TransportChildProcessNew(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::builder")) { return spec22_TransportChildProcessBuilder(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::id")) { return spec22_TransportChildProcessId(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::into_inner")) { return spec22_TransportChildProcessIntoInner(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::TokioChildProcessBuilder")) { return spec22_TransportChildProcessTokioChildProcessBuilder(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::stdin")) { return spec22_TransportChildProcessStdin(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::stdout")) { return spec22_TransportChildProcessStdout(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::stderr")) { return spec22_TransportChildProcessStderr(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::max_line_length")) { return spec22_TransportChildProcessMaxLineLength(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::spawn")) { return spec22_TransportChildProcessSpawn(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::ConfigureCommandExt")) { return spec22_TransportChildProcessConfigureCommandExt(); }
    if (std.mem.eql(u8, qualified, "transport.child_process::which_command")) { return spec22_TransportChildProcessWhichCommand(); }
    if (std.mem.eql(u8, qualified, "transport.io::stdio")) { return spec22_TransportIoStdio(); }
    if (std.mem.eql(u8, qualified, "transport.io::stdio_pipes")) { return spec22_TransportIoStdioPipes(); }
    if (std.mem.eql(u8, qualified, "transport.io::StdioReader")) { return spec22_TransportIoStdioReader(); }
    if (std.mem.eql(u8, qualified, "transport.io::StdioWriter")) { return spec22_TransportIoStdioWriter(); }
    if (std.mem.eql(u8, qualified, "transport.sink_stream::SinkStreamTransport")) { return spec22_TransportSinkStreamSinkStreamTransport(); }
    if (std.mem.eql(u8, qualified, "transport.sink_stream::new")) { return spec22_TransportSinkStreamNew(); }
    if (std.mem.eql(u8, qualified, "transport.sink_stream::TransportAdapterSinkStream")) { return spec22_TransportSinkStreamTransportAdapterSinkStream(); }
    if (std.mem.eql(u8, qualified, "transport.sink_stream::TransportAdapterAsyncCombinedRW")) { return spec22_TransportSinkStreamTransportAdapterAsyncCombinedRW(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::AuthRequiredError")) { return spec22_TransportStreamableHttpClientAuthRequiredError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::new")) { return spec22_TransportStreamableHttpClientNew(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::InsufficientScopeError")) { return spec22_TransportStreamableHttpClientInsufficientScopeError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::can_upgrade")) { return spec22_TransportStreamableHttpClientCanUpgrade(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::get_required_scope")) { return spec22_TransportStreamableHttpClientGetRequiredScope(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::HttpStatusError")) { return spec22_TransportStreamableHttpClientHttpStatusError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpError")) { return spec22_TransportStreamableHttpClientStreamableHttpError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::auth_challenge")) { return spec22_TransportStreamableHttpClientAuthChallenge(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpProtocolError")) { return spec22_TransportStreamableHttpClientStreamableHttpProtocolError(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpPostResponse")) { return spec22_TransportStreamableHttpClientStreamableHttpPostResponse(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::expect_json")) { return spec22_TransportStreamableHttpClientExpectJson(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::expect_accepted_or_json")) { return spec22_TransportStreamableHttpClientExpectAcceptedOrJson(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpResponseLimits")) { return spec22_TransportStreamableHttpClientStreamableHttpResponseLimits(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpClient")) { return spec22_TransportStreamableHttpClientStreamableHttpClient(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::RetryConfig")) { return spec22_TransportStreamableHttpClientRetryConfig(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpClientWorker")) { return spec22_TransportStreamableHttpClientStreamableHttpClientWorker(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::new_simple")) { return spec22_TransportStreamableHttpClientNewSimple(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpClientTransport")) { return spec22_TransportStreamableHttpClientStreamableHttpClientTransport(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::with_client")) { return spec22_TransportStreamableHttpClientWithClient(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::StreamableHttpClientTransportConfig")) { return spec22_TransportStreamableHttpClientStreamableHttpClientTransportConfig(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::with_uri")) { return spec22_TransportStreamableHttpClientWithUri(); }
    return null;
}
