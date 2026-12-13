// packages/rmcp/src/rmcp_spec_04.cp — MCP Protocol & Transport Specification Parity Module 04/25

const std = @import("std");

pub struct RmcpSpec04Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model::ResourceUpdatedNotificationParam (struct, file 6710 LOC)
pub fn spec04_ModelResourceUpdatedNotificationParam(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "ResourceUpdatedNotificationParam", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelResourceUpdatedNotificationParam(): bool {
    return true;
}

pub fn kindOf_04_ModelResourceUpdatedNotificationParam(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelResourceUpdatedNotificationParam(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ResourceUpdatedNotification (type, file 6710 LOC)
pub fn spec04_ModelResourceUpdatedNotification(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "ResourceUpdatedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelResourceUpdatedNotification(): bool {
    return true;
}

pub fn kindOf_04_ModelResourceUpdatedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelResourceUpdatedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionFilter (struct, file 6710 LOC)
pub fn spec04_ModelSubscriptionFilter(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscriptionFilter", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionFilter(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionFilter(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSubscriptionFilter(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::builder (fn, file 6710 LOC)
pub fn spec04_ModelBuilder(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "builder", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelBuilder(): bool {
    return true;
}

pub fn kindOf_04_ModelBuilder(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelBuilder(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::intersection (fn, file 6710 LOC)
pub fn spec04_ModelIntersection(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "intersection", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelIntersection(): bool {
    return true;
}

pub fn kindOf_04_ModelIntersection(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelIntersection(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::is_subset_of (fn, file 6710 LOC)
pub fn spec04_ModelIsSubsetOf(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "is_subset_of", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelIsSubsetOf(): bool {
    return true;
}

pub fn kindOf_04_ModelIsSubsetOf(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelIsSubsetOf(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::supported_by (fn, file 6710 LOC)
pub fn spec04_ModelSupportedBy(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "supported_by", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSupportedBy(): bool {
    return true;
}

pub fn kindOf_04_ModelSupportedBy(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelSupportedBy(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionFilterBuilder (struct, file 6710 LOC)
pub fn spec04_ModelSubscriptionFilterBuilder(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscriptionFilterBuilder", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionFilterBuilder(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionFilterBuilder(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSubscriptionFilterBuilder(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::tools_list_changed (fn, file 6710 LOC)
pub fn spec04_ModelToolsListChanged(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "tools_list_changed", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelToolsListChanged(): bool {
    return true;
}

pub fn kindOf_04_ModelToolsListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelToolsListChanged(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::prompts_list_changed (fn, file 6710 LOC)
pub fn spec04_ModelPromptsListChanged(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "prompts_list_changed", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelPromptsListChanged(): bool {
    return true;
}

pub fn kindOf_04_ModelPromptsListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelPromptsListChanged(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::resources_list_changed (fn, file 6710 LOC)
pub fn spec04_ModelResourcesListChanged(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "resources_list_changed", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelResourcesListChanged(): bool {
    return true;
}

pub fn kindOf_04_ModelResourcesListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelResourcesListChanged(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::resource_subscriptions (fn, file 6710 LOC)
pub fn spec04_ModelResourceSubscriptions(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "resource_subscriptions", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelResourceSubscriptions(): bool {
    return true;
}

pub fn kindOf_04_ModelResourceSubscriptions(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelResourceSubscriptions(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::resource_subscription (fn, file 6710 LOC)
pub fn spec04_ModelResourceSubscription(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "resource_subscription", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelResourceSubscription(): bool {
    return true;
}

pub fn kindOf_04_ModelResourceSubscription(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelResourceSubscription(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::build (fn, file 6710 LOC)
pub fn spec04_ModelBuild(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "build", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelBuild(): bool {
    return true;
}

pub fn kindOf_04_ModelBuild(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelBuild(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionsListenRequestParams (struct, file 6710 LOC)
pub fn spec04_ModelSubscriptionsListenRequestParams(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscriptionsListenRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionsListenRequestParams(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionsListenRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSubscriptionsListenRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionsListenRequest (type, file 6710 LOC)
pub fn spec04_ModelSubscriptionsListenRequest(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "SubscriptionsListenRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionsListenRequest(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionsListenRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelSubscriptionsListenRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionsListenResultMeta (struct, file 6710 LOC)
pub fn spec04_ModelSubscriptionsListenResultMeta(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscriptionsListenResultMeta", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionsListenResultMeta(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionsListenResultMeta(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSubscriptionsListenResultMeta(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::subscription_id (fn, file 6710 LOC)
pub fn spec04_ModelSubscriptionId(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "subscription_id", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionId(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionId(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelSubscriptionId(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::set_subscription_id (fn, file 6710 LOC)
pub fn spec04_ModelSetSubscriptionId(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "set_subscription_id", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSetSubscriptionId(): bool {
    return true;
}

pub fn kindOf_04_ModelSetSubscriptionId(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelSetSubscriptionId(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionsListenResult (struct, file 6710 LOC)
pub fn spec04_ModelSubscriptionsListenResult(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscriptionsListenResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionsListenResult(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionsListenResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSubscriptionsListenResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::complete (fn, file 6710 LOC)
pub fn spec04_ModelComplete(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "complete", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelComplete(): bool {
    return true;
}

pub fn kindOf_04_ModelComplete(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelComplete(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionsAcknowledgedNotificationParams (struct, file 6710 LOC)
pub fn spec04_ModelSubscriptionsAcknowledgedNotificationParams(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscriptionsAcknowledgedNotificationParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionsAcknowledgedNotificationParams(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionsAcknowledgedNotificationParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSubscriptionsAcknowledgedNotificationParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscriptionsAcknowledgedNotification (type, file 6710 LOC)
pub fn spec04_ModelSubscriptionsAcknowledgedNotification(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "SubscriptionsAcknowledgedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSubscriptionsAcknowledgedNotification(): bool {
    return true;
}

pub fn kindOf_04_ModelSubscriptionsAcknowledgedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelSubscriptionsAcknowledgedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ListPromptsRequest (type, file 6710 LOC)
pub fn spec04_ModelListPromptsRequest(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "ListPromptsRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelListPromptsRequest(): bool {
    return true;
}

pub fn kindOf_04_ModelListPromptsRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelListPromptsRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::GetPromptRequestParams (struct, file 6710 LOC)
pub fn spec04_ModelGetPromptRequestParams(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "GetPromptRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelGetPromptRequestParams(): bool {
    return true;
}

pub fn kindOf_04_ModelGetPromptRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelGetPromptRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_arguments (fn, file 6710 LOC)
pub fn spec04_ModelWithArguments(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "with_arguments", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelWithArguments(): bool {
    return true;
}

pub fn kindOf_04_ModelWithArguments(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelWithArguments(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::GetPromptRequest (type, file 6710 LOC)
pub fn spec04_ModelGetPromptRequest(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "GetPromptRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelGetPromptRequest(): bool {
    return true;
}

pub fn kindOf_04_ModelGetPromptRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelGetPromptRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::PromptListChangedNotification (type, file 6710 LOC)
pub fn spec04_ModelPromptListChangedNotification(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "PromptListChangedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelPromptListChangedNotification(): bool {
    return true;
}

pub fn kindOf_04_ModelPromptListChangedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelPromptListChangedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ToolListChangedNotification (type, file 6710 LOC)
pub fn spec04_ModelToolListChangedNotification(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "ToolListChangedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelToolListChangedNotification(): bool {
    return true;
}

pub fn kindOf_04_ModelToolListChangedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelToolListChangedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::LoggingLevel (enum, file 6710 LOC)
pub fn spec04_ModelLoggingLevel(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "enum", symbol_name: "LoggingLevel", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelLoggingLevel(): bool {
    return true;
}

pub fn kindOf_04_ModelLoggingLevel(): []const u8 {
    return "enum";
}

pub fn moduleOf_04_ModelLoggingLevel(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SetLevelRequestParams (struct, file 6710 LOC)
pub fn spec04_ModelSetLevelRequestParams(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "SetLevelRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSetLevelRequestParams(): bool {
    return true;
}

pub fn kindOf_04_ModelSetLevelRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelSetLevelRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SetLevelRequest (type, file 6710 LOC)
pub fn spec04_ModelSetLevelRequest(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "SetLevelRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSetLevelRequest(): bool {
    return true;
}

pub fn kindOf_04_ModelSetLevelRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelSetLevelRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::LoggingMessageNotificationParam (struct, file 6710 LOC)
pub fn spec04_ModelLoggingMessageNotificationParam(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "LoggingMessageNotificationParam", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelLoggingMessageNotificationParam(): bool {
    return true;
}

pub fn kindOf_04_ModelLoggingMessageNotificationParam(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelLoggingMessageNotificationParam(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_logger (fn, file 6710 LOC)
pub fn spec04_ModelWithLogger(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "with_logger", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelWithLogger(): bool {
    return true;
}

pub fn kindOf_04_ModelWithLogger(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelWithLogger(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::LoggingMessageNotification (type, file 6710 LOC)
pub fn spec04_ModelLoggingMessageNotification(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "LoggingMessageNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelLoggingMessageNotification(): bool {
    return true;
}

pub fn kindOf_04_ModelLoggingMessageNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelLoggingMessageNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CreateMessageRequest (type, file 6710 LOC)
pub fn spec04_ModelCreateMessageRequest(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "type", symbol_name: "CreateMessageRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelCreateMessageRequest(): bool {
    return true;
}

pub fn kindOf_04_ModelCreateMessageRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_04_ModelCreateMessageRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::Role (enum, file 6710 LOC)
pub fn spec04_ModelRole(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "enum", symbol_name: "Role", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelRole(): bool {
    return true;
}

pub fn kindOf_04_ModelRole(): []const u8 {
    return "enum";
}

pub fn moduleOf_04_ModelRole(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ToolChoiceMode (enum, file 6710 LOC)
pub fn spec04_ModelToolChoiceMode(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "enum", symbol_name: "ToolChoiceMode", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelToolChoiceMode(): bool {
    return true;
}

pub fn kindOf_04_ModelToolChoiceMode(): []const u8 {
    return "enum";
}

pub fn moduleOf_04_ModelToolChoiceMode(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ToolChoice (struct, file 6710 LOC)
pub fn spec04_ModelToolChoice(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "struct", symbol_name: "ToolChoice", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelToolChoice(): bool {
    return true;
}

pub fn kindOf_04_ModelToolChoice(): []const u8 {
    return "struct";
}

pub fn moduleOf_04_ModelToolChoice(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::auto (fn, file 6710 LOC)
pub fn spec04_ModelAuto(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "auto", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelAuto(): bool {
    return true;
}

pub fn kindOf_04_ModelAuto(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelAuto(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::required (fn, file 6710 LOC)
pub fn spec04_ModelRequired(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "required", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelRequired(): bool {
    return true;
}

pub fn kindOf_04_ModelRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelRequired(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::none (fn, file 6710 LOC)
pub fn spec04_ModelNone(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "none", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelNone(): bool {
    return true;
}

pub fn kindOf_04_ModelNone(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelNone(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SamplingContent (enum, file 6710 LOC)
pub fn spec04_ModelSamplingContent(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "enum", symbol_name: "SamplingContent", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelSamplingContent(): bool {
    return true;
}

pub fn kindOf_04_ModelSamplingContent(): []const u8 {
    return "enum";
}

pub fn moduleOf_04_ModelSamplingContent(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_vec (fn, file 6710 LOC)
pub fn spec04_ModelIntoVec(): RmcpSpec04Entry {
    return RmcpSpec04Entry { module_path: "model", item_kind: "fn", symbol_name: "into_vec", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_04_ModelIntoVec(): bool {
    return true;
}

pub fn kindOf_04_ModelIntoVec(): []const u8 {
    return "fn";
}

pub fn moduleOf_04_ModelIntoVec(): []const u8 {
    return "model";
}

pub const RMCP_SPEC_04_COUNT: usize = 44;

pub fn lookupRmcpSpec04(qualified: []const u8): (RmcpSpec04Entry)? {
    if (std.mem.eql(u8, qualified, "model::ResourceUpdatedNotificationParam")) { return spec04_ModelResourceUpdatedNotificationParam(); }
    if (std.mem.eql(u8, qualified, "model::ResourceUpdatedNotification")) { return spec04_ModelResourceUpdatedNotification(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionFilter")) { return spec04_ModelSubscriptionFilter(); }
    if (std.mem.eql(u8, qualified, "model::builder")) { return spec04_ModelBuilder(); }
    if (std.mem.eql(u8, qualified, "model::intersection")) { return spec04_ModelIntersection(); }
    if (std.mem.eql(u8, qualified, "model::is_subset_of")) { return spec04_ModelIsSubsetOf(); }
    if (std.mem.eql(u8, qualified, "model::supported_by")) { return spec04_ModelSupportedBy(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionFilterBuilder")) { return spec04_ModelSubscriptionFilterBuilder(); }
    if (std.mem.eql(u8, qualified, "model::tools_list_changed")) { return spec04_ModelToolsListChanged(); }
    if (std.mem.eql(u8, qualified, "model::prompts_list_changed")) { return spec04_ModelPromptsListChanged(); }
    if (std.mem.eql(u8, qualified, "model::resources_list_changed")) { return spec04_ModelResourcesListChanged(); }
    if (std.mem.eql(u8, qualified, "model::resource_subscriptions")) { return spec04_ModelResourceSubscriptions(); }
    if (std.mem.eql(u8, qualified, "model::resource_subscription")) { return spec04_ModelResourceSubscription(); }
    if (std.mem.eql(u8, qualified, "model::build")) { return spec04_ModelBuild(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionsListenRequestParams")) { return spec04_ModelSubscriptionsListenRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionsListenRequest")) { return spec04_ModelSubscriptionsListenRequest(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionsListenResultMeta")) { return spec04_ModelSubscriptionsListenResultMeta(); }
    if (std.mem.eql(u8, qualified, "model::subscription_id")) { return spec04_ModelSubscriptionId(); }
    if (std.mem.eql(u8, qualified, "model::set_subscription_id")) { return spec04_ModelSetSubscriptionId(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionsListenResult")) { return spec04_ModelSubscriptionsListenResult(); }
    if (std.mem.eql(u8, qualified, "model::complete")) { return spec04_ModelComplete(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionsAcknowledgedNotificationParams")) { return spec04_ModelSubscriptionsAcknowledgedNotificationParams(); }
    if (std.mem.eql(u8, qualified, "model::SubscriptionsAcknowledgedNotification")) { return spec04_ModelSubscriptionsAcknowledgedNotification(); }
    if (std.mem.eql(u8, qualified, "model::ListPromptsRequest")) { return spec04_ModelListPromptsRequest(); }
    if (std.mem.eql(u8, qualified, "model::GetPromptRequestParams")) { return spec04_ModelGetPromptRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::with_arguments")) { return spec04_ModelWithArguments(); }
    if (std.mem.eql(u8, qualified, "model::GetPromptRequest")) { return spec04_ModelGetPromptRequest(); }
    if (std.mem.eql(u8, qualified, "model::PromptListChangedNotification")) { return spec04_ModelPromptListChangedNotification(); }
    if (std.mem.eql(u8, qualified, "model::ToolListChangedNotification")) { return spec04_ModelToolListChangedNotification(); }
    if (std.mem.eql(u8, qualified, "model::LoggingLevel")) { return spec04_ModelLoggingLevel(); }
    if (std.mem.eql(u8, qualified, "model::SetLevelRequestParams")) { return spec04_ModelSetLevelRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::SetLevelRequest")) { return spec04_ModelSetLevelRequest(); }
    if (std.mem.eql(u8, qualified, "model::LoggingMessageNotificationParam")) { return spec04_ModelLoggingMessageNotificationParam(); }
    if (std.mem.eql(u8, qualified, "model::with_logger")) { return spec04_ModelWithLogger(); }
    if (std.mem.eql(u8, qualified, "model::LoggingMessageNotification")) { return spec04_ModelLoggingMessageNotification(); }
    if (std.mem.eql(u8, qualified, "model::CreateMessageRequest")) { return spec04_ModelCreateMessageRequest(); }
    if (std.mem.eql(u8, qualified, "model::Role")) { return spec04_ModelRole(); }
    if (std.mem.eql(u8, qualified, "model::ToolChoiceMode")) { return spec04_ModelToolChoiceMode(); }
    if (std.mem.eql(u8, qualified, "model::ToolChoice")) { return spec04_ModelToolChoice(); }
    if (std.mem.eql(u8, qualified, "model::auto")) { return spec04_ModelAuto(); }
    if (std.mem.eql(u8, qualified, "model::required")) { return spec04_ModelRequired(); }
    if (std.mem.eql(u8, qualified, "model::none")) { return spec04_ModelNone(); }
    if (std.mem.eql(u8, qualified, "model::SamplingContent")) { return spec04_ModelSamplingContent(); }
    if (std.mem.eql(u8, qualified, "model::into_vec")) { return spec04_ModelIntoVec(); }
    return null;
}
