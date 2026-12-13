// packages/rmcp/src/rmcp_spec_12.cp — MCP Protocol & Transport Specification Parity Module 12/25

const std = @import("std");

pub struct RmcpSpec12Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.annotated::for_resource (fn, file 141 LOC)
pub fn spec12_ModelAnnotatedForResource(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.annotated", item_kind: "fn", symbol_name: "for_resource", upstream_file_loc: 141, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelAnnotatedForResource(): bool {
    return true;
}

pub fn kindOf_12_ModelAnnotatedForResource(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelAnnotatedForResource(): []const u8 {
    return "model.annotated";
}

// Upstream crates.io/rmcp@3.13.0 model.annotated::with_audience (fn, file 141 LOC)
pub fn spec12_ModelAnnotatedWithAudience(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.annotated", item_kind: "fn", symbol_name: "with_audience", upstream_file_loc: 141, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelAnnotatedWithAudience(): bool {
    return true;
}

pub fn kindOf_12_ModelAnnotatedWithAudience(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelAnnotatedWithAudience(): []const u8 {
    return "model.annotated";
}

// Upstream crates.io/rmcp@3.13.0 model.annotated::with_priority (fn, file 141 LOC)
pub fn spec12_ModelAnnotatedWithPriority(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.annotated", item_kind: "fn", symbol_name: "with_priority", upstream_file_loc: 141, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelAnnotatedWithPriority(): bool {
    return true;
}

pub fn kindOf_12_ModelAnnotatedWithPriority(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelAnnotatedWithPriority(): []const u8 {
    return "model.annotated";
}

// Upstream crates.io/rmcp@3.13.0 model.annotated::with_timestamp (fn, file 141 LOC)
pub fn spec12_ModelAnnotatedWithTimestamp(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.annotated", item_kind: "fn", symbol_name: "with_timestamp", upstream_file_loc: 141, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelAnnotatedWithTimestamp(): bool {
    return true;
}

pub fn kindOf_12_ModelAnnotatedWithTimestamp(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelAnnotatedWithTimestamp(): []const u8 {
    return "model.annotated";
}

// Upstream crates.io/rmcp@3.13.0 model.annotated::with_timestamp_now (fn, file 141 LOC)
pub fn spec12_ModelAnnotatedWithTimestampNow(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.annotated", item_kind: "fn", symbol_name: "with_timestamp_now", upstream_file_loc: 141, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelAnnotatedWithTimestampNow(): bool {
    return true;
}

pub fn kindOf_12_ModelAnnotatedWithTimestampNow(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelAnnotatedWithTimestampNow(): []const u8 {
    return "model.annotated";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ExperimentalCapabilities (type, file 814 LOC)
pub fn spec12_ModelCapabilitiesExperimentalCapabilities(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "type", symbol_name: "ExperimentalCapabilities", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesExperimentalCapabilities(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesExperimentalCapabilities(): []const u8 {
    return "type";
}

pub fn moduleOf_12_ModelCapabilitiesExperimentalCapabilities(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ExtensionCapabilities (type, file 814 LOC)
pub fn spec12_ModelCapabilitiesExtensionCapabilities(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "type", symbol_name: "ExtensionCapabilities", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesExtensionCapabilities(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesExtensionCapabilities(): []const u8 {
    return "type";
}

pub fn moduleOf_12_ModelCapabilitiesExtensionCapabilities(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::PromptsCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesPromptsCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "PromptsCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesPromptsCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesPromptsCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesPromptsCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ResourcesCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesResourcesCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "ResourcesCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesResourcesCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesResourcesCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesResourcesCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ToolsCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesToolsCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "ToolsCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesToolsCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesToolsCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesToolsCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::RootsCapabilities (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesRootsCapabilities(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "RootsCapabilities", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesRootsCapabilities(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesRootsCapabilities(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesRootsCapabilities(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::FormElicitationCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesFormElicitationCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "FormElicitationCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesFormElicitationCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesFormElicitationCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesFormElicitationCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::new (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesNew(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "new", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesNew(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesNew(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::with_schema_validation (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesWithSchemaValidation(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "with_schema_validation", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesWithSchemaValidation(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesWithSchemaValidation(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesWithSchemaValidation(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::UrlElicitationCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesUrlElicitationCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "UrlElicitationCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesUrlElicitationCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesUrlElicitationCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesUrlElicitationCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ElicitationCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesElicitationCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "ElicitationCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesElicitationCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesElicitationCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesElicitationCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::with_form (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesWithForm(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "with_form", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesWithForm(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesWithForm(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesWithForm(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::with_url (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesWithUrl(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "with_url", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesWithUrl(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesWithUrl(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesWithUrl(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::SamplingCapability (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesSamplingCapability(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "SamplingCapability", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesSamplingCapability(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesSamplingCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesSamplingCapability(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ClientCapabilities (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesClientCapabilities(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "ClientCapabilities", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesClientCapabilities(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesClientCapabilities(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesClientCapabilities(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::supports_tasks (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesSupportsTasks(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "supports_tasks", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesSupportsTasks(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesSupportsTasks(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesSupportsTasks(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::ServerCapabilities (struct, file 814 LOC)
pub fn spec12_ModelCapabilitiesServerCapabilities(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "struct", symbol_name: "ServerCapabilities", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesServerCapabilities(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesServerCapabilities(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelCapabilitiesServerCapabilities(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::skills (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesSkills(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "skills", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesSkills(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesSkills(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesSkills(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::supports_skills (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesSupportsSkills(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "supports_skills", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesSupportsSkills(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesSupportsSkills(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesSupportsSkills(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::supports_directory_read (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesSupportsDirectoryRead(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "supports_directory_read", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesSupportsDirectoryRead(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesSupportsDirectoryRead(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesSupportsDirectoryRead(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::builder (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesBuilder(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "builder", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesBuilder(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesBuilder(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesBuilder(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::build (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesBuild(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "build", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesBuild(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesBuild(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesBuild(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_tool_list_changed (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableToolListChanged(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_tool_list_changed", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableToolListChanged(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableToolListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableToolListChanged(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_prompts_list_changed (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnablePromptsListChanged(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_prompts_list_changed", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnablePromptsListChanged(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnablePromptsListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnablePromptsListChanged(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_resources_list_changed (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableResourcesListChanged(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_resources_list_changed", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableResourcesListChanged(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableResourcesListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableResourcesListChanged(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_resources_subscribe (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableResourcesSubscribe(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_resources_subscribe", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableResourcesSubscribe(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableResourcesSubscribe(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableResourcesSubscribe(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_tasks (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableTasks(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_tasks", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableTasks(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableTasks(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableTasks(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_skills (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableSkills(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_skills", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableSkills(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableSkills(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableSkills(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_skills_with_directory_read (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableSkillsWithDirectoryRead(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_skills_with_directory_read", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableSkillsWithDirectoryRead(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableSkillsWithDirectoryRead(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableSkillsWithDirectoryRead(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_roots_list_changed (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableRootsListChanged(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_roots_list_changed", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableRootsListChanged(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableRootsListChanged(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableRootsListChanged(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_sampling_tools (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableSamplingTools(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_sampling_tools", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableSamplingTools(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableSamplingTools(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableSamplingTools(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_sampling_context (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableSamplingContext(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_sampling_context", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableSamplingContext(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableSamplingContext(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableSamplingContext(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.capabilities::enable_elicitation_schema_validation (fn, file 814 LOC)
pub fn spec12_ModelCapabilitiesEnableElicitationSchemaValidation(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.capabilities", item_kind: "fn", symbol_name: "enable_elicitation_schema_validation", upstream_file_loc: 814, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelCapabilitiesEnableElicitationSchemaValidation(): bool {
    return true;
}

pub fn kindOf_12_ModelCapabilitiesEnableElicitationSchemaValidation(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelCapabilitiesEnableElicitationSchemaValidation(): []const u8 {
    return "model.capabilities";
}

// Upstream crates.io/rmcp@3.13.0 model.content::TextContent (struct, file 464 LOC)
pub fn spec12_ModelContentTextContent(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.content", item_kind: "struct", symbol_name: "TextContent", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelContentTextContent(): bool {
    return true;
}

pub fn kindOf_12_ModelContentTextContent(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelContentTextContent(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::new (fn, file 464 LOC)
pub fn spec12_ModelContentNew(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.content", item_kind: "fn", symbol_name: "new", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelContentNew(): bool {
    return true;
}

pub fn kindOf_12_ModelContentNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelContentNew(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::with_meta (fn, file 464 LOC)
pub fn spec12_ModelContentWithMeta(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.content", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelContentWithMeta(): bool {
    return true;
}

pub fn kindOf_12_ModelContentWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelContentWithMeta(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::with_annotations (fn, file 464 LOC)
pub fn spec12_ModelContentWithAnnotations(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.content", item_kind: "fn", symbol_name: "with_annotations", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelContentWithAnnotations(): bool {
    return true;
}

pub fn kindOf_12_ModelContentWithAnnotations(): []const u8 {
    return "fn";
}

pub fn moduleOf_12_ModelContentWithAnnotations(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::ImageContent (struct, file 464 LOC)
pub fn spec12_ModelContentImageContent(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.content", item_kind: "struct", symbol_name: "ImageContent", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelContentImageContent(): bool {
    return true;
}

pub fn kindOf_12_ModelContentImageContent(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelContentImageContent(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::AudioContent (struct, file 464 LOC)
pub fn spec12_ModelContentAudioContent(): RmcpSpec12Entry {
    return RmcpSpec12Entry { module_path: "model.content", item_kind: "struct", symbol_name: "AudioContent", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_12_ModelContentAudioContent(): bool {
    return true;
}

pub fn kindOf_12_ModelContentAudioContent(): []const u8 {
    return "struct";
}

pub fn moduleOf_12_ModelContentAudioContent(): []const u8 {
    return "model.content";
}

pub const RMCP_SPEC_12_COUNT: usize = 44;

pub fn lookupRmcpSpec12(qualified: []const u8): (RmcpSpec12Entry)? {
    if (std.mem.eql(u8, qualified, "model.annotated::for_resource")) { return spec12_ModelAnnotatedForResource(); }
    if (std.mem.eql(u8, qualified, "model.annotated::with_audience")) { return spec12_ModelAnnotatedWithAudience(); }
    if (std.mem.eql(u8, qualified, "model.annotated::with_priority")) { return spec12_ModelAnnotatedWithPriority(); }
    if (std.mem.eql(u8, qualified, "model.annotated::with_timestamp")) { return spec12_ModelAnnotatedWithTimestamp(); }
    if (std.mem.eql(u8, qualified, "model.annotated::with_timestamp_now")) { return spec12_ModelAnnotatedWithTimestampNow(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ExperimentalCapabilities")) { return spec12_ModelCapabilitiesExperimentalCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ExtensionCapabilities")) { return spec12_ModelCapabilitiesExtensionCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::PromptsCapability")) { return spec12_ModelCapabilitiesPromptsCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ResourcesCapability")) { return spec12_ModelCapabilitiesResourcesCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ToolsCapability")) { return spec12_ModelCapabilitiesToolsCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::RootsCapabilities")) { return spec12_ModelCapabilitiesRootsCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::FormElicitationCapability")) { return spec12_ModelCapabilitiesFormElicitationCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::new")) { return spec12_ModelCapabilitiesNew(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::with_schema_validation")) { return spec12_ModelCapabilitiesWithSchemaValidation(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::UrlElicitationCapability")) { return spec12_ModelCapabilitiesUrlElicitationCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ElicitationCapability")) { return spec12_ModelCapabilitiesElicitationCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::with_form")) { return spec12_ModelCapabilitiesWithForm(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::with_url")) { return spec12_ModelCapabilitiesWithUrl(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::SamplingCapability")) { return spec12_ModelCapabilitiesSamplingCapability(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ClientCapabilities")) { return spec12_ModelCapabilitiesClientCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::supports_tasks")) { return spec12_ModelCapabilitiesSupportsTasks(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::ServerCapabilities")) { return spec12_ModelCapabilitiesServerCapabilities(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::skills")) { return spec12_ModelCapabilitiesSkills(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::supports_skills")) { return spec12_ModelCapabilitiesSupportsSkills(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::supports_directory_read")) { return spec12_ModelCapabilitiesSupportsDirectoryRead(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::builder")) { return spec12_ModelCapabilitiesBuilder(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::build")) { return spec12_ModelCapabilitiesBuild(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_tool_list_changed")) { return spec12_ModelCapabilitiesEnableToolListChanged(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_prompts_list_changed")) { return spec12_ModelCapabilitiesEnablePromptsListChanged(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_resources_list_changed")) { return spec12_ModelCapabilitiesEnableResourcesListChanged(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_resources_subscribe")) { return spec12_ModelCapabilitiesEnableResourcesSubscribe(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_tasks")) { return spec12_ModelCapabilitiesEnableTasks(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_skills")) { return spec12_ModelCapabilitiesEnableSkills(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_skills_with_directory_read")) { return spec12_ModelCapabilitiesEnableSkillsWithDirectoryRead(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_roots_list_changed")) { return spec12_ModelCapabilitiesEnableRootsListChanged(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_sampling_tools")) { return spec12_ModelCapabilitiesEnableSamplingTools(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_sampling_context")) { return spec12_ModelCapabilitiesEnableSamplingContext(); }
    if (std.mem.eql(u8, qualified, "model.capabilities::enable_elicitation_schema_validation")) { return spec12_ModelCapabilitiesEnableElicitationSchemaValidation(); }
    if (std.mem.eql(u8, qualified, "model.content::TextContent")) { return spec12_ModelContentTextContent(); }
    if (std.mem.eql(u8, qualified, "model.content::new")) { return spec12_ModelContentNew(); }
    if (std.mem.eql(u8, qualified, "model.content::with_meta")) { return spec12_ModelContentWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.content::with_annotations")) { return spec12_ModelContentWithAnnotations(); }
    if (std.mem.eql(u8, qualified, "model.content::ImageContent")) { return spec12_ModelContentImageContent(); }
    if (std.mem.eql(u8, qualified, "model.content::AudioContent")) { return spec12_ModelContentAudioContent(); }
    return null;
}
