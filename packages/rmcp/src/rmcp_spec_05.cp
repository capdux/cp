// packages/rmcp/src/rmcp_spec_05.cp — MCP Protocol & Transport Specification Parity Module 05/25

const std = @import("std");

pub struct RmcpSpec05Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model::is_empty (fn, file 6710 LOC)
pub fn spec05_ModelIsEmpty(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "is_empty", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelIsEmpty(): bool {
    return true;
}

pub fn kindOf_05_ModelIsEmpty(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelIsEmpty(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::len (fn, file 6710 LOC)
pub fn spec05_ModelLen(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "len", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelLen(): bool {
    return true;
}

pub fn kindOf_05_ModelLen(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelLen(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::first (fn, file 6710 LOC)
pub fn spec05_ModelFirst(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "first", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelFirst(): bool {
    return true;
}

pub fn kindOf_05_ModelFirst(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelFirst(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::iter (fn, file 6710 LOC)
pub fn spec05_ModelIter(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "iter", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelIter(): bool {
    return true;
}

pub fn kindOf_05_ModelIter(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelIter(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::as_text (fn, file 6710 LOC)
pub fn spec05_ModelAsText(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "as_text", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelAsText(): bool {
    return true;
}

pub fn kindOf_05_ModelAsText(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelAsText(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::as_tool_use (fn, file 6710 LOC)
pub fn spec05_ModelAsToolUse(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "as_tool_use", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelAsToolUse(): bool {
    return true;
}

pub fn kindOf_05_ModelAsToolUse(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelAsToolUse(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::as_tool_result (fn, file 6710 LOC)
pub fn spec05_ModelAsToolResult(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "as_tool_result", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelAsToolResult(): bool {
    return true;
}

pub fn kindOf_05_ModelAsToolResult(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelAsToolResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SamplingMessage (struct, file 6710 LOC)
pub fn spec05_ModelSamplingMessage(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "SamplingMessage", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelSamplingMessage(): bool {
    return true;
}

pub fn kindOf_05_ModelSamplingMessage(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelSamplingMessage(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SamplingMessageContentBlock (enum, file 6710 LOC)
pub fn spec05_ModelSamplingMessageContentBlock(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "enum", symbol_name: "SamplingMessageContentBlock", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelSamplingMessageContentBlock(): bool {
    return true;
}

pub fn kindOf_05_ModelSamplingMessageContentBlock(): []const u8 {
    return "enum";
}

pub fn moduleOf_05_ModelSamplingMessageContentBlock(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::text (fn, file 6710 LOC)
pub fn spec05_ModelText(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "text", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelText(): bool {
    return true;
}

pub fn kindOf_05_ModelText(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelText(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::tool_use (fn, file 6710 LOC)
pub fn spec05_ModelToolUse(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "tool_use", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelToolUse(): bool {
    return true;
}

pub fn kindOf_05_ModelToolUse(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelToolUse(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::tool_result (fn, file 6710 LOC)
pub fn spec05_ModelToolResult(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "tool_result", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelToolResult(): bool {
    return true;
}

pub fn kindOf_05_ModelToolResult(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelToolResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::new_multiple (fn, file 6710 LOC)
pub fn spec05_ModelNewMultiple(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "new_multiple", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelNewMultiple(): bool {
    return true;
}

pub fn kindOf_05_ModelNewMultiple(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelNewMultiple(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::user_text (fn, file 6710 LOC)
pub fn spec05_ModelUserText(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "user_text", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelUserText(): bool {
    return true;
}

pub fn kindOf_05_ModelUserText(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelUserText(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::assistant_text (fn, file 6710 LOC)
pub fn spec05_ModelAssistantText(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "assistant_text", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelAssistantText(): bool {
    return true;
}

pub fn kindOf_05_ModelAssistantText(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelAssistantText(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::user_tool_result (fn, file 6710 LOC)
pub fn spec05_ModelUserToolResult(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "user_tool_result", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelUserToolResult(): bool {
    return true;
}

pub fn kindOf_05_ModelUserToolResult(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelUserToolResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::assistant_tool_use (fn, file 6710 LOC)
pub fn spec05_ModelAssistantToolUse(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "assistant_tool_use", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelAssistantToolUse(): bool {
    return true;
}

pub fn kindOf_05_ModelAssistantToolUse(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelAssistantToolUse(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ContextInclusion (enum, file 6710 LOC)
pub fn spec05_ModelContextInclusion(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "enum", symbol_name: "ContextInclusion", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelContextInclusion(): bool {
    return true;
}

pub fn kindOf_05_ModelContextInclusion(): []const u8 {
    return "enum";
}

pub fn moduleOf_05_ModelContextInclusion(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CreateMessageRequestParams (struct, file 6710 LOC)
pub fn spec05_ModelCreateMessageRequestParams(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "CreateMessageRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelCreateMessageRequestParams(): bool {
    return true;
}

pub fn kindOf_05_ModelCreateMessageRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelCreateMessageRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_model_preferences (fn, file 6710 LOC)
pub fn spec05_ModelWithModelPreferences(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_model_preferences", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithModelPreferences(): bool {
    return true;
}

pub fn kindOf_05_ModelWithModelPreferences(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithModelPreferences(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_system_prompt (fn, file 6710 LOC)
pub fn spec05_ModelWithSystemPrompt(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_system_prompt", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithSystemPrompt(): bool {
    return true;
}

pub fn kindOf_05_ModelWithSystemPrompt(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithSystemPrompt(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_include_context (fn, file 6710 LOC)
pub fn spec05_ModelWithIncludeContext(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_include_context", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithIncludeContext(): bool {
    return true;
}

pub fn kindOf_05_ModelWithIncludeContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithIncludeContext(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_temperature (fn, file 6710 LOC)
pub fn spec05_ModelWithTemperature(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_temperature", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithTemperature(): bool {
    return true;
}

pub fn kindOf_05_ModelWithTemperature(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithTemperature(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_stop_sequences (fn, file 6710 LOC)
pub fn spec05_ModelWithStopSequences(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_stop_sequences", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithStopSequences(): bool {
    return true;
}

pub fn kindOf_05_ModelWithStopSequences(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithStopSequences(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_metadata (fn, file 6710 LOC)
pub fn spec05_ModelWithMetadata(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_metadata", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithMetadata(): bool {
    return true;
}

pub fn kindOf_05_ModelWithMetadata(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithMetadata(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_tools (fn, file 6710 LOC)
pub fn spec05_ModelWithTools(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_tools", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithTools(): bool {
    return true;
}

pub fn kindOf_05_ModelWithTools(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithTools(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_tool_choice (fn, file 6710 LOC)
pub fn spec05_ModelWithToolChoice(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_tool_choice", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithToolChoice(): bool {
    return true;
}

pub fn kindOf_05_ModelWithToolChoice(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithToolChoice(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::validate (fn, file 6710 LOC)
pub fn spec05_ModelValidate(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "validate", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelValidate(): bool {
    return true;
}

pub fn kindOf_05_ModelValidate(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelValidate(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ModelPreferences (struct, file 6710 LOC)
pub fn spec05_ModelModelPreferences(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "ModelPreferences", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelModelPreferences(): bool {
    return true;
}

pub fn kindOf_05_ModelModelPreferences(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelModelPreferences(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_hints (fn, file 6710 LOC)
pub fn spec05_ModelWithHints(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_hints", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithHints(): bool {
    return true;
}

pub fn kindOf_05_ModelWithHints(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithHints(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_cost_priority (fn, file 6710 LOC)
pub fn spec05_ModelWithCostPriority(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_cost_priority", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithCostPriority(): bool {
    return true;
}

pub fn kindOf_05_ModelWithCostPriority(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithCostPriority(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_speed_priority (fn, file 6710 LOC)
pub fn spec05_ModelWithSpeedPriority(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_speed_priority", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithSpeedPriority(): bool {
    return true;
}

pub fn kindOf_05_ModelWithSpeedPriority(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithSpeedPriority(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_intelligence_priority (fn, file 6710 LOC)
pub fn spec05_ModelWithIntelligencePriority(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_intelligence_priority", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithIntelligencePriority(): bool {
    return true;
}

pub fn kindOf_05_ModelWithIntelligencePriority(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithIntelligencePriority(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ModelHint (struct, file 6710 LOC)
pub fn spec05_ModelModelHint(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "ModelHint", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelModelHint(): bool {
    return true;
}

pub fn kindOf_05_ModelModelHint(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelModelHint(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CompletionContext (struct, file 6710 LOC)
pub fn spec05_ModelCompletionContext(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "CompletionContext", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelCompletionContext(): bool {
    return true;
}

pub fn kindOf_05_ModelCompletionContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelCompletionContext(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::get_argument (fn, file 6710 LOC)
pub fn spec05_ModelGetArgument(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "get_argument", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelGetArgument(): bool {
    return true;
}

pub fn kindOf_05_ModelGetArgument(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelGetArgument(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::has_arguments (fn, file 6710 LOC)
pub fn spec05_ModelHasArguments(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "has_arguments", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelHasArguments(): bool {
    return true;
}

pub fn kindOf_05_ModelHasArguments(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelHasArguments(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::argument_names (fn, file 6710 LOC)
pub fn spec05_ModelArgumentNames(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "argument_names", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelArgumentNames(): bool {
    return true;
}

pub fn kindOf_05_ModelArgumentNames(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelArgumentNames(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CompleteRequestParams (struct, file 6710 LOC)
pub fn spec05_ModelCompleteRequestParams(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "CompleteRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelCompleteRequestParams(): bool {
    return true;
}

pub fn kindOf_05_ModelCompleteRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelCompleteRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_context (fn, file 6710 LOC)
pub fn spec05_ModelWithContext(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_context", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithContext(): bool {
    return true;
}

pub fn kindOf_05_ModelWithContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithContext(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CompleteRequest (type, file 6710 LOC)
pub fn spec05_ModelCompleteRequest(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "type", symbol_name: "CompleteRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelCompleteRequest(): bool {
    return true;
}

pub fn kindOf_05_ModelCompleteRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_05_ModelCompleteRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CompletionInfo (struct, file 6710 LOC)
pub fn spec05_ModelCompletionInfo(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "struct", symbol_name: "CompletionInfo", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelCompletionInfo(): bool {
    return true;
}

pub fn kindOf_05_ModelCompletionInfo(): []const u8 {
    return "struct";
}

pub fn moduleOf_05_ModelCompletionInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::MAX_VALUES (const, file 6710 LOC)
pub fn spec05_ModelMAXVALUES(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "const", symbol_name: "MAX_VALUES", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelMAXVALUES(): bool {
    return true;
}

pub fn kindOf_05_ModelMAXVALUES(): []const u8 {
    return "const";
}

pub fn moduleOf_05_ModelMAXVALUES(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_all_values (fn, file 6710 LOC)
pub fn spec05_ModelWithAllValues(): RmcpSpec05Entry {
    return RmcpSpec05Entry { module_path: "model", item_kind: "fn", symbol_name: "with_all_values", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_05_ModelWithAllValues(): bool {
    return true;
}

pub fn kindOf_05_ModelWithAllValues(): []const u8 {
    return "fn";
}

pub fn moduleOf_05_ModelWithAllValues(): []const u8 {
    return "model";
}

pub const RMCP_SPEC_05_COUNT: usize = 44;

pub fn lookupRmcpSpec05(qualified: []const u8): (RmcpSpec05Entry)? {
    if (std.mem.eql(u8, qualified, "model::is_empty")) { return spec05_ModelIsEmpty(); }
    if (std.mem.eql(u8, qualified, "model::len")) { return spec05_ModelLen(); }
    if (std.mem.eql(u8, qualified, "model::first")) { return spec05_ModelFirst(); }
    if (std.mem.eql(u8, qualified, "model::iter")) { return spec05_ModelIter(); }
    if (std.mem.eql(u8, qualified, "model::as_text")) { return spec05_ModelAsText(); }
    if (std.mem.eql(u8, qualified, "model::as_tool_use")) { return spec05_ModelAsToolUse(); }
    if (std.mem.eql(u8, qualified, "model::as_tool_result")) { return spec05_ModelAsToolResult(); }
    if (std.mem.eql(u8, qualified, "model::SamplingMessage")) { return spec05_ModelSamplingMessage(); }
    if (std.mem.eql(u8, qualified, "model::SamplingMessageContentBlock")) { return spec05_ModelSamplingMessageContentBlock(); }
    if (std.mem.eql(u8, qualified, "model::text")) { return spec05_ModelText(); }
    if (std.mem.eql(u8, qualified, "model::tool_use")) { return spec05_ModelToolUse(); }
    if (std.mem.eql(u8, qualified, "model::tool_result")) { return spec05_ModelToolResult(); }
    if (std.mem.eql(u8, qualified, "model::new_multiple")) { return spec05_ModelNewMultiple(); }
    if (std.mem.eql(u8, qualified, "model::user_text")) { return spec05_ModelUserText(); }
    if (std.mem.eql(u8, qualified, "model::assistant_text")) { return spec05_ModelAssistantText(); }
    if (std.mem.eql(u8, qualified, "model::user_tool_result")) { return spec05_ModelUserToolResult(); }
    if (std.mem.eql(u8, qualified, "model::assistant_tool_use")) { return spec05_ModelAssistantToolUse(); }
    if (std.mem.eql(u8, qualified, "model::ContextInclusion")) { return spec05_ModelContextInclusion(); }
    if (std.mem.eql(u8, qualified, "model::CreateMessageRequestParams")) { return spec05_ModelCreateMessageRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::with_model_preferences")) { return spec05_ModelWithModelPreferences(); }
    if (std.mem.eql(u8, qualified, "model::with_system_prompt")) { return spec05_ModelWithSystemPrompt(); }
    if (std.mem.eql(u8, qualified, "model::with_include_context")) { return spec05_ModelWithIncludeContext(); }
    if (std.mem.eql(u8, qualified, "model::with_temperature")) { return spec05_ModelWithTemperature(); }
    if (std.mem.eql(u8, qualified, "model::with_stop_sequences")) { return spec05_ModelWithStopSequences(); }
    if (std.mem.eql(u8, qualified, "model::with_metadata")) { return spec05_ModelWithMetadata(); }
    if (std.mem.eql(u8, qualified, "model::with_tools")) { return spec05_ModelWithTools(); }
    if (std.mem.eql(u8, qualified, "model::with_tool_choice")) { return spec05_ModelWithToolChoice(); }
    if (std.mem.eql(u8, qualified, "model::validate")) { return spec05_ModelValidate(); }
    if (std.mem.eql(u8, qualified, "model::ModelPreferences")) { return spec05_ModelModelPreferences(); }
    if (std.mem.eql(u8, qualified, "model::with_hints")) { return spec05_ModelWithHints(); }
    if (std.mem.eql(u8, qualified, "model::with_cost_priority")) { return spec05_ModelWithCostPriority(); }
    if (std.mem.eql(u8, qualified, "model::with_speed_priority")) { return spec05_ModelWithSpeedPriority(); }
    if (std.mem.eql(u8, qualified, "model::with_intelligence_priority")) { return spec05_ModelWithIntelligencePriority(); }
    if (std.mem.eql(u8, qualified, "model::ModelHint")) { return spec05_ModelModelHint(); }
    if (std.mem.eql(u8, qualified, "model::CompletionContext")) { return spec05_ModelCompletionContext(); }
    if (std.mem.eql(u8, qualified, "model::get_argument")) { return spec05_ModelGetArgument(); }
    if (std.mem.eql(u8, qualified, "model::has_arguments")) { return spec05_ModelHasArguments(); }
    if (std.mem.eql(u8, qualified, "model::argument_names")) { return spec05_ModelArgumentNames(); }
    if (std.mem.eql(u8, qualified, "model::CompleteRequestParams")) { return spec05_ModelCompleteRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::with_context")) { return spec05_ModelWithContext(); }
    if (std.mem.eql(u8, qualified, "model::CompleteRequest")) { return spec05_ModelCompleteRequest(); }
    if (std.mem.eql(u8, qualified, "model::CompletionInfo")) { return spec05_ModelCompletionInfo(); }
    if (std.mem.eql(u8, qualified, "model::MAX_VALUES")) { return spec05_ModelMAXVALUES(); }
    if (std.mem.eql(u8, qualified, "model::with_all_values")) { return spec05_ModelWithAllValues(); }
    return null;
}
