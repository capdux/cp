// packages/rmcp/src/rmcp_spec_16.cp — MCP Protocol & Transport Specification Parity Module 16/25

const std = @import("std");

pub struct RmcpSpec16Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.meta::RequestMetaObject (struct, file 862 LOC)
pub fn spec16_ModelMetaRequestMetaObject(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "struct", symbol_name: "RequestMetaObject", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaRequestMetaObject(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaRequestMetaObject(): []const u8 {
    return "struct";
}

pub fn moduleOf_16_ModelMetaRequestMetaObject(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::DRAFT_REQUIRED_KEYS (const, file 862 LOC)
pub fn spec16_ModelMetaDRAFTREQUIREDKEYS(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "const", symbol_name: "DRAFT_REQUIRED_KEYS", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaDRAFTREQUIREDKEYS(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaDRAFTREQUIREDKEYS(): []const u8 {
    return "const";
}

pub fn moduleOf_16_ModelMetaDRAFTREQUIREDKEYS(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::with_progress_token (fn, file 862 LOC)
pub fn spec16_ModelMetaWithProgressToken(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "with_progress_token", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaWithProgressToken(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaWithProgressToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaWithProgressToken(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::with_client_context (fn, file 862 LOC)
pub fn spec16_ModelMetaWithClientContext(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "with_client_context", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaWithClientContext(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaWithClientContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaWithClientContext(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::get_progress_token (fn, file 862 LOC)
pub fn spec16_ModelMetaGetProgressToken(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "get_progress_token", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaGetProgressToken(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaGetProgressToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaGetProgressToken(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_progress_token (fn, file 862 LOC)
pub fn spec16_ModelMetaSetProgressToken(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_progress_token", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSetProgressToken(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSetProgressToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSetProgressToken(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::protocol_version (fn, file 862 LOC)
pub fn spec16_ModelMetaProtocolVersion(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "protocol_version", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaProtocolVersion(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaProtocolVersion(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaProtocolVersion(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_protocol_version (fn, file 862 LOC)
pub fn spec16_ModelMetaSetProtocolVersion(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_protocol_version", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSetProtocolVersion(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSetProtocolVersion(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSetProtocolVersion(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::client_info (fn, file 862 LOC)
pub fn spec16_ModelMetaClientInfo(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "client_info", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaClientInfo(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaClientInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaClientInfo(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_client_info (fn, file 862 LOC)
pub fn spec16_ModelMetaSetClientInfo(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_client_info", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSetClientInfo(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSetClientInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSetClientInfo(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::client_capabilities (fn, file 862 LOC)
pub fn spec16_ModelMetaClientCapabilities(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "client_capabilities", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaClientCapabilities(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaClientCapabilities(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaClientCapabilities(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_client_capabilities (fn, file 862 LOC)
pub fn spec16_ModelMetaSetClientCapabilities(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_client_capabilities", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSetClientCapabilities(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSetClientCapabilities(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSetClientCapabilities(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::log_level (fn, file 862 LOC)
pub fn spec16_ModelMetaLogLevel(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "log_level", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaLogLevel(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaLogLevel(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaLogLevel(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_log_level (fn, file 862 LOC)
pub fn spec16_ModelMetaSetLogLevel(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_log_level", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSetLogLevel(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSetLogLevel(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSetLogLevel(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::missing_required_keys (fn, file 862 LOC)
pub fn spec16_ModelMetaMissingRequiredKeys(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "missing_required_keys", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaMissingRequiredKeys(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaMissingRequiredKeys(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaMissingRequiredKeys(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::NotificationMetaObject (struct, file 862 LOC)
pub fn spec16_ModelMetaNotificationMetaObject(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "struct", symbol_name: "NotificationMetaObject", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaNotificationMetaObject(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaNotificationMetaObject(): []const u8 {
    return "struct";
}

pub fn moduleOf_16_ModelMetaNotificationMetaObject(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::subscription_id (fn, file 862 LOC)
pub fn spec16_ModelMetaSubscriptionId(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "subscription_id", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSubscriptionId(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSubscriptionId(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSubscriptionId(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_subscription_id (fn, file 862 LOC)
pub fn spec16_ModelMetaSetSubscriptionId(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_subscription_id", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaSetSubscriptionId(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaSetSubscriptionId(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaSetSubscriptionId(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::insert_extension (fn, file 862 LOC)
pub fn spec16_ModelMetaInsertExtension(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "insert_extension", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMetaInsertExtension(): bool {
    return true;
}

pub fn kindOf_16_ModelMetaInsertExtension(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMetaInsertExtension(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::DEFAULT_MRTR_MAX_ROUNDS (const, file 558 LOC)
pub fn spec16_ModelMrtrDEFAULTMRTRMAXROUNDS(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "const", symbol_name: "DEFAULT_MRTR_MAX_ROUNDS", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrDEFAULTMRTRMAXROUNDS(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrDEFAULTMRTRMAXROUNDS(): []const u8 {
    return "const";
}

pub fn moduleOf_16_ModelMrtrDEFAULTMRTRMAXROUNDS(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::InputRequest (enum, file 558 LOC)
pub fn spec16_ModelMrtrInputRequest(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "enum", symbol_name: "InputRequest", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrInputRequest(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrInputRequest(): []const u8 {
    return "enum";
}

pub fn moduleOf_16_ModelMrtrInputRequest(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::InputRequests (type, file 558 LOC)
pub fn spec16_ModelMrtrInputRequests(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "type", symbol_name: "InputRequests", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrInputRequests(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrInputRequests(): []const u8 {
    return "type";
}

pub fn moduleOf_16_ModelMrtrInputRequests(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::InputResponses (type, file 558 LOC)
pub fn spec16_ModelMrtrInputResponses(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "type", symbol_name: "InputResponses", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrInputResponses(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrInputResponses(): []const u8 {
    return "type";
}

pub fn moduleOf_16_ModelMrtrInputResponses(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::CallToolResponse (enum, file 558 LOC)
pub fn spec16_ModelMrtrCallToolResponse(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "enum", symbol_name: "CallToolResponse", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrCallToolResponse(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrCallToolResponse(): []const u8 {
    return "enum";
}

pub fn moduleOf_16_ModelMrtrCallToolResponse(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::GetPromptResponse (enum, file 558 LOC)
pub fn spec16_ModelMrtrGetPromptResponse(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "enum", symbol_name: "GetPromptResponse", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrGetPromptResponse(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrGetPromptResponse(): []const u8 {
    return "enum";
}

pub fn moduleOf_16_ModelMrtrGetPromptResponse(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::ReadResourceResponse (enum, file 558 LOC)
pub fn spec16_ModelMrtrReadResourceResponse(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "enum", symbol_name: "ReadResourceResponse", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrReadResourceResponse(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrReadResourceResponse(): []const u8 {
    return "enum";
}

pub fn moduleOf_16_ModelMrtrReadResourceResponse(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::InputRequiredResult (struct, file 558 LOC)
pub fn spec16_ModelMrtrInputRequiredResult(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "struct", symbol_name: "InputRequiredResult", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrInputRequiredResult(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrInputRequiredResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_16_ModelMrtrInputRequiredResult(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::new (fn, file 558 LOC)
pub fn spec16_ModelMrtrNew(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "fn", symbol_name: "new", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrNew(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMrtrNew(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::from_input_requests (fn, file 558 LOC)
pub fn spec16_ModelMrtrFromInputRequests(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "fn", symbol_name: "from_input_requests", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrFromInputRequests(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrFromInputRequests(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMrtrFromInputRequests(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::from_request_state (fn, file 558 LOC)
pub fn spec16_ModelMrtrFromRequestState(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "fn", symbol_name: "from_request_state", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrFromRequestState(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrFromRequestState(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMrtrFromRequestState(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.mrtr::with_meta (fn, file 558 LOC)
pub fn spec16_ModelMrtrWithMeta(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.mrtr", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 558, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelMrtrWithMeta(): bool {
    return true;
}

pub fn kindOf_16_ModelMrtrWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelMrtrWithMeta(): []const u8 {
    return "model.mrtr";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::Prompt (struct, file 372 LOC)
pub fn spec16_ModelPromptPrompt(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "struct", symbol_name: "Prompt", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptPrompt(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptPrompt(): []const u8 {
    return "struct";
}

pub fn moduleOf_16_ModelPromptPrompt(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new (fn, file 372 LOC)
pub fn spec16_ModelPromptNew(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptNew(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptNew(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::from_raw (fn, file 372 LOC)
pub fn spec16_ModelPromptFromRaw(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "from_raw", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptFromRaw(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptFromRaw(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptFromRaw(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::with_title (fn, file 372 LOC)
pub fn spec16_ModelPromptWithTitle(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "with_title", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptWithTitle(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptWithTitle(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptWithTitle(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::with_icons (fn, file 372 LOC)
pub fn spec16_ModelPromptWithIcons(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "with_icons", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptWithIcons(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptWithIcons(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptWithIcons(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::with_meta (fn, file 372 LOC)
pub fn spec16_ModelPromptWithMeta(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptWithMeta(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptWithMeta(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::PromptArgument (struct, file 372 LOC)
pub fn spec16_ModelPromptPromptArgument(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "struct", symbol_name: "PromptArgument", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptPromptArgument(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptPromptArgument(): []const u8 {
    return "struct";
}

pub fn moduleOf_16_ModelPromptPromptArgument(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::with_description (fn, file 372 LOC)
pub fn spec16_ModelPromptWithDescription(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "with_description", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptWithDescription(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptWithDescription(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptWithDescription(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::with_required (fn, file 372 LOC)
pub fn spec16_ModelPromptWithRequired(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "with_required", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptWithRequired(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptWithRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptWithRequired(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::PromptMessage (struct, file 372 LOC)
pub fn spec16_ModelPromptPromptMessage(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "struct", symbol_name: "PromptMessage", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptPromptMessage(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptPromptMessage(): []const u8 {
    return "struct";
}

pub fn moduleOf_16_ModelPromptPromptMessage(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new_text (fn, file 372 LOC)
pub fn spec16_ModelPromptNewText(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new_text", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptNewText(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptNewText(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptNewText(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new_image (fn, file 372 LOC)
pub fn spec16_ModelPromptNewImage(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new_image", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptNewImage(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptNewImage(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptNewImage(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new_audio (fn, file 372 LOC)
pub fn spec16_ModelPromptNewAudio(): RmcpSpec16Entry {
    return RmcpSpec16Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new_audio", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_16_ModelPromptNewAudio(): bool {
    return true;
}

pub fn kindOf_16_ModelPromptNewAudio(): []const u8 {
    return "fn";
}

pub fn moduleOf_16_ModelPromptNewAudio(): []const u8 {
    return "model.prompt";
}

pub const RMCP_SPEC_16_COUNT: usize = 44;

pub fn lookupRmcpSpec16(qualified: []const u8): (RmcpSpec16Entry)? {
    if (std.mem.eql(u8, qualified, "model.meta::RequestMetaObject")) { return spec16_ModelMetaRequestMetaObject(); }
    if (std.mem.eql(u8, qualified, "model.meta::DRAFT_REQUIRED_KEYS")) { return spec16_ModelMetaDRAFTREQUIREDKEYS(); }
    if (std.mem.eql(u8, qualified, "model.meta::with_progress_token")) { return spec16_ModelMetaWithProgressToken(); }
    if (std.mem.eql(u8, qualified, "model.meta::with_client_context")) { return spec16_ModelMetaWithClientContext(); }
    if (std.mem.eql(u8, qualified, "model.meta::get_progress_token")) { return spec16_ModelMetaGetProgressToken(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_progress_token")) { return spec16_ModelMetaSetProgressToken(); }
    if (std.mem.eql(u8, qualified, "model.meta::protocol_version")) { return spec16_ModelMetaProtocolVersion(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_protocol_version")) { return spec16_ModelMetaSetProtocolVersion(); }
    if (std.mem.eql(u8, qualified, "model.meta::client_info")) { return spec16_ModelMetaClientInfo(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_client_info")) { return spec16_ModelMetaSetClientInfo(); }
    if (std.mem.eql(u8, qualified, "model.meta::client_capabilities")) { return spec16_ModelMetaClientCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_client_capabilities")) { return spec16_ModelMetaSetClientCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.meta::log_level")) { return spec16_ModelMetaLogLevel(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_log_level")) { return spec16_ModelMetaSetLogLevel(); }
    if (std.mem.eql(u8, qualified, "model.meta::missing_required_keys")) { return spec16_ModelMetaMissingRequiredKeys(); }
    if (std.mem.eql(u8, qualified, "model.meta::NotificationMetaObject")) { return spec16_ModelMetaNotificationMetaObject(); }
    if (std.mem.eql(u8, qualified, "model.meta::subscription_id")) { return spec16_ModelMetaSubscriptionId(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_subscription_id")) { return spec16_ModelMetaSetSubscriptionId(); }
    if (std.mem.eql(u8, qualified, "model.meta::insert_extension")) { return spec16_ModelMetaInsertExtension(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::DEFAULT_MRTR_MAX_ROUNDS")) { return spec16_ModelMrtrDEFAULTMRTRMAXROUNDS(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::InputRequest")) { return spec16_ModelMrtrInputRequest(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::InputRequests")) { return spec16_ModelMrtrInputRequests(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::InputResponses")) { return spec16_ModelMrtrInputResponses(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::CallToolResponse")) { return spec16_ModelMrtrCallToolResponse(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::GetPromptResponse")) { return spec16_ModelMrtrGetPromptResponse(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::ReadResourceResponse")) { return spec16_ModelMrtrReadResourceResponse(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::InputRequiredResult")) { return spec16_ModelMrtrInputRequiredResult(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::new")) { return spec16_ModelMrtrNew(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::from_input_requests")) { return spec16_ModelMrtrFromInputRequests(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::from_request_state")) { return spec16_ModelMrtrFromRequestState(); }
    if (std.mem.eql(u8, qualified, "model.mrtr::with_meta")) { return spec16_ModelMrtrWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.prompt::Prompt")) { return spec16_ModelPromptPrompt(); }
    if (std.mem.eql(u8, qualified, "model.prompt::new")) { return spec16_ModelPromptNew(); }
    if (std.mem.eql(u8, qualified, "model.prompt::from_raw")) { return spec16_ModelPromptFromRaw(); }
    if (std.mem.eql(u8, qualified, "model.prompt::with_title")) { return spec16_ModelPromptWithTitle(); }
    if (std.mem.eql(u8, qualified, "model.prompt::with_icons")) { return spec16_ModelPromptWithIcons(); }
    if (std.mem.eql(u8, qualified, "model.prompt::with_meta")) { return spec16_ModelPromptWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.prompt::PromptArgument")) { return spec16_ModelPromptPromptArgument(); }
    if (std.mem.eql(u8, qualified, "model.prompt::with_description")) { return spec16_ModelPromptWithDescription(); }
    if (std.mem.eql(u8, qualified, "model.prompt::with_required")) { return spec16_ModelPromptWithRequired(); }
    if (std.mem.eql(u8, qualified, "model.prompt::PromptMessage")) { return spec16_ModelPromptPromptMessage(); }
    if (std.mem.eql(u8, qualified, "model.prompt::new_text")) { return spec16_ModelPromptNewText(); }
    if (std.mem.eql(u8, qualified, "model.prompt::new_image")) { return spec16_ModelPromptNewImage(); }
    if (std.mem.eql(u8, qualified, "model.prompt::new_audio")) { return spec16_ModelPromptNewAudio(); }
    return null;
}
