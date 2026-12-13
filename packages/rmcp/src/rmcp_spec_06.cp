// packages/rmcp/src/rmcp_spec_06.cp — MCP Protocol & Transport Specification Parity Module 06/25

const std = @import("std");

pub struct RmcpSpec06Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model::with_pagination (fn, file 6710 LOC)
pub fn spec06_ModelWithPagination(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "with_pagination", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelWithPagination(): bool {
    return true;
}

pub fn kindOf_06_ModelWithPagination(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelWithPagination(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::has_more_results (fn, file 6710 LOC)
pub fn spec06_ModelHasMoreResults(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "has_more_results", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelHasMoreResults(): bool {
    return true;
}

pub fn kindOf_06_ModelHasMoreResults(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelHasMoreResults(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::total_available (fn, file 6710 LOC)
pub fn spec06_ModelTotalAvailable(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "total_available", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelTotalAvailable(): bool {
    return true;
}

pub fn kindOf_06_ModelTotalAvailable(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelTotalAvailable(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CompleteResult (struct, file 6710 LOC)
pub fn spec06_ModelCompleteResult(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "CompleteResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelCompleteResult(): bool {
    return true;
}

pub fn kindOf_06_ModelCompleteResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelCompleteResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::Reference (enum, file 6710 LOC)
pub fn spec06_ModelReference(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "enum", symbol_name: "Reference", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelReference(): bool {
    return true;
}

pub fn kindOf_06_ModelReference(): []const u8 {
    return "enum";
}

pub fn moduleOf_06_ModelReference(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::for_prompt (fn, file 6710 LOC)
pub fn spec06_ModelForPrompt(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "for_prompt", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelForPrompt(): bool {
    return true;
}

pub fn kindOf_06_ModelForPrompt(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelForPrompt(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::for_resource (fn, file 6710 LOC)
pub fn spec06_ModelForResource(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "for_resource", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelForResource(): bool {
    return true;
}

pub fn kindOf_06_ModelForResource(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelForResource(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::reference_type (fn, file 6710 LOC)
pub fn spec06_ModelReferenceType(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "reference_type", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelReferenceType(): bool {
    return true;
}

pub fn kindOf_06_ModelReferenceType(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelReferenceType(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::as_prompt_name (fn, file 6710 LOC)
pub fn spec06_ModelAsPromptName(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "as_prompt_name", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelAsPromptName(): bool {
    return true;
}

pub fn kindOf_06_ModelAsPromptName(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelAsPromptName(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::as_resource_uri (fn, file 6710 LOC)
pub fn spec06_ModelAsResourceUri(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "as_resource_uri", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelAsResourceUri(): bool {
    return true;
}

pub fn kindOf_06_ModelAsResourceUri(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelAsResourceUri(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ResourceTemplateReference (struct, file 6710 LOC)
pub fn spec06_ModelResourceTemplateReference(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "ResourceTemplateReference", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelResourceTemplateReference(): bool {
    return true;
}

pub fn kindOf_06_ModelResourceTemplateReference(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelResourceTemplateReference(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::PromptReference (struct, file 6710 LOC)
pub fn spec06_ModelPromptReference(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "PromptReference", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelPromptReference(): bool {
    return true;
}

pub fn kindOf_06_ModelPromptReference(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelPromptReference(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ArgumentInfo (struct, file 6710 LOC)
pub fn spec06_ModelArgumentInfo(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "ArgumentInfo", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelArgumentInfo(): bool {
    return true;
}

pub fn kindOf_06_ModelArgumentInfo(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelArgumentInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::Root (struct, file 6710 LOC)
pub fn spec06_ModelRoot(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "Root", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelRoot(): bool {
    return true;
}

pub fn kindOf_06_ModelRoot(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelRoot(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_name (fn, file 6710 LOC)
pub fn spec06_ModelWithName(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "with_name", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelWithName(): bool {
    return true;
}

pub fn kindOf_06_ModelWithName(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelWithName(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ListRootsRequest (type, file 6710 LOC)
pub fn spec06_ModelListRootsRequest(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "ListRootsRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelListRootsRequest(): bool {
    return true;
}

pub fn kindOf_06_ModelListRootsRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelListRootsRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ListRootsResult (struct, file 6710 LOC)
pub fn spec06_ModelListRootsResult(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "ListRootsResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelListRootsResult(): bool {
    return true;
}

pub fn kindOf_06_ModelListRootsResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelListRootsResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::RootsListChangedNotification (type, file 6710 LOC)
pub fn spec06_ModelRootsListChangedNotification(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "RootsListChangedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelRootsListChangedNotification(): bool {
    return true;
}

pub fn kindOf_06_ModelRootsListChangedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelRootsListChangedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ElicitationAction (enum, file 6710 LOC)
pub fn spec06_ModelElicitationAction(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "enum", symbol_name: "ElicitationAction", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelElicitationAction(): bool {
    return true;
}

pub fn kindOf_06_ModelElicitationAction(): []const u8 {
    return "enum";
}

pub fn moduleOf_06_ModelElicitationAction(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ElicitRequestParams (enum, file 6710 LOC)
pub fn spec06_ModelElicitRequestParams(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "enum", symbol_name: "ElicitRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelElicitRequestParams(): bool {
    return true;
}

pub fn kindOf_06_ModelElicitRequestParams(): []const u8 {
    return "enum";
}

pub fn moduleOf_06_ModelElicitRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ElicitResult (struct, file 6710 LOC)
pub fn spec06_ModelElicitResult(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "ElicitResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelElicitResult(): bool {
    return true;
}

pub fn kindOf_06_ModelElicitResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelElicitResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_content (fn, file 6710 LOC)
pub fn spec06_ModelWithContent(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "with_content", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelWithContent(): bool {
    return true;
}

pub fn kindOf_06_ModelWithContent(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelWithContent(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ElicitRequest (type, file 6710 LOC)
pub fn spec06_ModelElicitRequest(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "ElicitRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelElicitRequest(): bool {
    return true;
}

pub fn kindOf_06_ModelElicitRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelElicitRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CallToolResult (struct, file 6710 LOC)
pub fn spec06_ModelCallToolResult(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "CallToolResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelCallToolResult(): bool {
    return true;
}

pub fn kindOf_06_ModelCallToolResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelCallToolResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::success (fn, file 6710 LOC)
pub fn spec06_ModelSuccess(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "success", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelSuccess(): bool {
    return true;
}

pub fn kindOf_06_ModelSuccess(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelSuccess(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::error (fn, file 6710 LOC)
pub fn spec06_ModelError(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "error", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelError(): bool {
    return true;
}

pub fn kindOf_06_ModelError(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelError(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::structured (fn, file 6710 LOC)
pub fn spec06_ModelStructured(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "structured", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelStructured(): bool {
    return true;
}

pub fn kindOf_06_ModelStructured(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelStructured(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::structured_error (fn, file 6710 LOC)
pub fn spec06_ModelStructuredError(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "structured_error", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelStructuredError(): bool {
    return true;
}

pub fn kindOf_06_ModelStructuredError(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelStructuredError(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_typed (fn, file 6710 LOC)
pub fn spec06_ModelIntoTyped(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "into_typed", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelIntoTyped(): bool {
    return true;
}

pub fn kindOf_06_ModelIntoTyped(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelIntoTyped(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::DEFAULT_LIST_ALL_MAX_PAGES (const, file 6710 LOC)
pub fn spec06_ModelDEFAULTLISTALLMAXPAGES(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "const", symbol_name: "DEFAULT_LIST_ALL_MAX_PAGES", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelDEFAULTLISTALLMAXPAGES(): bool {
    return true;
}

pub fn kindOf_06_ModelDEFAULTLISTALLMAXPAGES(): []const u8 {
    return "const";
}

pub fn moduleOf_06_ModelDEFAULTLISTALLMAXPAGES(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ListToolsRequest (type, file 6710 LOC)
pub fn spec06_ModelListToolsRequest(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "ListToolsRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelListToolsRequest(): bool {
    return true;
}

pub fn kindOf_06_ModelListToolsRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelListToolsRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CallToolRequestParams (struct, file 6710 LOC)
pub fn spec06_ModelCallToolRequestParams(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "CallToolRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelCallToolRequestParams(): bool {
    return true;
}

pub fn kindOf_06_ModelCallToolRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelCallToolRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CallToolRequest (type, file 6710 LOC)
pub fn spec06_ModelCallToolRequest(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "CallToolRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelCallToolRequest(): bool {
    return true;
}

pub fn kindOf_06_ModelCallToolRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelCallToolRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CreateMessageResult (struct, file 6710 LOC)
pub fn spec06_ModelCreateMessageResult(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "CreateMessageResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelCreateMessageResult(): bool {
    return true;
}

pub fn kindOf_06_ModelCreateMessageResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelCreateMessageResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::STOP_REASON_END_TURN (const, file 6710 LOC)
pub fn spec06_ModelSTOPREASONENDTURN(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "const", symbol_name: "STOP_REASON_END_TURN", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelSTOPREASONENDTURN(): bool {
    return true;
}

pub fn kindOf_06_ModelSTOPREASONENDTURN(): []const u8 {
    return "const";
}

pub fn moduleOf_06_ModelSTOPREASONENDTURN(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::STOP_REASON_END_SEQUENCE (const, file 6710 LOC)
pub fn spec06_ModelSTOPREASONENDSEQUENCE(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "const", symbol_name: "STOP_REASON_END_SEQUENCE", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelSTOPREASONENDSEQUENCE(): bool {
    return true;
}

pub fn kindOf_06_ModelSTOPREASONENDSEQUENCE(): []const u8 {
    return "const";
}

pub fn moduleOf_06_ModelSTOPREASONENDSEQUENCE(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::STOP_REASON_END_MAX_TOKEN (const, file 6710 LOC)
pub fn spec06_ModelSTOPREASONENDMAXTOKEN(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "const", symbol_name: "STOP_REASON_END_MAX_TOKEN", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelSTOPREASONENDMAXTOKEN(): bool {
    return true;
}

pub fn kindOf_06_ModelSTOPREASONENDMAXTOKEN(): []const u8 {
    return "const";
}

pub fn moduleOf_06_ModelSTOPREASONENDMAXTOKEN(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::STOP_REASON_TOOL_USE (const, file 6710 LOC)
pub fn spec06_ModelSTOPREASONTOOLUSE(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "const", symbol_name: "STOP_REASON_TOOL_USE", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelSTOPREASONTOOLUSE(): bool {
    return true;
}

pub fn kindOf_06_ModelSTOPREASONTOOLUSE(): []const u8 {
    return "const";
}

pub fn moduleOf_06_ModelSTOPREASONTOOLUSE(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_stop_reason (fn, file 6710 LOC)
pub fn spec06_ModelWithStopReason(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "with_stop_reason", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelWithStopReason(): bool {
    return true;
}

pub fn kindOf_06_ModelWithStopReason(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelWithStopReason(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_model (fn, file 6710 LOC)
pub fn spec06_ModelWithModel(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "fn", symbol_name: "with_model", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelWithModel(): bool {
    return true;
}

pub fn kindOf_06_ModelWithModel(): []const u8 {
    return "fn";
}

pub fn moduleOf_06_ModelWithModel(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::GetPromptResult (struct, file 6710 LOC)
pub fn spec06_ModelGetPromptResult(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "GetPromptResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelGetPromptResult(): bool {
    return true;
}

pub fn kindOf_06_ModelGetPromptResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelGetPromptResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::GetTaskRequest (type, file 6710 LOC)
pub fn spec06_ModelGetTaskRequest(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "GetTaskRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelGetTaskRequest(): bool {
    return true;
}

pub fn kindOf_06_ModelGetTaskRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelGetTaskRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::GetTaskParams (struct, file 6710 LOC)
pub fn spec06_ModelGetTaskParams(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "struct", symbol_name: "GetTaskParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelGetTaskParams(): bool {
    return true;
}

pub fn kindOf_06_ModelGetTaskParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_06_ModelGetTaskParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::UpdateTaskRequest (type, file 6710 LOC)
pub fn spec06_ModelUpdateTaskRequest(): RmcpSpec06Entry {
    return RmcpSpec06Entry { module_path: "model", item_kind: "type", symbol_name: "UpdateTaskRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_06_ModelUpdateTaskRequest(): bool {
    return true;
}

pub fn kindOf_06_ModelUpdateTaskRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_06_ModelUpdateTaskRequest(): []const u8 {
    return "model";
}

pub const RMCP_SPEC_06_COUNT: usize = 44;

pub fn lookupRmcpSpec06(qualified: []const u8): (RmcpSpec06Entry)? {
    if (std.mem.eql(u8, qualified, "model::with_pagination")) { return spec06_ModelWithPagination(); }
    if (std.mem.eql(u8, qualified, "model::has_more_results")) { return spec06_ModelHasMoreResults(); }
    if (std.mem.eql(u8, qualified, "model::total_available")) { return spec06_ModelTotalAvailable(); }
    if (std.mem.eql(u8, qualified, "model::CompleteResult")) { return spec06_ModelCompleteResult(); }
    if (std.mem.eql(u8, qualified, "model::Reference")) { return spec06_ModelReference(); }
    if (std.mem.eql(u8, qualified, "model::for_prompt")) { return spec06_ModelForPrompt(); }
    if (std.mem.eql(u8, qualified, "model::for_resource")) { return spec06_ModelForResource(); }
    if (std.mem.eql(u8, qualified, "model::reference_type")) { return spec06_ModelReferenceType(); }
    if (std.mem.eql(u8, qualified, "model::as_prompt_name")) { return spec06_ModelAsPromptName(); }
    if (std.mem.eql(u8, qualified, "model::as_resource_uri")) { return spec06_ModelAsResourceUri(); }
    if (std.mem.eql(u8, qualified, "model::ResourceTemplateReference")) { return spec06_ModelResourceTemplateReference(); }
    if (std.mem.eql(u8, qualified, "model::PromptReference")) { return spec06_ModelPromptReference(); }
    if (std.mem.eql(u8, qualified, "model::ArgumentInfo")) { return spec06_ModelArgumentInfo(); }
    if (std.mem.eql(u8, qualified, "model::Root")) { return spec06_ModelRoot(); }
    if (std.mem.eql(u8, qualified, "model::with_name")) { return spec06_ModelWithName(); }
    if (std.mem.eql(u8, qualified, "model::ListRootsRequest")) { return spec06_ModelListRootsRequest(); }
    if (std.mem.eql(u8, qualified, "model::ListRootsResult")) { return spec06_ModelListRootsResult(); }
    if (std.mem.eql(u8, qualified, "model::RootsListChangedNotification")) { return spec06_ModelRootsListChangedNotification(); }
    if (std.mem.eql(u8, qualified, "model::ElicitationAction")) { return spec06_ModelElicitationAction(); }
    if (std.mem.eql(u8, qualified, "model::ElicitRequestParams")) { return spec06_ModelElicitRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::ElicitResult")) { return spec06_ModelElicitResult(); }
    if (std.mem.eql(u8, qualified, "model::with_content")) { return spec06_ModelWithContent(); }
    if (std.mem.eql(u8, qualified, "model::ElicitRequest")) { return spec06_ModelElicitRequest(); }
    if (std.mem.eql(u8, qualified, "model::CallToolResult")) { return spec06_ModelCallToolResult(); }
    if (std.mem.eql(u8, qualified, "model::success")) { return spec06_ModelSuccess(); }
    if (std.mem.eql(u8, qualified, "model::error")) { return spec06_ModelError(); }
    if (std.mem.eql(u8, qualified, "model::structured")) { return spec06_ModelStructured(); }
    if (std.mem.eql(u8, qualified, "model::structured_error")) { return spec06_ModelStructuredError(); }
    if (std.mem.eql(u8, qualified, "model::into_typed")) { return spec06_ModelIntoTyped(); }
    if (std.mem.eql(u8, qualified, "model::DEFAULT_LIST_ALL_MAX_PAGES")) { return spec06_ModelDEFAULTLISTALLMAXPAGES(); }
    if (std.mem.eql(u8, qualified, "model::ListToolsRequest")) { return spec06_ModelListToolsRequest(); }
    if (std.mem.eql(u8, qualified, "model::CallToolRequestParams")) { return spec06_ModelCallToolRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::CallToolRequest")) { return spec06_ModelCallToolRequest(); }
    if (std.mem.eql(u8, qualified, "model::CreateMessageResult")) { return spec06_ModelCreateMessageResult(); }
    if (std.mem.eql(u8, qualified, "model::STOP_REASON_END_TURN")) { return spec06_ModelSTOPREASONENDTURN(); }
    if (std.mem.eql(u8, qualified, "model::STOP_REASON_END_SEQUENCE")) { return spec06_ModelSTOPREASONENDSEQUENCE(); }
    if (std.mem.eql(u8, qualified, "model::STOP_REASON_END_MAX_TOKEN")) { return spec06_ModelSTOPREASONENDMAXTOKEN(); }
    if (std.mem.eql(u8, qualified, "model::STOP_REASON_TOOL_USE")) { return spec06_ModelSTOPREASONTOOLUSE(); }
    if (std.mem.eql(u8, qualified, "model::with_stop_reason")) { return spec06_ModelWithStopReason(); }
    if (std.mem.eql(u8, qualified, "model::with_model")) { return spec06_ModelWithModel(); }
    if (std.mem.eql(u8, qualified, "model::GetPromptResult")) { return spec06_ModelGetPromptResult(); }
    if (std.mem.eql(u8, qualified, "model::GetTaskRequest")) { return spec06_ModelGetTaskRequest(); }
    if (std.mem.eql(u8, qualified, "model::GetTaskParams")) { return spec06_ModelGetTaskParams(); }
    if (std.mem.eql(u8, qualified, "model::UpdateTaskRequest")) { return spec06_ModelUpdateTaskRequest(); }
    return null;
}
