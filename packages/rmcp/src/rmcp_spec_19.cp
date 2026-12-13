// packages/rmcp/src/rmcp_spec_19.cp — MCP Protocol & Transport Specification Parity Module 19/25

const std = @import("std");

pub struct RmcpSpec19Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.tool::new_with_raw (fn, file 259 LOC)
pub fn spec19_ModelToolNewWithRaw(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "new_with_raw", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolNewWithRaw(): bool {
    return true;
}

pub fn kindOf_19_ModelToolNewWithRaw(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolNewWithRaw(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_raw_output_schema (fn, file 259 LOC)
pub fn spec19_ModelToolWithRawOutputSchema(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_raw_output_schema", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolWithRawOutputSchema(): bool {
    return true;
}

pub fn kindOf_19_ModelToolWithRawOutputSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolWithRawOutputSchema(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_annotations (fn, file 259 LOC)
pub fn spec19_ModelToolWithAnnotations(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_annotations", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolWithAnnotations(): bool {
    return true;
}

pub fn kindOf_19_ModelToolWithAnnotations(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolWithAnnotations(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_icons (fn, file 259 LOC)
pub fn spec19_ModelToolWithIcons(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_icons", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolWithIcons(): bool {
    return true;
}

pub fn kindOf_19_ModelToolWithIcons(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolWithIcons(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_meta (fn, file 259 LOC)
pub fn spec19_ModelToolWithMeta(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolWithMeta(): bool {
    return true;
}

pub fn kindOf_19_ModelToolWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolWithMeta(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::annotate (fn, file 259 LOC)
pub fn spec19_ModelToolAnnotate(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "annotate", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolAnnotate(): bool {
    return true;
}

pub fn kindOf_19_ModelToolAnnotate(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolAnnotate(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_output_schema (fn, file 259 LOC)
pub fn spec19_ModelToolWithOutputSchema(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_output_schema", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolWithOutputSchema(): bool {
    return true;
}

pub fn kindOf_19_ModelToolWithOutputSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolWithOutputSchema(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_input_schema (fn, file 259 LOC)
pub fn spec19_ModelToolWithInputSchema(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_input_schema", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolWithInputSchema(): bool {
    return true;
}

pub fn kindOf_19_ModelToolWithInputSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolWithInputSchema(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::schema_as_json_value (fn, file 259 LOC)
pub fn spec19_ModelToolSchemaAsJsonValue(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "schema_as_json_value", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ModelToolSchemaAsJsonValue(): bool {
    return true;
}

pub fn kindOf_19_ModelToolSchemaAsJsonValue(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ModelToolSchemaAsJsonValue(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 service.client::ClientInitializeError (enum, file 3656 LOC)
pub fn spec19_ServiceClientClientInitializeError(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "enum", symbol_name: "ClientInitializeError", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientClientInitializeError(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientClientInitializeError(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceClientClientInitializeError(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::transport (fn, file 3656 LOC)
pub fn spec19_ServiceClientTransport(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "transport", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientTransport(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientTransport(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientTransport(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::auth_challenge (fn, file 3656 LOC)
pub fn spec19_ServiceClientAuthChallenge(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "auth_challenge", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientAuthChallenge(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientAuthChallenge(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientAuthChallenge(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::is_authorization_required (fn, file 3656 LOC)
pub fn spec19_ServiceClientIsAuthorizationRequired(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "is_authorization_required", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientIsAuthorizationRequired(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientIsAuthorizationRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientIsAuthorizationRequired(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::RoleClient (struct, file 3656 LOC)
pub fn spec19_ServiceClientRoleClient(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "struct", symbol_name: "RoleClient", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientRoleClient(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientRoleClient(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceClientRoleClient(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::select_protocol_version (fn, file 3656 LOC)
pub fn spec19_ServiceClientSelectProtocolVersion(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "select_protocol_version", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientSelectProtocolVersion(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientSelectProtocolVersion(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientSelectProtocolVersion(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::ServerSink (type, file 3656 LOC)
pub fn spec19_ServiceClientServerSink(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "type", symbol_name: "ServerSink", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientServerSink(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientServerSink(): []const u8 {
    return "type";
}

pub fn moduleOf_19_ServiceClientServerSink(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::DEFAULT_SUBSCRIPTION_CHANNEL_CAPACITY (const, file 3656 LOC)
pub fn spec19_ServiceClientDEFAULTSUBSCRIPTIONCHANNELCAPACITY(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "const", symbol_name: "DEFAULT_SUBSCRIPTION_CHANNEL_CAPACITY", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientDEFAULTSUBSCRIPTIONCHANNELCAPACITY(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientDEFAULTSUBSCRIPTIONCHANNELCAPACITY(): []const u8 {
    return "const";
}

pub fn moduleOf_19_ServiceClientDEFAULTSUBSCRIPTIONCHANNELCAPACITY(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::SubscriptionEnd (enum, file 3656 LOC)
pub fn spec19_ServiceClientSubscriptionEnd(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "enum", symbol_name: "SubscriptionEnd", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientSubscriptionEnd(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientSubscriptionEnd(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceClientSubscriptionEnd(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::Subscription (struct, file 3656 LOC)
pub fn spec19_ServiceClientSubscription(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "struct", symbol_name: "Subscription", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientSubscription(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientSubscription(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceClientSubscription(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::id (fn, file 3656 LOC)
pub fn spec19_ServiceClientId(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "id", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientId(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientId(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientId(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::acknowledged (fn, file 3656 LOC)
pub fn spec19_ServiceClientAcknowledged(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "acknowledged", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientAcknowledged(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientAcknowledged(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientAcknowledged(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::end (fn, file 3656 LOC)
pub fn spec19_ServiceClientEnd(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "fn", symbol_name: "end", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientEnd(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientEnd(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceClientEnd(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::ClientLifecycleMode (enum, file 3656 LOC)
pub fn spec19_ServiceClientClientLifecycleMode(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "enum", symbol_name: "ClientLifecycleMode", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientClientLifecycleMode(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientClientLifecycleMode(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceClientClientLifecycleMode(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::ClientServiceExt (trait, file 3656 LOC)
pub fn spec19_ServiceClientClientServiceExt(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "trait", symbol_name: "ClientServiceExt", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientClientServiceExt(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientClientServiceExt(): []const u8 {
    return "trait";
}

pub fn moduleOf_19_ServiceClientClientServiceExt(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.client::MergedList (struct, file 3656 LOC)
pub fn spec19_ServiceClientMergedList(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.client", item_kind: "struct", symbol_name: "MergedList", upstream_file_loc: 3656, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceClientMergedList(): bool {
    return true;
}

pub fn kindOf_19_ServiceClientMergedList(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceClientMergedList(): []const u8 {
    return "service.client";
}

// Upstream crates.io/rmcp@3.13.0 service.server::RoleServer (struct, file 1486 LOC)
pub fn spec19_ServiceServerRoleServer(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "struct", symbol_name: "RoleServer", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerRoleServer(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerRoleServer(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceServerRoleServer(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::ServerInitializeError (enum, file 1486 LOC)
pub fn spec19_ServiceServerServerInitializeError(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "enum", symbol_name: "ServerInitializeError", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerServerInitializeError(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerServerInitializeError(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceServerServerInitializeError(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::transport (fn, file 1486 LOC)
pub fn spec19_ServiceServerTransport(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "transport", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerTransport(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerTransport(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerTransport(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::ClientSink (type, file 1486 LOC)
pub fn spec19_ServiceServerClientSink(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "type", symbol_name: "ClientSink", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerClientSink(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerClientSink(): []const u8 {
    return "type";
}

pub fn moduleOf_19_ServiceServerClientSink(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::SubscriptionSendError (enum, file 1486 LOC)
pub fn spec19_ServiceServerSubscriptionSendError(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "enum", symbol_name: "SubscriptionSendError", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerSubscriptionSendError(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerSubscriptionSendError(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceServerSubscriptionSendError(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::SubscriptionSink (struct, file 1486 LOC)
pub fn spec19_ServiceServerSubscriptionSink(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "struct", symbol_name: "SubscriptionSink", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerSubscriptionSink(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerSubscriptionSink(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceServerSubscriptionSink(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::id (fn, file 1486 LOC)
pub fn spec19_ServiceServerId(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "id", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerId(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerId(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerId(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::accepted (fn, file 1486 LOC)
pub fn spec19_ServiceServerAccepted(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "accepted", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerAccepted(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerAccepted(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerAccepted(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::SubscriptionContext (struct, file 1486 LOC)
pub fn spec19_ServiceServerSubscriptionContext(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "struct", symbol_name: "SubscriptionContext", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerSubscriptionContext(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerSubscriptionContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceServerSubscriptionContext(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::requested (fn, file 1486 LOC)
pub fn spec19_ServiceServerRequested(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "requested", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerRequested(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerRequested(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerRequested(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::sink (fn, file 1486 LOC)
pub fn spec19_ServiceServerSink(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "sink", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerSink(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerSink(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerSink(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::request_context (fn, file 1486 LOC)
pub fn spec19_ServiceServerRequestContext(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "request_context", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerRequestContext(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerRequestContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerRequestContext(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::supports_sampling_tools (fn, file 1486 LOC)
pub fn spec19_ServiceServerSupportsSamplingTools(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "supports_sampling_tools", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerSupportsSamplingTools(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerSupportsSamplingTools(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerSupportsSamplingTools(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::ElicitationError (enum, file 1486 LOC)
pub fn spec19_ServiceServerElicitationError(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "enum", symbol_name: "ElicitationError", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerElicitationError(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerElicitationError(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceServerElicitationError(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::ElicitationSafe (trait, file 1486 LOC)
pub fn spec19_ServiceServerElicitationSafe(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "trait", symbol_name: "ElicitationSafe", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerElicitationSafe(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerElicitationSafe(): []const u8 {
    return "trait";
}

pub fn moduleOf_19_ServiceServerElicitationSafe(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::ElicitationMode (enum, file 1486 LOC)
pub fn spec19_ServiceServerElicitationMode(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "enum", symbol_name: "ElicitationMode", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerElicitationMode(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerElicitationMode(): []const u8 {
    return "enum";
}

pub fn moduleOf_19_ServiceServerElicitationMode(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.server::supported_elicitation_modes (fn, file 1486 LOC)
pub fn spec19_ServiceServerSupportedElicitationModes(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.server", item_kind: "fn", symbol_name: "supported_elicitation_modes", upstream_file_loc: 1486, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceServerSupportedElicitationModes(): bool {
    return true;
}

pub fn kindOf_19_ServiceServerSupportedElicitationModes(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceServerSupportedElicitationModes(): []const u8 {
    return "service.server";
}

// Upstream crates.io/rmcp@3.13.0 service.tower::TowerHandler (struct, file 54 LOC)
pub fn spec19_ServiceTowerTowerHandler(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.tower", item_kind: "struct", symbol_name: "TowerHandler", upstream_file_loc: 54, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceTowerTowerHandler(): bool {
    return true;
}

pub fn kindOf_19_ServiceTowerTowerHandler(): []const u8 {
    return "struct";
}

pub fn moduleOf_19_ServiceTowerTowerHandler(): []const u8 {
    return "service.tower";
}

// Upstream crates.io/rmcp@3.13.0 service.tower::new (fn, file 54 LOC)
pub fn spec19_ServiceTowerNew(): RmcpSpec19Entry {
    return RmcpSpec19Entry { module_path: "service.tower", item_kind: "fn", symbol_name: "new", upstream_file_loc: 54, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_19_ServiceTowerNew(): bool {
    return true;
}

pub fn kindOf_19_ServiceTowerNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_19_ServiceTowerNew(): []const u8 {
    return "service.tower";
}

pub const RMCP_SPEC_19_COUNT: usize = 44;

pub fn lookupRmcpSpec19(qualified: []const u8): (RmcpSpec19Entry)? {
    if (std.mem.eql(u8, qualified, "model.tool::new_with_raw")) { return spec19_ModelToolNewWithRaw(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_raw_output_schema")) { return spec19_ModelToolWithRawOutputSchema(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_annotations")) { return spec19_ModelToolWithAnnotations(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_icons")) { return spec19_ModelToolWithIcons(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_meta")) { return spec19_ModelToolWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.tool::annotate")) { return spec19_ModelToolAnnotate(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_output_schema")) { return spec19_ModelToolWithOutputSchema(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_input_schema")) { return spec19_ModelToolWithInputSchema(); }
    if (std.mem.eql(u8, qualified, "model.tool::schema_as_json_value")) { return spec19_ModelToolSchemaAsJsonValue(); }
    if (std.mem.eql(u8, qualified, "service.client::ClientInitializeError")) { return spec19_ServiceClientClientInitializeError(); }
    if (std.mem.eql(u8, qualified, "service.client::transport")) { return spec19_ServiceClientTransport(); }
    if (std.mem.eql(u8, qualified, "service.client::auth_challenge")) { return spec19_ServiceClientAuthChallenge(); }
    if (std.mem.eql(u8, qualified, "service.client::is_authorization_required")) { return spec19_ServiceClientIsAuthorizationRequired(); }
    if (std.mem.eql(u8, qualified, "service.client::RoleClient")) { return spec19_ServiceClientRoleClient(); }
    if (std.mem.eql(u8, qualified, "service.client::select_protocol_version")) { return spec19_ServiceClientSelectProtocolVersion(); }
    if (std.mem.eql(u8, qualified, "service.client::ServerSink")) { return spec19_ServiceClientServerSink(); }
    if (std.mem.eql(u8, qualified, "service.client::DEFAULT_SUBSCRIPTION_CHANNEL_CAPACITY")) { return spec19_ServiceClientDEFAULTSUBSCRIPTIONCHANNELCAPACITY(); }
    if (std.mem.eql(u8, qualified, "service.client::SubscriptionEnd")) { return spec19_ServiceClientSubscriptionEnd(); }
    if (std.mem.eql(u8, qualified, "service.client::Subscription")) { return spec19_ServiceClientSubscription(); }
    if (std.mem.eql(u8, qualified, "service.client::id")) { return spec19_ServiceClientId(); }
    if (std.mem.eql(u8, qualified, "service.client::acknowledged")) { return spec19_ServiceClientAcknowledged(); }
    if (std.mem.eql(u8, qualified, "service.client::end")) { return spec19_ServiceClientEnd(); }
    if (std.mem.eql(u8, qualified, "service.client::ClientLifecycleMode")) { return spec19_ServiceClientClientLifecycleMode(); }
    if (std.mem.eql(u8, qualified, "service.client::ClientServiceExt")) { return spec19_ServiceClientClientServiceExt(); }
    if (std.mem.eql(u8, qualified, "service.client::MergedList")) { return spec19_ServiceClientMergedList(); }
    if (std.mem.eql(u8, qualified, "service.server::RoleServer")) { return spec19_ServiceServerRoleServer(); }
    if (std.mem.eql(u8, qualified, "service.server::ServerInitializeError")) { return spec19_ServiceServerServerInitializeError(); }
    if (std.mem.eql(u8, qualified, "service.server::transport")) { return spec19_ServiceServerTransport(); }
    if (std.mem.eql(u8, qualified, "service.server::ClientSink")) { return spec19_ServiceServerClientSink(); }
    if (std.mem.eql(u8, qualified, "service.server::SubscriptionSendError")) { return spec19_ServiceServerSubscriptionSendError(); }
    if (std.mem.eql(u8, qualified, "service.server::SubscriptionSink")) { return spec19_ServiceServerSubscriptionSink(); }
    if (std.mem.eql(u8, qualified, "service.server::id")) { return spec19_ServiceServerId(); }
    if (std.mem.eql(u8, qualified, "service.server::accepted")) { return spec19_ServiceServerAccepted(); }
    if (std.mem.eql(u8, qualified, "service.server::SubscriptionContext")) { return spec19_ServiceServerSubscriptionContext(); }
    if (std.mem.eql(u8, qualified, "service.server::requested")) { return spec19_ServiceServerRequested(); }
    if (std.mem.eql(u8, qualified, "service.server::sink")) { return spec19_ServiceServerSink(); }
    if (std.mem.eql(u8, qualified, "service.server::request_context")) { return spec19_ServiceServerRequestContext(); }
    if (std.mem.eql(u8, qualified, "service.server::supports_sampling_tools")) { return spec19_ServiceServerSupportsSamplingTools(); }
    if (std.mem.eql(u8, qualified, "service.server::ElicitationError")) { return spec19_ServiceServerElicitationError(); }
    if (std.mem.eql(u8, qualified, "service.server::ElicitationSafe")) { return spec19_ServiceServerElicitationSafe(); }
    if (std.mem.eql(u8, qualified, "service.server::ElicitationMode")) { return spec19_ServiceServerElicitationMode(); }
    if (std.mem.eql(u8, qualified, "service.server::supported_elicitation_modes")) { return spec19_ServiceServerSupportedElicitationModes(); }
    if (std.mem.eql(u8, qualified, "service.tower::TowerHandler")) { return spec19_ServiceTowerTowerHandler(); }
    if (std.mem.eql(u8, qualified, "service.tower::new")) { return spec19_ServiceTowerNew(); }
    return null;
}
