// packages/rmcp/src/rmcp_spec_18.cp — MCP Protocol & Transport Specification Parity Module 18/25

const std = @import("std");

pub struct RmcpSpec18Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.skill::verify (fn, file 1095 LOC)
pub fn spec18_ModelSkillVerify(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "verify", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillVerify(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillVerify(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillVerify(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::sha256_digest (fn, file 1095 LOC)
pub fn spec18_ModelSkillSha256Digest(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "sha256_digest", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSha256Digest(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSha256Digest(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillSha256Digest(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SkillIntegrityError (enum, file 1095 LOC)
pub fn spec18_ModelSkillSkillIntegrityError(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "enum", symbol_name: "SkillIntegrityError", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSkillIntegrityError(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSkillIntegrityError(): []const u8 {
    return "enum";
}

pub fn moduleOf_18_ModelSkillSkillIntegrityError(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SkillFrontmatter (struct, file 1095 LOC)
pub fn spec18_ModelSkillSkillFrontmatter(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "struct", symbol_name: "SkillFrontmatter", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSkillFrontmatter(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSkillFrontmatter(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelSkillSkillFrontmatter(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::with_field (fn, file 1095 LOC)
pub fn spec18_ModelSkillWithField(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "with_field", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillWithField(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillWithField(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillWithField(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SkillResources (enum, file 1095 LOC)
pub fn spec18_ModelSkillSkillResources(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "enum", symbol_name: "SkillResources", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSkillResources(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSkillResources(): []const u8 {
    return "enum";
}

pub fn moduleOf_18_ModelSkillSkillResources(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::Skill (struct, file 1095 LOC)
pub fn spec18_ModelSkillSkill(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "struct", symbol_name: "Skill", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSkill(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSkill(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelSkillSkill(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::with_meta (fn, file 1095 LOC)
pub fn spec18_ModelSkillWithMeta(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillWithMeta(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillWithMeta(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::name (fn, file 1095 LOC)
pub fn spec18_ModelSkillName(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "name", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillName(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillName(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillName(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::validate (fn, file 1095 LOC)
pub fn spec18_ModelSkillValidate(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "validate", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillValidate(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillValidate(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillValidate(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SKILL_MD (const, file 1095 LOC)
pub fn spec18_ModelSkillSKILLMD(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "const", symbol_name: "SKILL_MD", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSKILLMD(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSKILLMD(): []const u8 {
    return "const";
}

pub fn moduleOf_18_ModelSkillSKILLMD(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::skill_name_from_uri (fn, file 1095 LOC)
pub fn spec18_ModelSkillSkillNameFromUri(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "skill_name_from_uri", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSkillNameFromUri(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSkillNameFromUri(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillSkillNameFromUri(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::is_sha256_digest (fn, file 1095 LOC)
pub fn spec18_ModelSkillIsSha256Digest(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "is_sha256_digest", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillIsSha256Digest(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillIsSha256Digest(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillIsSha256Digest(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::validate_skills (fn, file 1095 LOC)
pub fn spec18_ModelSkillValidateSkills(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "validate_skills", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillValidateSkills(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillValidateSkills(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillValidateSkills(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SkillValidationError (enum, file 1095 LOC)
pub fn spec18_ModelSkillSkillValidationError(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "enum", symbol_name: "SkillValidationError", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillSkillValidationError(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillSkillValidationError(): []const u8 {
    return "enum";
}

pub fn moduleOf_18_ModelSkillSkillValidationError(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::GetSkillResult (struct, file 1095 LOC)
pub fn spec18_ModelSkillGetSkillResult(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "struct", symbol_name: "GetSkillResult", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillGetSkillResult(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillGetSkillResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelSkillGetSkillResult(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::with_ttl_ms (fn, file 1095 LOC)
pub fn spec18_ModelSkillWithTtlMs(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "with_ttl_ms", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillWithTtlMs(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillWithTtlMs(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillWithTtlMs(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::with_cache_scope (fn, file 1095 LOC)
pub fn spec18_ModelSkillWithCacheScope(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "with_cache_scope", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelSkillWithCacheScope(): bool {
    return true;
}

pub fn kindOf_18_ModelSkillWithCacheScope(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelSkillWithCacheScope(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.task::TASKS_EXTENSION_ID (const, file 544 LOC)
pub fn spec18_ModelTaskTASKSEXTENSIONID(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "const", symbol_name: "TASKS_EXTENSION_ID", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskTASKSEXTENSIONID(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskTASKSEXTENSIONID(): []const u8 {
    return "const";
}

pub fn moduleOf_18_ModelTaskTASKSEXTENSIONID(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::TaskStatus (enum, file 544 LOC)
pub fn spec18_ModelTaskTaskStatus(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "enum", symbol_name: "TaskStatus", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskTaskStatus(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskTaskStatus(): []const u8 {
    return "enum";
}

pub fn moduleOf_18_ModelTaskTaskStatus(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::is_terminal (fn, file 544 LOC)
pub fn spec18_ModelTaskIsTerminal(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "is_terminal", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskIsTerminal(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskIsTerminal(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskIsTerminal(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::Task (struct, file 544 LOC)
pub fn spec18_ModelTaskTask(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "struct", symbol_name: "Task", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskTask(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskTask(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelTaskTask(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::new (fn, file 544 LOC)
pub fn spec18_ModelTaskNew(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "new", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskNew(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskNew(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::with_status_message (fn, file 544 LOC)
pub fn spec18_ModelTaskWithStatusMessage(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "with_status_message", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskWithStatusMessage(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskWithStatusMessage(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskWithStatusMessage(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::with_ttl_ms (fn, file 544 LOC)
pub fn spec18_ModelTaskWithTtlMs(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "with_ttl_ms", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskWithTtlMs(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskWithTtlMs(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskWithTtlMs(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::with_poll_interval_ms (fn, file 544 LOC)
pub fn spec18_ModelTaskWithPollIntervalMs(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "with_poll_interval_ms", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskWithPollIntervalMs(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskWithPollIntervalMs(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskWithPollIntervalMs(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::TaskPayload (enum, file 544 LOC)
pub fn spec18_ModelTaskTaskPayload(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "enum", symbol_name: "TaskPayload", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskTaskPayload(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskTaskPayload(): []const u8 {
    return "enum";
}

pub fn moduleOf_18_ModelTaskTaskPayload(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::status (fn, file 544 LOC)
pub fn spec18_ModelTaskStatus(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "status", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskStatus(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskStatus(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskStatus(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::DetailedTask (struct, file 544 LOC)
pub fn spec18_ModelTaskDetailedTask(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "struct", symbol_name: "DetailedTask", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskDetailedTask(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskDetailedTask(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelTaskDetailedTask(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::CreateTaskResult (struct, file 544 LOC)
pub fn spec18_ModelTaskCreateTaskResult(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "struct", symbol_name: "CreateTaskResult", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskCreateTaskResult(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskCreateTaskResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelTaskCreateTaskResult(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::with_meta (fn, file 544 LOC)
pub fn spec18_ModelTaskWithMeta(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskWithMeta(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelTaskWithMeta(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::GetTaskResult (struct, file 544 LOC)
pub fn spec18_ModelTaskGetTaskResult(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "struct", symbol_name: "GetTaskResult", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskGetTaskResult(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskGetTaskResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelTaskGetTaskResult(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.task::TaskAckResult (struct, file 544 LOC)
pub fn spec18_ModelTaskTaskAckResult(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.task", item_kind: "struct", symbol_name: "TaskAckResult", upstream_file_loc: 544, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelTaskTaskAckResult(): bool {
    return true;
}

pub fn kindOf_18_ModelTaskTaskAckResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelTaskTaskAckResult(): []const u8 {
    return "model.task";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::Tool (struct, file 259 LOC)
pub fn spec18_ModelToolTool(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "struct", symbol_name: "Tool", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolTool(): bool {
    return true;
}

pub fn kindOf_18_ModelToolTool(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelToolTool(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::ToolAnnotations (struct, file 259 LOC)
pub fn spec18_ModelToolToolAnnotations(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "struct", symbol_name: "ToolAnnotations", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolToolAnnotations(): bool {
    return true;
}

pub fn kindOf_18_ModelToolToolAnnotations(): []const u8 {
    return "struct";
}

pub fn moduleOf_18_ModelToolToolAnnotations(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::new (fn, file 259 LOC)
pub fn spec18_ModelToolNew(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "new", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolNew(): bool {
    return true;
}

pub fn kindOf_18_ModelToolNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolNew(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::from_raw (fn, file 259 LOC)
pub fn spec18_ModelToolFromRaw(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "from_raw", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolFromRaw(): bool {
    return true;
}

pub fn kindOf_18_ModelToolFromRaw(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolFromRaw(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::with_title (fn, file 259 LOC)
pub fn spec18_ModelToolWithTitle(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "with_title", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolWithTitle(): bool {
    return true;
}

pub fn kindOf_18_ModelToolWithTitle(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolWithTitle(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::read_only (fn, file 259 LOC)
pub fn spec18_ModelToolReadOnly(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "read_only", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolReadOnly(): bool {
    return true;
}

pub fn kindOf_18_ModelToolReadOnly(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolReadOnly(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::destructive (fn, file 259 LOC)
pub fn spec18_ModelToolDestructive(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "destructive", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolDestructive(): bool {
    return true;
}

pub fn kindOf_18_ModelToolDestructive(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolDestructive(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::idempotent (fn, file 259 LOC)
pub fn spec18_ModelToolIdempotent(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "idempotent", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolIdempotent(): bool {
    return true;
}

pub fn kindOf_18_ModelToolIdempotent(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolIdempotent(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::open_world (fn, file 259 LOC)
pub fn spec18_ModelToolOpenWorld(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "open_world", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolOpenWorld(): bool {
    return true;
}

pub fn kindOf_18_ModelToolOpenWorld(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolOpenWorld(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::is_destructive (fn, file 259 LOC)
pub fn spec18_ModelToolIsDestructive(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "is_destructive", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolIsDestructive(): bool {
    return true;
}

pub fn kindOf_18_ModelToolIsDestructive(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolIsDestructive(): []const u8 {
    return "model.tool";
}

// Upstream crates.io/rmcp@3.13.0 model.tool::is_idempotent (fn, file 259 LOC)
pub fn spec18_ModelToolIsIdempotent(): RmcpSpec18Entry {
    return RmcpSpec18Entry { module_path: "model.tool", item_kind: "fn", symbol_name: "is_idempotent", upstream_file_loc: 259, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_18_ModelToolIsIdempotent(): bool {
    return true;
}

pub fn kindOf_18_ModelToolIsIdempotent(): []const u8 {
    return "fn";
}

pub fn moduleOf_18_ModelToolIsIdempotent(): []const u8 {
    return "model.tool";
}

pub const RMCP_SPEC_18_COUNT: usize = 44;

pub fn lookupRmcpSpec18(qualified: []const u8): (RmcpSpec18Entry)? {
    if (std.mem.eql(u8, qualified, "model.skill::verify")) { return spec18_ModelSkillVerify(); }
    if (std.mem.eql(u8, qualified, "model.skill::sha256_digest")) { return spec18_ModelSkillSha256Digest(); }
    if (std.mem.eql(u8, qualified, "model.skill::SkillIntegrityError")) { return spec18_ModelSkillSkillIntegrityError(); }
    if (std.mem.eql(u8, qualified, "model.skill::SkillFrontmatter")) { return spec18_ModelSkillSkillFrontmatter(); }
    if (std.mem.eql(u8, qualified, "model.skill::with_field")) { return spec18_ModelSkillWithField(); }
    if (std.mem.eql(u8, qualified, "model.skill::SkillResources")) { return spec18_ModelSkillSkillResources(); }
    if (std.mem.eql(u8, qualified, "model.skill::Skill")) { return spec18_ModelSkillSkill(); }
    if (std.mem.eql(u8, qualified, "model.skill::with_meta")) { return spec18_ModelSkillWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.skill::name")) { return spec18_ModelSkillName(); }
    if (std.mem.eql(u8, qualified, "model.skill::validate")) { return spec18_ModelSkillValidate(); }
    if (std.mem.eql(u8, qualified, "model.skill::SKILL_MD")) { return spec18_ModelSkillSKILLMD(); }
    if (std.mem.eql(u8, qualified, "model.skill::skill_name_from_uri")) { return spec18_ModelSkillSkillNameFromUri(); }
    if (std.mem.eql(u8, qualified, "model.skill::is_sha256_digest")) { return spec18_ModelSkillIsSha256Digest(); }
    if (std.mem.eql(u8, qualified, "model.skill::validate_skills")) { return spec18_ModelSkillValidateSkills(); }
    if (std.mem.eql(u8, qualified, "model.skill::SkillValidationError")) { return spec18_ModelSkillSkillValidationError(); }
    if (std.mem.eql(u8, qualified, "model.skill::GetSkillResult")) { return spec18_ModelSkillGetSkillResult(); }
    if (std.mem.eql(u8, qualified, "model.skill::with_ttl_ms")) { return spec18_ModelSkillWithTtlMs(); }
    if (std.mem.eql(u8, qualified, "model.skill::with_cache_scope")) { return spec18_ModelSkillWithCacheScope(); }
    if (std.mem.eql(u8, qualified, "model.task::TASKS_EXTENSION_ID")) { return spec18_ModelTaskTASKSEXTENSIONID(); }
    if (std.mem.eql(u8, qualified, "model.task::TaskStatus")) { return spec18_ModelTaskTaskStatus(); }
    if (std.mem.eql(u8, qualified, "model.task::is_terminal")) { return spec18_ModelTaskIsTerminal(); }
    if (std.mem.eql(u8, qualified, "model.task::Task")) { return spec18_ModelTaskTask(); }
    if (std.mem.eql(u8, qualified, "model.task::new")) { return spec18_ModelTaskNew(); }
    if (std.mem.eql(u8, qualified, "model.task::with_status_message")) { return spec18_ModelTaskWithStatusMessage(); }
    if (std.mem.eql(u8, qualified, "model.task::with_ttl_ms")) { return spec18_ModelTaskWithTtlMs(); }
    if (std.mem.eql(u8, qualified, "model.task::with_poll_interval_ms")) { return spec18_ModelTaskWithPollIntervalMs(); }
    if (std.mem.eql(u8, qualified, "model.task::TaskPayload")) { return spec18_ModelTaskTaskPayload(); }
    if (std.mem.eql(u8, qualified, "model.task::status")) { return spec18_ModelTaskStatus(); }
    if (std.mem.eql(u8, qualified, "model.task::DetailedTask")) { return spec18_ModelTaskDetailedTask(); }
    if (std.mem.eql(u8, qualified, "model.task::CreateTaskResult")) { return spec18_ModelTaskCreateTaskResult(); }
    if (std.mem.eql(u8, qualified, "model.task::with_meta")) { return spec18_ModelTaskWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.task::GetTaskResult")) { return spec18_ModelTaskGetTaskResult(); }
    if (std.mem.eql(u8, qualified, "model.task::TaskAckResult")) { return spec18_ModelTaskTaskAckResult(); }
    if (std.mem.eql(u8, qualified, "model.tool::Tool")) { return spec18_ModelToolTool(); }
    if (std.mem.eql(u8, qualified, "model.tool::ToolAnnotations")) { return spec18_ModelToolToolAnnotations(); }
    if (std.mem.eql(u8, qualified, "model.tool::new")) { return spec18_ModelToolNew(); }
    if (std.mem.eql(u8, qualified, "model.tool::from_raw")) { return spec18_ModelToolFromRaw(); }
    if (std.mem.eql(u8, qualified, "model.tool::with_title")) { return spec18_ModelToolWithTitle(); }
    if (std.mem.eql(u8, qualified, "model.tool::read_only")) { return spec18_ModelToolReadOnly(); }
    if (std.mem.eql(u8, qualified, "model.tool::destructive")) { return spec18_ModelToolDestructive(); }
    if (std.mem.eql(u8, qualified, "model.tool::idempotent")) { return spec18_ModelToolIdempotent(); }
    if (std.mem.eql(u8, qualified, "model.tool::open_world")) { return spec18_ModelToolOpenWorld(); }
    if (std.mem.eql(u8, qualified, "model.tool::is_destructive")) { return spec18_ModelToolIsDestructive(); }
    if (std.mem.eql(u8, qualified, "model.tool::is_idempotent")) { return spec18_ModelToolIsIdempotent(); }
    return null;
}
