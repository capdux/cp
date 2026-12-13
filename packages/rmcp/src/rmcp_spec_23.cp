// packages/rmcp/src/rmcp_spec_23.cp — MCP Protocol & Transport Specification Parity Module 23/25

const std = @import("std");

pub struct RmcpSpec23Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::max_concurrent_requests (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientMaxConcurrentRequests(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "max_concurrent_requests", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientMaxConcurrentRequests(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientMaxConcurrentRequests(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientMaxConcurrentRequests(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::control_request_timeout (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientControlRequestTimeout(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "control_request_timeout", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientControlRequestTimeout(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientControlRequestTimeout(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientControlRequestTimeout(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::session_recovery_timeout (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientSessionRecoveryTimeout(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "session_recovery_timeout", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientSessionRecoveryTimeout(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientSessionRecoveryTimeout(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientSessionRecoveryTimeout(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::auth_header (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientAuthHeader(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "auth_header", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientAuthHeader(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientAuthHeader(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientAuthHeader(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::custom_headers (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientCustomHeaders(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "custom_headers", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientCustomHeaders(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientCustomHeaders(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientCustomHeaders(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::max_sse_event_size (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientMaxSseEventSize(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "max_sse_event_size", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientMaxSseEventSize(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientMaxSseEventSize(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientMaxSseEventSize(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::max_json_response_size (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientMaxJsonResponseSize(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "max_json_response_size", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientMaxJsonResponseSize(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientMaxJsonResponseSize(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientMaxJsonResponseSize(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::max_error_response_size (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientMaxErrorResponseSize(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "max_error_response_size", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientMaxErrorResponseSize(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientMaxErrorResponseSize(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientMaxErrorResponseSize(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.streamable_http_client::reinit_on_expired_session (fn, file 2943 LOC)
pub fn spec23_TransportStreamableHttpClientReinitOnExpiredSession(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.streamable_http_client", item_kind: "fn", symbol_name: "reinit_on_expired_session", upstream_file_loc: 2943, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportStreamableHttpClientReinitOnExpiredSession(): bool {
    return true;
}

pub fn kindOf_23_TransportStreamableHttpClientReinitOnExpiredSession(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportStreamableHttpClientReinitOnExpiredSession(): []const u8 {
    return "transport.streamable_http_client";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::WorkerQuitReason (enum, file 554 LOC)
pub fn spec23_TransportWorkerWorkerQuitReason(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "enum", symbol_name: "WorkerQuitReason", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorkerQuitReason(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorkerQuitReason(): []const u8 {
    return "enum";
}

pub fn moduleOf_23_TransportWorkerWorkerQuitReason(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::fatal (fn, file 554 LOC)
pub fn spec23_TransportWorkerFatal(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "fatal", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerFatal(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerFatal(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerFatal(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::fatal_context (fn, file 554 LOC)
pub fn spec23_TransportWorkerFatalContext(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "fatal_context", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerFatalContext(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerFatalContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerFatalContext(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::Worker (trait, file 554 LOC)
pub fn spec23_TransportWorkerWorker(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "trait", symbol_name: "Worker", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorker(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorker(): []const u8 {
    return "trait";
}

pub fn moduleOf_23_TransportWorkerWorker(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::WorkerSendRequest (struct, file 554 LOC)
pub fn spec23_TransportWorkerWorkerSendRequest(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "struct", symbol_name: "WorkerSendRequest", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorkerSendRequest(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorkerSendRequest(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportWorkerWorkerSendRequest(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::cancellation_token (fn, file 554 LOC)
pub fn spec23_TransportWorkerCancellationToken(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "cancellation_token", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerCancellationToken(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerCancellationToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerCancellationToken(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::control_generation (fn, file 554 LOC)
pub fn spec23_TransportWorkerControlGeneration(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "control_generation", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerControlGeneration(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerControlGeneration(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerControlGeneration(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::WorkerTransport (struct, file 554 LOC)
pub fn spec23_TransportWorkerWorkerTransport(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "struct", symbol_name: "WorkerTransport", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorkerTransport(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorkerTransport(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportWorkerWorkerTransport(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::WorkerConfig (struct, file 554 LOC)
pub fn spec23_TransportWorkerWorkerConfig(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "struct", symbol_name: "WorkerConfig", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorkerConfig(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorkerConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportWorkerWorkerConfig(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::WorkerAdapter (enum, file 554 LOC)
pub fn spec23_TransportWorkerWorkerAdapter(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "enum", symbol_name: "WorkerAdapter", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorkerAdapter(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorkerAdapter(): []const u8 {
    return "enum";
}

pub fn moduleOf_23_TransportWorkerWorkerAdapter(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::cancel_token (fn, file 554 LOC)
pub fn spec23_TransportWorkerCancelToken(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "cancel_token", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerCancelToken(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerCancelToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerCancelToken(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::spawn (fn, file 554 LOC)
pub fn spec23_TransportWorkerSpawn(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "spawn", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerSpawn(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerSpawn(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerSpawn(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::spawn_with_ct (fn, file 554 LOC)
pub fn spec23_TransportWorkerSpawnWithCt(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "spawn_with_ct", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerSpawnWithCt(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerSpawnWithCt(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerSpawnWithCt(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::SendRequest (struct, file 554 LOC)
pub fn spec23_TransportWorkerSendRequest(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "struct", symbol_name: "SendRequest", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerSendRequest(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerSendRequest(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportWorkerSendRequest(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::WorkerContext (struct, file 554 LOC)
pub fn spec23_TransportWorkerWorkerContext(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "struct", symbol_name: "WorkerContext", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerWorkerContext(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerWorkerContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportWorkerWorkerContext(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.worker::advance_control_generation (fn, file 554 LOC)
pub fn spec23_TransportWorkerAdvanceControlGeneration(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.worker", item_kind: "fn", symbol_name: "advance_control_generation", upstream_file_loc: 554, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportWorkerAdvanceControlGeneration(): bool {
    return true;
}

pub fn kindOf_23_TransportWorkerAdvanceControlGeneration(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportWorkerAdvanceControlGeneration(): []const u8 {
    return "transport.worker";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaClientAuthentication (enum, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaClientAuthentication(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "enum", symbol_name: "EmaClientAuthentication", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaClientAuthentication(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaClientAuthentication(): []const u8 {
    return "enum";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaClientAuthentication(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaClientAssertion (struct, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaClientAssertion(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "struct", symbol_name: "EmaClientAssertion", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaClientAssertion(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaClientAssertion(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaClientAssertion(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::new (fn, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseNew(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "fn", symbol_name: "new", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseNew(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportAuthEnterpriseNew(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaClientAssertionProvider (trait, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaClientAssertionProvider(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "trait", symbol_name: "EmaClientAssertionProvider", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaClientAssertionProvider(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaClientAssertionProvider(): []const u8 {
    return "trait";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaClientAssertionProvider(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaAuthorizationServer (struct, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaAuthorizationServer(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "struct", symbol_name: "EmaAuthorizationServer", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaAuthorizationServer(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaAuthorizationServer(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaAuthorizationServer(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::with_client_authentication (fn, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseWithClientAuthentication(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "fn", symbol_name: "with_client_authentication", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseWithClientAuthentication(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseWithClientAuthentication(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportAuthEnterpriseWithClientAuthentication(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaExchangeRequest (struct, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaExchangeRequest(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "struct", symbol_name: "EmaExchangeRequest", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaExchangeRequest(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaExchangeRequest(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaExchangeRequest(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::new_with_id_token (fn, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseNewWithIdToken(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "fn", symbol_name: "new_with_id_token", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseNewWithIdToken(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseNewWithIdToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportAuthEnterpriseNewWithIdToken(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::with_scopes (fn, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseWithScopes(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "fn", symbol_name: "with_scopes", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseWithScopes(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseWithScopes(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportAuthEnterpriseWithScopes(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaIdJag (struct, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaIdJag(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "struct", symbol_name: "EmaIdJag", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaIdJag(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaIdJag(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaIdJag(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::assertion (fn, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseAssertion(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "fn", symbol_name: "assertion", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseAssertion(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseAssertion(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportAuthEnterpriseAssertion(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::scopes (fn, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseScopes(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "fn", symbol_name: "scopes", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseScopes(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseScopes(): []const u8 {
    return "fn";
}

pub fn moduleOf_23_TransportAuthEnterpriseScopes(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaAccessToken (struct, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaAccessToken(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "struct", symbol_name: "EmaAccessToken", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaAccessToken(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaAccessToken(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaAccessToken(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaExchangeStage (enum, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaExchangeStage(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "enum", symbol_name: "EmaExchangeStage", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaExchangeStage(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaExchangeStage(): []const u8 {
    return "enum";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaExchangeStage(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth.enterprise::EmaError (enum, file 820 LOC)
pub fn spec23_TransportAuthEnterpriseEmaError(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.auth.enterprise", item_kind: "enum", symbol_name: "EmaError", upstream_file_loc: 820, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportAuthEnterpriseEmaError(): bool {
    return true;
}

pub fn kindOf_23_TransportAuthEnterpriseEmaError(): []const u8 {
    return "enum";
}

pub fn moduleOf_23_TransportAuthEnterpriseEmaError(): []const u8 {
    return "transport.auth.enterprise";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::BoxedSseResponse (type, file 1075 LOC)
pub fn spec23_TransportCommonClientSideSseBoxedSseResponse(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.common.client_side_sse", item_kind: "type", symbol_name: "BoxedSseResponse", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportCommonClientSideSseBoxedSseResponse(): bool {
    return true;
}

pub fn kindOf_23_TransportCommonClientSideSseBoxedSseResponse(): []const u8 {
    return "type";
}

pub fn moduleOf_23_TransportCommonClientSideSseBoxedSseResponse(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::SseRetryPolicy (trait, file 1075 LOC)
pub fn spec23_TransportCommonClientSideSseSseRetryPolicy(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.common.client_side_sse", item_kind: "trait", symbol_name: "SseRetryPolicy", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportCommonClientSideSseSseRetryPolicy(): bool {
    return true;
}

pub fn kindOf_23_TransportCommonClientSideSseSseRetryPolicy(): []const u8 {
    return "trait";
}

pub fn moduleOf_23_TransportCommonClientSideSseSseRetryPolicy(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::FixedInterval (struct, file 1075 LOC)
pub fn spec23_TransportCommonClientSideSseFixedInterval(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.common.client_side_sse", item_kind: "struct", symbol_name: "FixedInterval", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportCommonClientSideSseFixedInterval(): bool {
    return true;
}

pub fn kindOf_23_TransportCommonClientSideSseFixedInterval(): []const u8 {
    return "struct";
}

pub fn moduleOf_23_TransportCommonClientSideSseFixedInterval(): []const u8 {
    return "transport.common.client_side_sse";
}

// Upstream crates.io/rmcp@3.13.0 transport.common.client_side_sse::DEFAULT_MIN_DURATION (const, file 1075 LOC)
pub fn spec23_TransportCommonClientSideSseDEFAULTMINDURATION(): RmcpSpec23Entry {
    return RmcpSpec23Entry { module_path: "transport.common.client_side_sse", item_kind: "const", symbol_name: "DEFAULT_MIN_DURATION", upstream_file_loc: 1075, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_23_TransportCommonClientSideSseDEFAULTMINDURATION(): bool {
    return true;
}

pub fn kindOf_23_TransportCommonClientSideSseDEFAULTMINDURATION(): []const u8 {
    return "const";
}

pub fn moduleOf_23_TransportCommonClientSideSseDEFAULTMINDURATION(): []const u8 {
    return "transport.common.client_side_sse";
}

pub const RMCP_SPEC_23_COUNT: usize = 44;

pub fn lookupRmcpSpec23(qualified: []const u8): (RmcpSpec23Entry)? {
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::max_concurrent_requests")) { return spec23_TransportStreamableHttpClientMaxConcurrentRequests(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::control_request_timeout")) { return spec23_TransportStreamableHttpClientControlRequestTimeout(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::session_recovery_timeout")) { return spec23_TransportStreamableHttpClientSessionRecoveryTimeout(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::auth_header")) { return spec23_TransportStreamableHttpClientAuthHeader(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::custom_headers")) { return spec23_TransportStreamableHttpClientCustomHeaders(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::max_sse_event_size")) { return spec23_TransportStreamableHttpClientMaxSseEventSize(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::max_json_response_size")) { return spec23_TransportStreamableHttpClientMaxJsonResponseSize(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::max_error_response_size")) { return spec23_TransportStreamableHttpClientMaxErrorResponseSize(); }
    if (std.mem.eql(u8, qualified, "transport.streamable_http_client::reinit_on_expired_session")) { return spec23_TransportStreamableHttpClientReinitOnExpiredSession(); }
    if (std.mem.eql(u8, qualified, "transport.worker::WorkerQuitReason")) { return spec23_TransportWorkerWorkerQuitReason(); }
    if (std.mem.eql(u8, qualified, "transport.worker::fatal")) { return spec23_TransportWorkerFatal(); }
    if (std.mem.eql(u8, qualified, "transport.worker::fatal_context")) { return spec23_TransportWorkerFatalContext(); }
    if (std.mem.eql(u8, qualified, "transport.worker::Worker")) { return spec23_TransportWorkerWorker(); }
    if (std.mem.eql(u8, qualified, "transport.worker::WorkerSendRequest")) { return spec23_TransportWorkerWorkerSendRequest(); }
    if (std.mem.eql(u8, qualified, "transport.worker::cancellation_token")) { return spec23_TransportWorkerCancellationToken(); }
    if (std.mem.eql(u8, qualified, "transport.worker::control_generation")) { return spec23_TransportWorkerControlGeneration(); }
    if (std.mem.eql(u8, qualified, "transport.worker::WorkerTransport")) { return spec23_TransportWorkerWorkerTransport(); }
    if (std.mem.eql(u8, qualified, "transport.worker::WorkerConfig")) { return spec23_TransportWorkerWorkerConfig(); }
    if (std.mem.eql(u8, qualified, "transport.worker::WorkerAdapter")) { return spec23_TransportWorkerWorkerAdapter(); }
    if (std.mem.eql(u8, qualified, "transport.worker::cancel_token")) { return spec23_TransportWorkerCancelToken(); }
    if (std.mem.eql(u8, qualified, "transport.worker::spawn")) { return spec23_TransportWorkerSpawn(); }
    if (std.mem.eql(u8, qualified, "transport.worker::spawn_with_ct")) { return spec23_TransportWorkerSpawnWithCt(); }
    if (std.mem.eql(u8, qualified, "transport.worker::SendRequest")) { return spec23_TransportWorkerSendRequest(); }
    if (std.mem.eql(u8, qualified, "transport.worker::WorkerContext")) { return spec23_TransportWorkerWorkerContext(); }
    if (std.mem.eql(u8, qualified, "transport.worker::advance_control_generation")) { return spec23_TransportWorkerAdvanceControlGeneration(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaClientAuthentication")) { return spec23_TransportAuthEnterpriseEmaClientAuthentication(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaClientAssertion")) { return spec23_TransportAuthEnterpriseEmaClientAssertion(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::new")) { return spec23_TransportAuthEnterpriseNew(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaClientAssertionProvider")) { return spec23_TransportAuthEnterpriseEmaClientAssertionProvider(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaAuthorizationServer")) { return spec23_TransportAuthEnterpriseEmaAuthorizationServer(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::with_client_authentication")) { return spec23_TransportAuthEnterpriseWithClientAuthentication(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaExchangeRequest")) { return spec23_TransportAuthEnterpriseEmaExchangeRequest(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::new_with_id_token")) { return spec23_TransportAuthEnterpriseNewWithIdToken(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::with_scopes")) { return spec23_TransportAuthEnterpriseWithScopes(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaIdJag")) { return spec23_TransportAuthEnterpriseEmaIdJag(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::assertion")) { return spec23_TransportAuthEnterpriseAssertion(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::scopes")) { return spec23_TransportAuthEnterpriseScopes(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaAccessToken")) { return spec23_TransportAuthEnterpriseEmaAccessToken(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaExchangeStage")) { return spec23_TransportAuthEnterpriseEmaExchangeStage(); }
    if (std.mem.eql(u8, qualified, "transport.auth.enterprise::EmaError")) { return spec23_TransportAuthEnterpriseEmaError(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::BoxedSseResponse")) { return spec23_TransportCommonClientSideSseBoxedSseResponse(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::SseRetryPolicy")) { return spec23_TransportCommonClientSideSseSseRetryPolicy(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::FixedInterval")) { return spec23_TransportCommonClientSideSseFixedInterval(); }
    if (std.mem.eql(u8, qualified, "transport.common.client_side_sse::DEFAULT_MIN_DURATION")) { return spec23_TransportCommonClientSideSseDEFAULTMINDURATION(); }
    return null;
}
