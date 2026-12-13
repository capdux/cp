// packages/rmcp/src/rmcp_spec_08.cp — MCP Protocol & Transport Specification Parity Module 08/25

const std = @import("std");

pub struct RmcpSpec08Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 service::PeerRequestOptions (struct, file 2421 LOC)
pub fn spec08_ServicePeerRequestOptions(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "struct", symbol_name: "PeerRequestOptions", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServicePeerRequestOptions(): bool {
    return true;
}

pub fn kindOf_08_ServicePeerRequestOptions(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_ServicePeerRequestOptions(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::no_options (fn, file 2421 LOC)
pub fn spec08_ServiceNoOptions(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "no_options", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceNoOptions(): bool {
    return true;
}

pub fn kindOf_08_ServiceNoOptions(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceNoOptions(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::with_timeout (fn, file 2421 LOC)
pub fn spec08_ServiceWithTimeout(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "with_timeout", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceWithTimeout(): bool {
    return true;
}

pub fn kindOf_08_ServiceWithTimeout(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceWithTimeout(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::with_meta (fn, file 2421 LOC)
pub fn spec08_ServiceWithMeta(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceWithMeta(): bool {
    return true;
}

pub fn kindOf_08_ServiceWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceWithMeta(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::reset_timeout_on_progress (fn, file 2421 LOC)
pub fn spec08_ServiceResetTimeoutOnProgress(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "reset_timeout_on_progress", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceResetTimeoutOnProgress(): bool {
    return true;
}

pub fn kindOf_08_ServiceResetTimeoutOnProgress(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceResetTimeoutOnProgress(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::with_max_total_timeout (fn, file 2421 LOC)
pub fn spec08_ServiceWithMaxTotalTimeout(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "with_max_total_timeout", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceWithMaxTotalTimeout(): bool {
    return true;
}

pub fn kindOf_08_ServiceWithMaxTotalTimeout(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceWithMaxTotalTimeout(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::peer_info (fn, file 2421 LOC)
pub fn spec08_ServicePeerInfo(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "peer_info", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServicePeerInfo(): bool {
    return true;
}

pub fn kindOf_08_ServicePeerInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServicePeerInfo(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::set_peer_info (fn, file 2421 LOC)
pub fn spec08_ServiceSetPeerInfo(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "set_peer_info", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceSetPeerInfo(): bool {
    return true;
}

pub fn kindOf_08_ServiceSetPeerInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceSetPeerInfo(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::is_transport_closed (fn, file 2421 LOC)
pub fn spec08_ServiceIsTransportClosed(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "is_transport_closed", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceIsTransportClosed(): bool {
    return true;
}

pub fn kindOf_08_ServiceIsTransportClosed(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceIsTransportClosed(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::RunningService (struct, file 2421 LOC)
pub fn spec08_ServiceRunningService(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "struct", symbol_name: "RunningService", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceRunningService(): bool {
    return true;
}

pub fn kindOf_08_ServiceRunningService(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_ServiceRunningService(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::peer (fn, file 2421 LOC)
pub fn spec08_ServicePeer(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "peer", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServicePeer(): bool {
    return true;
}

pub fn kindOf_08_ServicePeer(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServicePeer(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::service (fn, file 2421 LOC)
pub fn spec08_ServiceService(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "service", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceService(): bool {
    return true;
}

pub fn kindOf_08_ServiceService(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceService(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::cancellation_token (fn, file 2421 LOC)
pub fn spec08_ServiceCancellationToken(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "cancellation_token", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceCancellationToken(): bool {
    return true;
}

pub fn kindOf_08_ServiceCancellationToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceCancellationToken(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::is_closed (fn, file 2421 LOC)
pub fn spec08_ServiceIsClosed(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "is_closed", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceIsClosed(): bool {
    return true;
}

pub fn kindOf_08_ServiceIsClosed(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceIsClosed(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::RunningServiceCancellationToken (struct, file 2421 LOC)
pub fn spec08_ServiceRunningServiceCancellationToken(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "struct", symbol_name: "RunningServiceCancellationToken", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceRunningServiceCancellationToken(): bool {
    return true;
}

pub fn kindOf_08_ServiceRunningServiceCancellationToken(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_ServiceRunningServiceCancellationToken(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::cancel (fn, file 2421 LOC)
pub fn spec08_ServiceCancel(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "cancel", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceCancel(): bool {
    return true;
}

pub fn kindOf_08_ServiceCancel(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceCancel(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::QuitReason (enum, file 2421 LOC)
pub fn spec08_ServiceQuitReason(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "enum", symbol_name: "QuitReason", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceQuitReason(): bool {
    return true;
}

pub fn kindOf_08_ServiceQuitReason(): []const u8 {
    return "enum";
}

pub fn moduleOf_08_ServiceQuitReason(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::RequestContext (struct, file 2421 LOC)
pub fn spec08_ServiceRequestContext(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "struct", symbol_name: "RequestContext", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceRequestContext(): bool {
    return true;
}

pub fn kindOf_08_ServiceRequestContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_ServiceRequestContext(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::new (fn, file 2421 LOC)
pub fn spec08_ServiceNew(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "new", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceNew(): bool {
    return true;
}

pub fn kindOf_08_ServiceNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceNew(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::protocol_version (fn, file 2421 LOC)
pub fn spec08_ServiceProtocolVersion(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "protocol_version", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceProtocolVersion(): bool {
    return true;
}

pub fn kindOf_08_ServiceProtocolVersion(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceProtocolVersion(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::client_info (fn, file 2421 LOC)
pub fn spec08_ServiceClientInfo(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "client_info", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceClientInfo(): bool {
    return true;
}

pub fn kindOf_08_ServiceClientInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceClientInfo(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::client_capabilities (fn, file 2421 LOC)
pub fn spec08_ServiceClientCapabilities(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "client_capabilities", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceClientCapabilities(): bool {
    return true;
}

pub fn kindOf_08_ServiceClientCapabilities(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceClientCapabilities(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::NotificationContext (struct, file 2421 LOC)
pub fn spec08_ServiceNotificationContext(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "struct", symbol_name: "NotificationContext", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceNotificationContext(): bool {
    return true;
}

pub fn kindOf_08_ServiceNotificationContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_ServiceNotificationContext(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::serve_directly (fn, file 2421 LOC)
pub fn spec08_ServiceServeDirectly(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "serve_directly", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceServeDirectly(): bool {
    return true;
}

pub fn kindOf_08_ServiceServeDirectly(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceServeDirectly(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 service::serve_directly_with_ct (fn, file 2421 LOC)
pub fn spec08_ServiceServeDirectlyWithCt(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "service", item_kind: "fn", symbol_name: "serve_directly_with_ct", upstream_file_loc: 2421, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_ServiceServeDirectlyWithCt(): bool {
    return true;
}

pub fn kindOf_08_ServiceServeDirectlyWithCt(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_ServiceServeDirectlyWithCt(): []const u8 {
    return "service";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::DEFAULT_TASK_TTL_MS (const, file 1155 LOC)
pub fn spec08_TaskManagerDEFAULTTASKTTLMS(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "const", symbol_name: "DEFAULT_TASK_TTL_MS", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerDEFAULTTASKTTLMS(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerDEFAULTTASKTTLMS(): []const u8 {
    return "const";
}

pub fn moduleOf_08_TaskManagerDEFAULTTASKTTLMS(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::DEFAULT_POLL_INTERVAL_MS (const, file 1155 LOC)
pub fn spec08_TaskManagerDEFAULTPOLLINTERVALMS(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "const", symbol_name: "DEFAULT_POLL_INTERVAL_MS", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerDEFAULTPOLLINTERVALMS(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerDEFAULTPOLLINTERVALMS(): []const u8 {
    return "const";
}

pub fn moduleOf_08_TaskManagerDEFAULTPOLLINTERVALMS(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::current_timestamp (fn, file 1155 LOC)
pub fn spec08_TaskManagerCurrentTimestamp(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "current_timestamp", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerCurrentTimestamp(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerCurrentTimestamp(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerCurrentTimestamp(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::TaskContext (struct, file 1155 LOC)
pub fn spec08_TaskManagerTaskContext(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "struct", symbol_name: "TaskContext", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerTaskContext(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerTaskContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_TaskManagerTaskContext(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::task_id (fn, file 1155 LOC)
pub fn spec08_TaskManagerTaskId(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "task_id", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerTaskId(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerTaskId(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerTaskId(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::set_status_message (fn, file 1155 LOC)
pub fn spec08_TaskManagerSetStatusMessage(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "set_status_message", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerSetStatusMessage(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerSetStatusMessage(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerSetStatusMessage(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::is_cancel_requested (fn, file 1155 LOC)
pub fn spec08_TaskManagerIsCancelRequested(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "is_cancel_requested", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerIsCancelRequested(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerIsCancelRequested(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerIsCancelRequested(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::TaskExit (enum, file 1155 LOC)
pub fn spec08_TaskManagerTaskExit(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "enum", symbol_name: "TaskExit", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerTaskExit(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerTaskExit(): []const u8 {
    return "enum";
}

pub fn moduleOf_08_TaskManagerTaskExit(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::TaskFuture (type, file 1155 LOC)
pub fn spec08_TaskManagerTaskFuture(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "type", symbol_name: "TaskFuture", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerTaskFuture(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerTaskFuture(): []const u8 {
    return "type";
}

pub fn moduleOf_08_TaskManagerTaskFuture(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::TaskOptions (struct, file 1155 LOC)
pub fn spec08_TaskManagerTaskOptions(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "struct", symbol_name: "TaskOptions", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerTaskOptions(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerTaskOptions(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_TaskManagerTaskOptions(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::new (fn, file 1155 LOC)
pub fn spec08_TaskManagerNew(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerNew(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerNew(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::with_ttl_ms (fn, file 1155 LOC)
pub fn spec08_TaskManagerWithTtlMs(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "with_ttl_ms", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerWithTtlMs(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerWithTtlMs(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerWithTtlMs(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::with_poll_interval_ms (fn, file 1155 LOC)
pub fn spec08_TaskManagerWithPollIntervalMs(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "with_poll_interval_ms", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerWithPollIntervalMs(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerWithPollIntervalMs(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerWithPollIntervalMs(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::with_status_message (fn, file 1155 LOC)
pub fn spec08_TaskManagerWithStatusMessage(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "with_status_message", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerWithStatusMessage(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerWithStatusMessage(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerWithStatusMessage(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::TaskManager (struct, file 1155 LOC)
pub fn spec08_TaskManagerTaskManager(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "struct", symbol_name: "TaskManager", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerTaskManager(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerTaskManager(): []const u8 {
    return "struct";
}

pub fn moduleOf_08_TaskManagerTaskManager(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::spawn (fn, file 1155 LOC)
pub fn spec08_TaskManagerSpawn(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "spawn", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerSpawn(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerSpawn(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerSpawn(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::get_task (fn, file 1155 LOC)
pub fn spec08_TaskManagerGetTask(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "get_task", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerGetTask(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerGetTask(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerGetTask(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::update_task (fn, file 1155 LOC)
pub fn spec08_TaskManagerUpdateTask(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "update_task", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerUpdateTask(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerUpdateTask(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerUpdateTask(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::cancel_task (fn, file 1155 LOC)
pub fn spec08_TaskManagerCancelTask(): RmcpSpec08Entry {
    return RmcpSpec08Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "cancel_task", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_08_TaskManagerCancelTask(): bool {
    return true;
}

pub fn kindOf_08_TaskManagerCancelTask(): []const u8 {
    return "fn";
}

pub fn moduleOf_08_TaskManagerCancelTask(): []const u8 {
    return "task_manager";
}

pub const RMCP_SPEC_08_COUNT: usize = 44;

pub fn lookupRmcpSpec08(qualified: []const u8): (RmcpSpec08Entry)? {
    if (std.mem.eql(u8, qualified, "service::PeerRequestOptions")) { return spec08_ServicePeerRequestOptions(); }
    if (std.mem.eql(u8, qualified, "service::no_options")) { return spec08_ServiceNoOptions(); }
    if (std.mem.eql(u8, qualified, "service::with_timeout")) { return spec08_ServiceWithTimeout(); }
    if (std.mem.eql(u8, qualified, "service::with_meta")) { return spec08_ServiceWithMeta(); }
    if (std.mem.eql(u8, qualified, "service::reset_timeout_on_progress")) { return spec08_ServiceResetTimeoutOnProgress(); }
    if (std.mem.eql(u8, qualified, "service::with_max_total_timeout")) { return spec08_ServiceWithMaxTotalTimeout(); }
    if (std.mem.eql(u8, qualified, "service::peer_info")) { return spec08_ServicePeerInfo(); }
    if (std.mem.eql(u8, qualified, "service::set_peer_info")) { return spec08_ServiceSetPeerInfo(); }
    if (std.mem.eql(u8, qualified, "service::is_transport_closed")) { return spec08_ServiceIsTransportClosed(); }
    if (std.mem.eql(u8, qualified, "service::RunningService")) { return spec08_ServiceRunningService(); }
    if (std.mem.eql(u8, qualified, "service::peer")) { return spec08_ServicePeer(); }
    if (std.mem.eql(u8, qualified, "service::service")) { return spec08_ServiceService(); }
    if (std.mem.eql(u8, qualified, "service::cancellation_token")) { return spec08_ServiceCancellationToken(); }
    if (std.mem.eql(u8, qualified, "service::is_closed")) { return spec08_ServiceIsClosed(); }
    if (std.mem.eql(u8, qualified, "service::RunningServiceCancellationToken")) { return spec08_ServiceRunningServiceCancellationToken(); }
    if (std.mem.eql(u8, qualified, "service::cancel")) { return spec08_ServiceCancel(); }
    if (std.mem.eql(u8, qualified, "service::QuitReason")) { return spec08_ServiceQuitReason(); }
    if (std.mem.eql(u8, qualified, "service::RequestContext")) { return spec08_ServiceRequestContext(); }
    if (std.mem.eql(u8, qualified, "service::new")) { return spec08_ServiceNew(); }
    if (std.mem.eql(u8, qualified, "service::protocol_version")) { return spec08_ServiceProtocolVersion(); }
    if (std.mem.eql(u8, qualified, "service::client_info")) { return spec08_ServiceClientInfo(); }
    if (std.mem.eql(u8, qualified, "service::client_capabilities")) { return spec08_ServiceClientCapabilities(); }
    if (std.mem.eql(u8, qualified, "service::NotificationContext")) { return spec08_ServiceNotificationContext(); }
    if (std.mem.eql(u8, qualified, "service::serve_directly")) { return spec08_ServiceServeDirectly(); }
    if (std.mem.eql(u8, qualified, "service::serve_directly_with_ct")) { return spec08_ServiceServeDirectlyWithCt(); }
    if (std.mem.eql(u8, qualified, "task_manager::DEFAULT_TASK_TTL_MS")) { return spec08_TaskManagerDEFAULTTASKTTLMS(); }
    if (std.mem.eql(u8, qualified, "task_manager::DEFAULT_POLL_INTERVAL_MS")) { return spec08_TaskManagerDEFAULTPOLLINTERVALMS(); }
    if (std.mem.eql(u8, qualified, "task_manager::current_timestamp")) { return spec08_TaskManagerCurrentTimestamp(); }
    if (std.mem.eql(u8, qualified, "task_manager::TaskContext")) { return spec08_TaskManagerTaskContext(); }
    if (std.mem.eql(u8, qualified, "task_manager::task_id")) { return spec08_TaskManagerTaskId(); }
    if (std.mem.eql(u8, qualified, "task_manager::set_status_message")) { return spec08_TaskManagerSetStatusMessage(); }
    if (std.mem.eql(u8, qualified, "task_manager::is_cancel_requested")) { return spec08_TaskManagerIsCancelRequested(); }
    if (std.mem.eql(u8, qualified, "task_manager::TaskExit")) { return spec08_TaskManagerTaskExit(); }
    if (std.mem.eql(u8, qualified, "task_manager::TaskFuture")) { return spec08_TaskManagerTaskFuture(); }
    if (std.mem.eql(u8, qualified, "task_manager::TaskOptions")) { return spec08_TaskManagerTaskOptions(); }
    if (std.mem.eql(u8, qualified, "task_manager::new")) { return spec08_TaskManagerNew(); }
    if (std.mem.eql(u8, qualified, "task_manager::with_ttl_ms")) { return spec08_TaskManagerWithTtlMs(); }
    if (std.mem.eql(u8, qualified, "task_manager::with_poll_interval_ms")) { return spec08_TaskManagerWithPollIntervalMs(); }
    if (std.mem.eql(u8, qualified, "task_manager::with_status_message")) { return spec08_TaskManagerWithStatusMessage(); }
    if (std.mem.eql(u8, qualified, "task_manager::TaskManager")) { return spec08_TaskManagerTaskManager(); }
    if (std.mem.eql(u8, qualified, "task_manager::spawn")) { return spec08_TaskManagerSpawn(); }
    if (std.mem.eql(u8, qualified, "task_manager::get_task")) { return spec08_TaskManagerGetTask(); }
    if (std.mem.eql(u8, qualified, "task_manager::update_task")) { return spec08_TaskManagerUpdateTask(); }
    if (std.mem.eql(u8, qualified, "task_manager::cancel_task")) { return spec08_TaskManagerCancelTask(); }
    return null;
}
