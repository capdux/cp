// packages/rmcp/src/rmcp_spec_09.cp — MCP Protocol & Transport Specification Parity Module 09/25

const std = @import("std");

pub struct RmcpSpec09Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 task_manager::running_task_count (fn, file 1155 LOC)
pub fn spec09_TaskManagerRunningTaskCount(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "running_task_count", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TaskManagerRunningTaskCount(): bool {
    return true;
}

pub fn kindOf_09_TaskManagerRunningTaskCount(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_TaskManagerRunningTaskCount(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 task_manager::shutdown (fn, file 1155 LOC)
pub fn spec09_TaskManagerShutdown(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "task_manager", item_kind: "fn", symbol_name: "shutdown", upstream_file_loc: 1155, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TaskManagerShutdown(): bool {
    return true;
}

pub fn kindOf_09_TaskManagerShutdown(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_TaskManagerShutdown(): []const u8 {
    return "task_manager";
}

// Upstream crates.io/rmcp@3.13.0 transport::Transport (trait, file 358 LOC)
pub fn spec09_TransportTransport(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "trait", symbol_name: "Transport", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportTransport(): bool {
    return true;
}

pub fn kindOf_09_TransportTransport(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_TransportTransport(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::IntoTransport (trait, file 358 LOC)
pub fn spec09_TransportIntoTransport(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "trait", symbol_name: "IntoTransport", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportIntoTransport(): bool {
    return true;
}

pub fn kindOf_09_TransportIntoTransport(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_TransportIntoTransport(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::TransportAdapterIdentity (enum, file 358 LOC)
pub fn spec09_TransportTransportAdapterIdentity(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "enum", symbol_name: "TransportAdapterIdentity", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportTransportAdapterIdentity(): bool {
    return true;
}

pub fn kindOf_09_TransportTransportAdapterIdentity(): []const u8 {
    return "enum";
}

pub fn moduleOf_09_TransportTransportAdapterIdentity(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::OneshotTransport (struct, file 358 LOC)
pub fn spec09_TransportOneshotTransport(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "struct", symbol_name: "OneshotTransport", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportOneshotTransport(): bool {
    return true;
}

pub fn kindOf_09_TransportOneshotTransport(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_TransportOneshotTransport(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::new (fn, file 358 LOC)
pub fn spec09_TransportNew(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "fn", symbol_name: "new", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportNew(): bool {
    return true;
}

pub fn kindOf_09_TransportNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_TransportNew(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::DynamicTransportError (struct, file 358 LOC)
pub fn spec09_TransportDynamicTransportError(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "struct", symbol_name: "DynamicTransportError", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportDynamicTransportError(): bool {
    return true;
}

pub fn kindOf_09_TransportDynamicTransportError(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_TransportDynamicTransportError(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::from_parts (fn, file 358 LOC)
pub fn spec09_TransportFromParts(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "fn", symbol_name: "from_parts", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportFromParts(): bool {
    return true;
}

pub fn kindOf_09_TransportFromParts(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_TransportFromParts(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::downcast (fn, file 358 LOC)
pub fn spec09_TransportDowncast(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "fn", symbol_name: "downcast", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportDowncast(): bool {
    return true;
}

pub fn kindOf_09_TransportDowncast(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_TransportDowncast(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 transport::is (fn, file 358 LOC)
pub fn spec09_TransportIs(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "transport", item_kind: "fn", symbol_name: "is", upstream_file_loc: 358, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_TransportIs(): bool {
    return true;
}

pub fn kindOf_09_TransportIs(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_TransportIs(): []const u8 {
    return "transport";
}

// Upstream crates.io/rmcp@3.13.0 handler.client::ClientHandler (trait, file 464 LOC)
pub fn spec09_HandlerClientClientHandler(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.client", item_kind: "trait", symbol_name: "ClientHandler", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerClientClientHandler(): bool {
    return true;
}

pub fn kindOf_09_HandlerClientClientHandler(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_HandlerClientClientHandler(): []const u8 {
    return "handler.client";
}

// Upstream crates.io/rmcp@3.13.0 handler.server::ServerHandler (trait, file 1056 LOC)
pub fn spec09_HandlerServerServerHandler(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server", item_kind: "trait", symbol_name: "ServerHandler", upstream_file_loc: 1056, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerServerHandler(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerServerHandler(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_HandlerServerServerHandler(): []const u8 {
    return "handler.server";
}

// Upstream crates.io/rmcp@3.13.0 handler.client.progress::ProgressDispatcher (struct, file 346 LOC)
pub fn spec09_HandlerClientProgressProgressDispatcher(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.client.progress", item_kind: "struct", symbol_name: "ProgressDispatcher", upstream_file_loc: 346, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerClientProgressProgressDispatcher(): bool {
    return true;
}

pub fn kindOf_09_HandlerClientProgressProgressDispatcher(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerClientProgressProgressDispatcher(): []const u8 {
    return "handler.client.progress";
}

// Upstream crates.io/rmcp@3.13.0 handler.client.progress::new (fn, file 346 LOC)
pub fn spec09_HandlerClientProgressNew(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.client.progress", item_kind: "fn", symbol_name: "new", upstream_file_loc: 346, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerClientProgressNew(): bool {
    return true;
}

pub fn kindOf_09_HandlerClientProgressNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerClientProgressNew(): []const u8 {
    return "handler.client.progress";
}

// Upstream crates.io/rmcp@3.13.0 handler.client.progress::ProgressSubscriber (struct, file 346 LOC)
pub fn spec09_HandlerClientProgressProgressSubscriber(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.client.progress", item_kind: "struct", symbol_name: "ProgressSubscriber", upstream_file_loc: 346, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerClientProgressProgressSubscriber(): bool {
    return true;
}

pub fn kindOf_09_HandlerClientProgressProgressSubscriber(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerClientProgressProgressSubscriber(): []const u8 {
    return "handler.client.progress";
}

// Upstream crates.io/rmcp@3.13.0 handler.client.progress::progress_token (fn, file 346 LOC)
pub fn spec09_HandlerClientProgressProgressToken(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.client.progress", item_kind: "fn", symbol_name: "progress_token", upstream_file_loc: 346, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerClientProgressProgressToken(): bool {
    return true;
}

pub fn kindOf_09_HandlerClientProgressProgressToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerClientProgressProgressToken(): []const u8 {
    return "handler.client.progress";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::schema_for_type (fn, file 500 LOC)
pub fn spec09_HandlerServerCommonSchemaForType(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "fn", symbol_name: "schema_for_type", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonSchemaForType(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonSchemaForType(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerCommonSchemaForType(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::schema_for_input (fn, file 500 LOC)
pub fn spec09_HandlerServerCommonSchemaForInput(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "fn", symbol_name: "schema_for_input", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonSchemaForInput(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonSchemaForInput(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerCommonSchemaForInput(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::schema_for_empty_input (fn, file 500 LOC)
pub fn spec09_HandlerServerCommonSchemaForEmptyInput(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "fn", symbol_name: "schema_for_empty_input", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonSchemaForEmptyInput(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonSchemaForEmptyInput(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerCommonSchemaForEmptyInput(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::schema_for_output (fn, file 500 LOC)
pub fn spec09_HandlerServerCommonSchemaForOutput(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "fn", symbol_name: "schema_for_output", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonSchemaForOutput(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonSchemaForOutput(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerCommonSchemaForOutput(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::reject_cursor (fn, file 500 LOC)
pub fn spec09_HandlerServerCommonRejectCursor(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "fn", symbol_name: "reject_cursor", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonRejectCursor(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonRejectCursor(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerCommonRejectCursor(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::FromContextPart (trait, file 500 LOC)
pub fn spec09_HandlerServerCommonFromContextPart(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "trait", symbol_name: "FromContextPart", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonFromContextPart(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonFromContextPart(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_HandlerServerCommonFromContextPart(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::Extension (struct, file 500 LOC)
pub fn spec09_HandlerServerCommonExtension(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "struct", symbol_name: "Extension", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonExtension(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonExtension(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerCommonExtension(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::RequestId (struct, file 500 LOC)
pub fn spec09_HandlerServerCommonRequestId(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "struct", symbol_name: "RequestId", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonRequestId(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonRequestId(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerCommonRequestId(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.common::AsRequestContext (trait, file 500 LOC)
pub fn spec09_HandlerServerCommonAsRequestContext(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.common", item_kind: "trait", symbol_name: "AsRequestContext", upstream_file_loc: 500, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerCommonAsRequestContext(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerCommonAsRequestContext(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_HandlerServerCommonAsRequestContext(): []const u8 {
    return "handler.server.common";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::PromptContext (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptPromptContext(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "PromptContext", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptPromptContext(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptPromptContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptPromptContext(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::new (fn, file 383 LOC)
pub fn spec09_HandlerServerPromptNew(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "fn", symbol_name: "new", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptNew(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerPromptNew(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::GetPromptHandler (trait, file 383 LOC)
pub fn spec09_HandlerServerPromptGetPromptHandler(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "trait", symbol_name: "GetPromptHandler", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptGetPromptHandler(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptGetPromptHandler(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_HandlerServerPromptGetPromptHandler(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::DynGetPromptHandler (type, file 383 LOC)
pub fn spec09_HandlerServerPromptDynGetPromptHandler(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "type", symbol_name: "DynGetPromptHandler", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptDynGetPromptHandler(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptDynGetPromptHandler(): []const u8 {
    return "type";
}

pub fn moduleOf_09_HandlerServerPromptDynGetPromptHandler(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::AsyncMethodAdapter (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptAsyncMethodAdapter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "AsyncMethodAdapter", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptAsyncMethodAdapter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptAsyncMethodAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptAsyncMethodAdapter(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::AsyncMethodWithArgsAdapter (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptAsyncMethodWithArgsAdapter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "AsyncMethodWithArgsAdapter", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptAsyncMethodWithArgsAdapter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptAsyncMethodWithArgsAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptAsyncMethodWithArgsAdapter(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::AsyncPromptAdapter (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptAsyncPromptAdapter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "AsyncPromptAdapter", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptAsyncPromptAdapter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptAsyncPromptAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptAsyncPromptAdapter(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::SyncPromptAdapter (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptSyncPromptAdapter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "SyncPromptAdapter", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptSyncPromptAdapter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptSyncPromptAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptSyncPromptAdapter(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::AsyncPromptMethodAdapter (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptAsyncPromptMethodAdapter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "AsyncPromptMethodAdapter", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptAsyncPromptMethodAdapter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptAsyncPromptMethodAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptAsyncPromptMethodAdapter(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::SyncPromptMethodAdapter (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptSyncPromptMethodAdapter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "SyncPromptMethodAdapter", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptSyncPromptMethodAdapter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptSyncPromptMethodAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptSyncPromptMethodAdapter(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::IntoGetPromptResult (trait, file 383 LOC)
pub fn spec09_HandlerServerPromptIntoGetPromptResult(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "trait", symbol_name: "IntoGetPromptResult", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptIntoGetPromptResult(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptIntoGetPromptResult(): []const u8 {
    return "trait";
}

pub fn moduleOf_09_HandlerServerPromptIntoGetPromptResult(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::IntoGetPromptResultFut (enum, file 383 LOC)
pub fn spec09_HandlerServerPromptIntoGetPromptResultFut(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "enum", symbol_name: "IntoGetPromptResultFut", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptIntoGetPromptResultFut(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptIntoGetPromptResultFut(): []const u8 {
    return "enum";
}

pub fn moduleOf_09_HandlerServerPromptIntoGetPromptResultFut(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::PromptName (struct, file 383 LOC)
pub fn spec09_HandlerServerPromptPromptName(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "struct", symbol_name: "PromptName", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptPromptName(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptPromptName(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerPromptPromptName(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.prompt::cached_arguments_from_schema (fn, file 383 LOC)
pub fn spec09_HandlerServerPromptCachedArgumentsFromSchema(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.prompt", item_kind: "fn", symbol_name: "cached_arguments_from_schema", upstream_file_loc: 383, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerPromptCachedArgumentsFromSchema(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerPromptCachedArgumentsFromSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerPromptCachedArgumentsFromSchema(): []const u8 {
    return "handler.server.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router::Router (struct, file 308 LOC)
pub fn spec09_HandlerServerRouterRouter(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.router", item_kind: "struct", symbol_name: "Router", upstream_file_loc: 308, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerRouterRouter(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerRouterRouter(): []const u8 {
    return "struct";
}

pub fn moduleOf_09_HandlerServerRouterRouter(): []const u8 {
    return "handler.server.router";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router::new (fn, file 308 LOC)
pub fn spec09_HandlerServerRouterNew(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.router", item_kind: "fn", symbol_name: "new", upstream_file_loc: 308, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerRouterNew(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerRouterNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerRouterNew(): []const u8 {
    return "handler.server.router";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router::with_tool (fn, file 308 LOC)
pub fn spec09_HandlerServerRouterWithTool(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.router", item_kind: "fn", symbol_name: "with_tool", upstream_file_loc: 308, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerRouterWithTool(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerRouterWithTool(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerRouterWithTool(): []const u8 {
    return "handler.server.router";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router::with_tools (fn, file 308 LOC)
pub fn spec09_HandlerServerRouterWithTools(): RmcpSpec09Entry {
    return RmcpSpec09Entry { module_path: "handler.server.router", item_kind: "fn", symbol_name: "with_tools", upstream_file_loc: 308, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_09_HandlerServerRouterWithTools(): bool {
    return true;
}

pub fn kindOf_09_HandlerServerRouterWithTools(): []const u8 {
    return "fn";
}

pub fn moduleOf_09_HandlerServerRouterWithTools(): []const u8 {
    return "handler.server.router";
}

pub const RMCP_SPEC_09_COUNT: usize = 44;

pub fn lookupRmcpSpec09(qualified: []const u8): (RmcpSpec09Entry)? {
    if (std.mem.eql(u8, qualified, "task_manager::running_task_count")) { return spec09_TaskManagerRunningTaskCount(); }
    if (std.mem.eql(u8, qualified, "task_manager::shutdown")) { return spec09_TaskManagerShutdown(); }
    if (std.mem.eql(u8, qualified, "transport::Transport")) { return spec09_TransportTransport(); }
    if (std.mem.eql(u8, qualified, "transport::IntoTransport")) { return spec09_TransportIntoTransport(); }
    if (std.mem.eql(u8, qualified, "transport::TransportAdapterIdentity")) { return spec09_TransportTransportAdapterIdentity(); }
    if (std.mem.eql(u8, qualified, "transport::OneshotTransport")) { return spec09_TransportOneshotTransport(); }
    if (std.mem.eql(u8, qualified, "transport::new")) { return spec09_TransportNew(); }
    if (std.mem.eql(u8, qualified, "transport::DynamicTransportError")) { return spec09_TransportDynamicTransportError(); }
    if (std.mem.eql(u8, qualified, "transport::from_parts")) { return spec09_TransportFromParts(); }
    if (std.mem.eql(u8, qualified, "transport::downcast")) { return spec09_TransportDowncast(); }
    if (std.mem.eql(u8, qualified, "transport::is")) { return spec09_TransportIs(); }
    if (std.mem.eql(u8, qualified, "handler.client::ClientHandler")) { return spec09_HandlerClientClientHandler(); }
    if (std.mem.eql(u8, qualified, "handler.server::ServerHandler")) { return spec09_HandlerServerServerHandler(); }
    if (std.mem.eql(u8, qualified, "handler.client.progress::ProgressDispatcher")) { return spec09_HandlerClientProgressProgressDispatcher(); }
    if (std.mem.eql(u8, qualified, "handler.client.progress::new")) { return spec09_HandlerClientProgressNew(); }
    if (std.mem.eql(u8, qualified, "handler.client.progress::ProgressSubscriber")) { return spec09_HandlerClientProgressProgressSubscriber(); }
    if (std.mem.eql(u8, qualified, "handler.client.progress::progress_token")) { return spec09_HandlerClientProgressProgressToken(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::schema_for_type")) { return spec09_HandlerServerCommonSchemaForType(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::schema_for_input")) { return spec09_HandlerServerCommonSchemaForInput(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::schema_for_empty_input")) { return spec09_HandlerServerCommonSchemaForEmptyInput(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::schema_for_output")) { return spec09_HandlerServerCommonSchemaForOutput(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::reject_cursor")) { return spec09_HandlerServerCommonRejectCursor(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::FromContextPart")) { return spec09_HandlerServerCommonFromContextPart(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::Extension")) { return spec09_HandlerServerCommonExtension(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::RequestId")) { return spec09_HandlerServerCommonRequestId(); }
    if (std.mem.eql(u8, qualified, "handler.server.common::AsRequestContext")) { return spec09_HandlerServerCommonAsRequestContext(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::PromptContext")) { return spec09_HandlerServerPromptPromptContext(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::new")) { return spec09_HandlerServerPromptNew(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::GetPromptHandler")) { return spec09_HandlerServerPromptGetPromptHandler(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::DynGetPromptHandler")) { return spec09_HandlerServerPromptDynGetPromptHandler(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::AsyncMethodAdapter")) { return spec09_HandlerServerPromptAsyncMethodAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::AsyncMethodWithArgsAdapter")) { return spec09_HandlerServerPromptAsyncMethodWithArgsAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::AsyncPromptAdapter")) { return spec09_HandlerServerPromptAsyncPromptAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::SyncPromptAdapter")) { return spec09_HandlerServerPromptSyncPromptAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::AsyncPromptMethodAdapter")) { return spec09_HandlerServerPromptAsyncPromptMethodAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::SyncPromptMethodAdapter")) { return spec09_HandlerServerPromptSyncPromptMethodAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::IntoGetPromptResult")) { return spec09_HandlerServerPromptIntoGetPromptResult(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::IntoGetPromptResultFut")) { return spec09_HandlerServerPromptIntoGetPromptResultFut(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::PromptName")) { return spec09_HandlerServerPromptPromptName(); }
    if (std.mem.eql(u8, qualified, "handler.server.prompt::cached_arguments_from_schema")) { return spec09_HandlerServerPromptCachedArgumentsFromSchema(); }
    if (std.mem.eql(u8, qualified, "handler.server.router::Router")) { return spec09_HandlerServerRouterRouter(); }
    if (std.mem.eql(u8, qualified, "handler.server.router::new")) { return spec09_HandlerServerRouterNew(); }
    if (std.mem.eql(u8, qualified, "handler.server.router::with_tool")) { return spec09_HandlerServerRouterWithTool(); }
    if (std.mem.eql(u8, qualified, "handler.server.router::with_tools")) { return spec09_HandlerServerRouterWithTools(); }
    return null;
}
