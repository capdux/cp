// packages/rmcp/src/rmcp_spec_10.cp — MCP Protocol & Transport Specification Parity Module 10/25

const std = @import("std");

pub struct RmcpSpec10Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router::with_prompt (fn, file 308 LOC)
pub fn spec10_HandlerServerRouterWithPrompt(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router", item_kind: "fn", symbol_name: "with_prompt", upstream_file_loc: 308, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterWithPrompt(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterWithPrompt(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterWithPrompt(): []const u8 {
    return "handler.server.router";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router::with_prompts (fn, file 308 LOC)
pub fn spec10_HandlerServerRouterWithPrompts(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router", item_kind: "fn", symbol_name: "with_prompts", upstream_file_loc: 308, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterWithPrompts(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterWithPrompts(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterWithPrompts(): []const u8 {
    return "handler.server.router";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::SKILL_FILE_LIMIT (const, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogSKILLFILELIMIT(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "const", symbol_name: "SKILL_FILE_LIMIT", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogSKILLFILELIMIT(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogSKILLFILELIMIT(): []const u8 {
    return "const";
}

pub fn moduleOf_10_HandlerServerSkillCatalogSKILLFILELIMIT(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::SKILL_BYTE_LIMIT (const, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogSKILLBYTELIMIT(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "const", symbol_name: "SKILL_BYTE_LIMIT", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogSKILLBYTELIMIT(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogSKILLBYTELIMIT(): []const u8 {
    return "const";
}

pub fn moduleOf_10_HandlerServerSkillCatalogSKILLBYTELIMIT(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::SkillCatalog (struct, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogSkillCatalog(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "struct", symbol_name: "SkillCatalog", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogSkillCatalog(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogSkillCatalog(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerSkillCatalogSkillCatalog(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::SkillCatalogError (enum, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogSkillCatalogError(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "enum", symbol_name: "SkillCatalogError", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogSkillCatalogError(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogSkillCatalogError(): []const u8 {
    return "enum";
}

pub fn moduleOf_10_HandlerServerSkillCatalogSkillCatalogError(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::from_dir (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogFromDir(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "from_dir", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogFromDir(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogFromDir(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogFromDir(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::reload (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogReload(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "reload", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogReload(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogReload(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogReload(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::skills (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogSkills(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "skills", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogSkills(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogSkills(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogSkills(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::list_skills (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogListSkills(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "list_skills", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogListSkills(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogListSkills(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogListSkills(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::get_skill (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogGetSkill(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "get_skill", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogGetSkill(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogGetSkill(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogGetSkill(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::resources (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogResources(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "resources", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogResources(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogResources(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogResources(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::read_resource (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogReadResource(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "read_resource", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogReadResource(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogReadResource(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogReadResource(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.skill_catalog::read_resource_directory (fn, file 984 LOC)
pub fn spec10_HandlerServerSkillCatalogReadResourceDirectory(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.skill_catalog", item_kind: "fn", symbol_name: "read_resource_directory", upstream_file_loc: 984, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerSkillCatalogReadResourceDirectory(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerSkillCatalogReadResourceDirectory(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerSkillCatalogReadResourceDirectory(): []const u8 {
    return "handler.server.skill_catalog";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::parse_json_object (fn, file 405 LOC)
pub fn spec10_HandlerServerToolParseJsonObject(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "fn", symbol_name: "parse_json_object", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolParseJsonObject(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolParseJsonObject(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerToolParseJsonObject(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::ToolCallContext (struct, file 405 LOC)
pub fn spec10_HandlerServerToolToolCallContext(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "ToolCallContext", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolToolCallContext(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolToolCallContext(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolToolCallContext(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::new (fn, file 405 LOC)
pub fn spec10_HandlerServerToolNew(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "fn", symbol_name: "new", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolNew(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerToolNew(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::name (fn, file 405 LOC)
pub fn spec10_HandlerServerToolName(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "fn", symbol_name: "name", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolName(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolName(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerToolName(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::request_context (fn, file 405 LOC)
pub fn spec10_HandlerServerToolRequestContext(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "fn", symbol_name: "request_context", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolRequestContext(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolRequestContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerToolRequestContext(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::IntoCallToolResult (trait, file 405 LOC)
pub fn spec10_HandlerServerToolIntoCallToolResult(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "trait", symbol_name: "IntoCallToolResult", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolIntoCallToolResult(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolIntoCallToolResult(): []const u8 {
    return "trait";
}

pub fn moduleOf_10_HandlerServerToolIntoCallToolResult(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::IntoCallToolResultFut (enum, file 405 LOC)
pub fn spec10_HandlerServerToolIntoCallToolResultFut(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "enum", symbol_name: "IntoCallToolResultFut", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolIntoCallToolResultFut(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolIntoCallToolResultFut(): []const u8 {
    return "enum";
}

pub fn moduleOf_10_HandlerServerToolIntoCallToolResultFut(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::CallToolHandler (trait, file 405 LOC)
pub fn spec10_HandlerServerToolCallToolHandler(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "trait", symbol_name: "CallToolHandler", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolCallToolHandler(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolCallToolHandler(): []const u8 {
    return "trait";
}

pub fn moduleOf_10_HandlerServerToolCallToolHandler(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::DynCallToolHandler (type, file 405 LOC)
pub fn spec10_HandlerServerToolDynCallToolHandler(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "type", symbol_name: "DynCallToolHandler", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolDynCallToolHandler(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolDynCallToolHandler(): []const u8 {
    return "type";
}

pub fn moduleOf_10_HandlerServerToolDynCallToolHandler(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::ToolName (struct, file 405 LOC)
pub fn spec10_HandlerServerToolToolName(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "ToolName", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolToolName(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolToolName(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolToolName(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::RequestState (struct, file 405 LOC)
pub fn spec10_HandlerServerToolRequestState(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "RequestState", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolRequestState(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolRequestState(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolRequestState(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::InputResponses (struct, file 405 LOC)
pub fn spec10_HandlerServerToolInputResponses(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "InputResponses", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolInputResponses(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolInputResponses(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolInputResponses(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::invoke (fn, file 405 LOC)
pub fn spec10_HandlerServerToolInvoke(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "fn", symbol_name: "invoke", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolInvoke(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolInvoke(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerToolInvoke(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::AsyncAdapter (struct, file 405 LOC)
pub fn spec10_HandlerServerToolAsyncAdapter(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "AsyncAdapter", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolAsyncAdapter(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolAsyncAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolAsyncAdapter(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::SyncAdapter (struct, file 405 LOC)
pub fn spec10_HandlerServerToolSyncAdapter(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "SyncAdapter", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolSyncAdapter(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolSyncAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolSyncAdapter(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::AsyncMethodAdapter (struct, file 405 LOC)
pub fn spec10_HandlerServerToolAsyncMethodAdapter(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "AsyncMethodAdapter", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolAsyncMethodAdapter(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolAsyncMethodAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolAsyncMethodAdapter(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool::SyncMethodAdapter (struct, file 405 LOC)
pub fn spec10_HandlerServerToolSyncMethodAdapter(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool", item_kind: "struct", symbol_name: "SyncMethodAdapter", upstream_file_loc: 405, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolSyncMethodAdapter(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolSyncMethodAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerToolSyncMethodAdapter(): []const u8 {
    return "handler.server.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.tool_name_validation::validate_and_warn_tool_name (fn, file 261 LOC)
pub fn spec10_HandlerServerToolNameValidationValidateAndWarnToolName(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.tool_name_validation", item_kind: "fn", symbol_name: "validate_and_warn_tool_name", upstream_file_loc: 261, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerToolNameValidationValidateAndWarnToolName(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerToolNameValidationValidateAndWarnToolName(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerToolNameValidationValidateAndWarnToolName(): []const u8 {
    return "handler.server.tool_name_validation";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::PromptRoute (struct, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptPromptRoute(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "struct", symbol_name: "PromptRoute", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptPromptRoute(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptPromptRoute(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerRouterPromptPromptRoute(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::new (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptNew(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "new", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptNew(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptNew(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::new_dyn (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptNewDyn(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "new_dyn", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptNewDyn(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptNewDyn(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptNewDyn(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::name (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptName(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "name", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptName(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptName(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptName(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::IntoPromptRoute (trait, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptIntoPromptRoute(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "trait", symbol_name: "IntoPromptRoute", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptIntoPromptRoute(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptIntoPromptRoute(): []const u8 {
    return "trait";
}

pub fn moduleOf_10_HandlerServerRouterPromptIntoPromptRoute(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::PromptAttrGenerateFunctionAdapter (struct, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptPromptAttrGenerateFunctionAdapter(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "struct", symbol_name: "PromptAttrGenerateFunctionAdapter", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptPromptAttrGenerateFunctionAdapter(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptPromptAttrGenerateFunctionAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerRouterPromptPromptAttrGenerateFunctionAdapter(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::PromptRouter (struct, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptPromptRouter(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "struct", symbol_name: "PromptRouter", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptPromptRouter(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptPromptRouter(): []const u8 {
    return "struct";
}

pub fn moduleOf_10_HandlerServerRouterPromptPromptRouter(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::with_route (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptWithRoute(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "with_route", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptWithRoute(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptWithRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptWithRoute(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::add_route (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptAddRoute(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "add_route", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptAddRoute(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptAddRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptAddRoute(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::merge (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptMerge(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "merge", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptMerge(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptMerge(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptMerge(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::remove_route (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptRemoveRoute(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "remove_route", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptRemoveRoute(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptRemoveRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptRemoveRoute(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::has_route (fn, file 217 LOC)
pub fn spec10_HandlerServerRouterPromptHasRoute(): RmcpSpec10Entry {
    return RmcpSpec10Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "has_route", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_10_HandlerServerRouterPromptHasRoute(): bool {
    return true;
}

pub fn kindOf_10_HandlerServerRouterPromptHasRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_10_HandlerServerRouterPromptHasRoute(): []const u8 {
    return "handler.server.router.prompt";
}

pub const RMCP_SPEC_10_COUNT: usize = 44;

pub fn lookupRmcpSpec10(qualified: []const u8): (RmcpSpec10Entry)? {
    if (std.mem.eql(u8, qualified, "handler.server.router::with_prompt")) { return spec10_HandlerServerRouterWithPrompt(); }
    if (std.mem.eql(u8, qualified, "handler.server.router::with_prompts")) { return spec10_HandlerServerRouterWithPrompts(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::SKILL_FILE_LIMIT")) { return spec10_HandlerServerSkillCatalogSKILLFILELIMIT(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::SKILL_BYTE_LIMIT")) { return spec10_HandlerServerSkillCatalogSKILLBYTELIMIT(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::SkillCatalog")) { return spec10_HandlerServerSkillCatalogSkillCatalog(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::SkillCatalogError")) { return spec10_HandlerServerSkillCatalogSkillCatalogError(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::from_dir")) { return spec10_HandlerServerSkillCatalogFromDir(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::reload")) { return spec10_HandlerServerSkillCatalogReload(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::skills")) { return spec10_HandlerServerSkillCatalogSkills(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::list_skills")) { return spec10_HandlerServerSkillCatalogListSkills(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::get_skill")) { return spec10_HandlerServerSkillCatalogGetSkill(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::resources")) { return spec10_HandlerServerSkillCatalogResources(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::read_resource")) { return spec10_HandlerServerSkillCatalogReadResource(); }
    if (std.mem.eql(u8, qualified, "handler.server.skill_catalog::read_resource_directory")) { return spec10_HandlerServerSkillCatalogReadResourceDirectory(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::parse_json_object")) { return spec10_HandlerServerToolParseJsonObject(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::ToolCallContext")) { return spec10_HandlerServerToolToolCallContext(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::new")) { return spec10_HandlerServerToolNew(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::name")) { return spec10_HandlerServerToolName(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::request_context")) { return spec10_HandlerServerToolRequestContext(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::IntoCallToolResult")) { return spec10_HandlerServerToolIntoCallToolResult(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::IntoCallToolResultFut")) { return spec10_HandlerServerToolIntoCallToolResultFut(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::CallToolHandler")) { return spec10_HandlerServerToolCallToolHandler(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::DynCallToolHandler")) { return spec10_HandlerServerToolDynCallToolHandler(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::ToolName")) { return spec10_HandlerServerToolToolName(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::RequestState")) { return spec10_HandlerServerToolRequestState(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::InputResponses")) { return spec10_HandlerServerToolInputResponses(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::invoke")) { return spec10_HandlerServerToolInvoke(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::AsyncAdapter")) { return spec10_HandlerServerToolAsyncAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::SyncAdapter")) { return spec10_HandlerServerToolSyncAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::AsyncMethodAdapter")) { return spec10_HandlerServerToolAsyncMethodAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool::SyncMethodAdapter")) { return spec10_HandlerServerToolSyncMethodAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.tool_name_validation::validate_and_warn_tool_name")) { return spec10_HandlerServerToolNameValidationValidateAndWarnToolName(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::PromptRoute")) { return spec10_HandlerServerRouterPromptPromptRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::new")) { return spec10_HandlerServerRouterPromptNew(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::new_dyn")) { return spec10_HandlerServerRouterPromptNewDyn(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::name")) { return spec10_HandlerServerRouterPromptName(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::IntoPromptRoute")) { return spec10_HandlerServerRouterPromptIntoPromptRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::PromptAttrGenerateFunctionAdapter")) { return spec10_HandlerServerRouterPromptPromptAttrGenerateFunctionAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::PromptRouter")) { return spec10_HandlerServerRouterPromptPromptRouter(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::with_route")) { return spec10_HandlerServerRouterPromptWithRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::add_route")) { return spec10_HandlerServerRouterPromptAddRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::merge")) { return spec10_HandlerServerRouterPromptMerge(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::remove_route")) { return spec10_HandlerServerRouterPromptRemoveRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::has_route")) { return spec10_HandlerServerRouterPromptHasRoute(); }
    return null;
}
