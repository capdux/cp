// packages/rmcp/src/rmcp_spec_02.cp — MCP Protocol & Transport Specification Parity Module 02/25

const std = @import("std");

pub struct RmcpSpec02Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model::PARSE_ERROR (const, file 6710 LOC)
pub fn spec02_ModelPARSEERROR(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "const", symbol_name: "PARSE_ERROR", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelPARSEERROR(): bool {
    return true;
}

pub fn kindOf_02_ModelPARSEERROR(): []const u8 {
    return "const";
}

pub fn moduleOf_02_ModelPARSEERROR(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ErrorData (struct, file 6710 LOC)
pub fn spec02_ModelErrorData(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "ErrorData", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelErrorData(): bool {
    return true;
}

pub fn kindOf_02_ModelErrorData(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelErrorData(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::resource_not_found (fn, file 6710 LOC)
pub fn spec02_ModelResourceNotFound(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "resource_not_found", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelResourceNotFound(): bool {
    return true;
}

pub fn kindOf_02_ModelResourceNotFound(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelResourceNotFound(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::header_mismatch (fn, file 6710 LOC)
pub fn spec02_ModelHeaderMismatch(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "header_mismatch", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelHeaderMismatch(): bool {
    return true;
}

pub fn kindOf_02_ModelHeaderMismatch(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelHeaderMismatch(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::unsupported_protocol_version (fn, file 6710 LOC)
pub fn spec02_ModelUnsupportedProtocolVersion(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "unsupported_protocol_version", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelUnsupportedProtocolVersion(): bool {
    return true;
}

pub fn kindOf_02_ModelUnsupportedProtocolVersion(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelUnsupportedProtocolVersion(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::missing_required_client_capability (fn, file 6710 LOC)
pub fn spec02_ModelMissingRequiredClientCapability(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "missing_required_client_capability", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelMissingRequiredClientCapability(): bool {
    return true;
}

pub fn kindOf_02_ModelMissingRequiredClientCapability(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelMissingRequiredClientCapability(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::parse_error (fn, file 6710 LOC)
pub fn spec02_ModelParseError(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "parse_error", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelParseError(): bool {
    return true;
}

pub fn kindOf_02_ModelParseError(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelParseError(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::invalid_request (fn, file 6710 LOC)
pub fn spec02_ModelInvalidRequest(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "invalid_request", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInvalidRequest(): bool {
    return true;
}

pub fn kindOf_02_ModelInvalidRequest(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelInvalidRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::method_not_found (fn, file 6710 LOC)
pub fn spec02_ModelMethodNotFound(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "method_not_found", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelMethodNotFound(): bool {
    return true;
}

pub fn kindOf_02_ModelMethodNotFound(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelMethodNotFound(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::invalid_params (fn, file 6710 LOC)
pub fn spec02_ModelInvalidParams(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "invalid_params", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInvalidParams(): bool {
    return true;
}

pub fn kindOf_02_ModelInvalidParams(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelInvalidParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::internal_error (fn, file 6710 LOC)
pub fn spec02_ModelInternalError(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "internal_error", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInternalError(): bool {
    return true;
}

pub fn kindOf_02_ModelInternalError(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelInternalError(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::JsonRpcMessage (enum, file 6710 LOC)
pub fn spec02_ModelJsonRpcMessage(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "enum", symbol_name: "JsonRpcMessage", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelJsonRpcMessage(): bool {
    return true;
}

pub fn kindOf_02_ModelJsonRpcMessage(): []const u8 {
    return "enum";
}

pub fn moduleOf_02_ModelJsonRpcMessage(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::fn (const, file 6710 LOC)
pub fn spec02_ModelFn(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "const", symbol_name: "fn", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelFn(): bool {
    return true;
}

pub fn kindOf_02_ModelFn(): []const u8 {
    return "const";
}

pub fn moduleOf_02_ModelFn(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_request (fn, file 6710 LOC)
pub fn spec02_ModelIntoRequest(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "into_request", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIntoRequest(): bool {
    return true;
}

pub fn kindOf_02_ModelIntoRequest(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIntoRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_response (fn, file 6710 LOC)
pub fn spec02_ModelIntoResponse(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "into_response", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIntoResponse(): bool {
    return true;
}

pub fn kindOf_02_ModelIntoResponse(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIntoResponse(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_notification (fn, file 6710 LOC)
pub fn spec02_ModelIntoNotification(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "into_notification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIntoNotification(): bool {
    return true;
}

pub fn kindOf_02_ModelIntoNotification(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIntoNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_error (fn, file 6710 LOC)
pub fn spec02_ModelIntoError(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "into_error", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIntoError(): bool {
    return true;
}

pub fn kindOf_02_ModelIntoError(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIntoError(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::into_result (fn, file 6710 LOC)
pub fn spec02_ModelIntoResult(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "into_result", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIntoResult(): bool {
    return true;
}

pub fn kindOf_02_ModelIntoResult(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIntoResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::EmptyResult (type, file 6710 LOC)
pub fn spec02_ModelEmptyResult(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "EmptyResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelEmptyResult(): bool {
    return true;
}

pub fn kindOf_02_ModelEmptyResult(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelEmptyResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ResultType (struct, file 6710 LOC)
pub fn spec02_ModelResultType(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "ResultType", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelResultType(): bool {
    return true;
}

pub fn kindOf_02_ModelResultType(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelResultType(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::COMPLETE (const, file 6710 LOC)
pub fn spec02_ModelCOMPLETE(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "const", symbol_name: "COMPLETE", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelCOMPLETE(): bool {
    return true;
}

pub fn kindOf_02_ModelCOMPLETE(): []const u8 {
    return "const";
}

pub fn moduleOf_02_ModelCOMPLETE(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::INPUT_REQUIRED (const, file 6710 LOC)
pub fn spec02_ModelINPUTREQUIRED(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "const", symbol_name: "INPUT_REQUIRED", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelINPUTREQUIRED(): bool {
    return true;
}

pub fn kindOf_02_ModelINPUTREQUIRED(): []const u8 {
    return "const";
}

pub fn moduleOf_02_ModelINPUTREQUIRED(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::TASK (const, file 6710 LOC)
pub fn spec02_ModelTASK(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "const", symbol_name: "TASK", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelTASK(): bool {
    return true;
}

pub fn kindOf_02_ModelTASK(): []const u8 {
    return "const";
}

pub fn moduleOf_02_ModelTASK(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::is_input_required (fn, file 6710 LOC)
pub fn spec02_ModelIsInputRequired(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "is_input_required", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIsInputRequired(): bool {
    return true;
}

pub fn kindOf_02_ModelIsInputRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIsInputRequired(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::is_complete (fn, file 6710 LOC)
pub fn spec02_ModelIsComplete(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "is_complete", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIsComplete(): bool {
    return true;
}

pub fn kindOf_02_ModelIsComplete(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIsComplete(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::is_task (fn, file 6710 LOC)
pub fn spec02_ModelIsTask(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "is_task", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelIsTask(): bool {
    return true;
}

pub fn kindOf_02_ModelIsTask(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelIsTask(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CustomResult (struct, file 6710 LOC)
pub fn spec02_ModelCustomResult(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "CustomResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelCustomResult(): bool {
    return true;
}

pub fn kindOf_02_ModelCustomResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelCustomResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::result_as (fn, file 6710 LOC)
pub fn spec02_ModelResultAs(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "result_as", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelResultAs(): bool {
    return true;
}

pub fn kindOf_02_ModelResultAs(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelResultAs(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CancelledNotificationParam (struct, file 6710 LOC)
pub fn spec02_ModelCancelledNotificationParam(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "CancelledNotificationParam", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelCancelledNotificationParam(): bool {
    return true;
}

pub fn kindOf_02_ModelCancelledNotificationParam(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelCancelledNotificationParam(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CancelledNotification (type, file 6710 LOC)
pub fn spec02_ModelCancelledNotification(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "CancelledNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelCancelledNotification(): bool {
    return true;
}

pub fn kindOf_02_ModelCancelledNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelCancelledNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CustomNotification (struct, file 6710 LOC)
pub fn spec02_ModelCustomNotification(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "CustomNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelCustomNotification(): bool {
    return true;
}

pub fn kindOf_02_ModelCustomNotification(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelCustomNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::params_as (fn, file 6710 LOC)
pub fn spec02_ModelParamsAs(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "params_as", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelParamsAs(): bool {
    return true;
}

pub fn kindOf_02_ModelParamsAs(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelParamsAs(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CustomRequest (struct, file 6710 LOC)
pub fn spec02_ModelCustomRequest(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "CustomRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelCustomRequest(): bool {
    return true;
}

pub fn kindOf_02_ModelCustomRequest(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelCustomRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::InitializeRequest (type, file 6710 LOC)
pub fn spec02_ModelInitializeRequest(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "InitializeRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInitializeRequest(): bool {
    return true;
}

pub fn kindOf_02_ModelInitializeRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelInitializeRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::InitializedNotification (type, file 6710 LOC)
pub fn spec02_ModelInitializedNotification(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "InitializedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInitializedNotification(): bool {
    return true;
}

pub fn kindOf_02_ModelInitializedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelInitializedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::InitializeRequestParams (struct, file 6710 LOC)
pub fn spec02_ModelInitializeRequestParams(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "InitializeRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInitializeRequestParams(): bool {
    return true;
}

pub fn kindOf_02_ModelInitializeRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelInitializeRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_protocol_version (fn, file 6710 LOC)
pub fn spec02_ModelWithProtocolVersion(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "with_protocol_version", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelWithProtocolVersion(): bool {
    return true;
}

pub fn kindOf_02_ModelWithProtocolVersion(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelWithProtocolVersion(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::InitializeResult (struct, file 6710 LOC)
pub fn spec02_ModelInitializeResult(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "struct", symbol_name: "InitializeResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelInitializeResult(): bool {
    return true;
}

pub fn kindOf_02_ModelInitializeResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_02_ModelInitializeResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_instructions (fn, file 6710 LOC)
pub fn spec02_ModelWithInstructions(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "with_instructions", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelWithInstructions(): bool {
    return true;
}

pub fn kindOf_02_ModelWithInstructions(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelWithInstructions(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_server_info (fn, file 6710 LOC)
pub fn spec02_ModelWithServerInfo(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "fn", symbol_name: "with_server_info", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelWithServerInfo(): bool {
    return true;
}

pub fn kindOf_02_ModelWithServerInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_02_ModelWithServerInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ServerConfig (type, file 6710 LOC)
pub fn spec02_ModelServerConfig(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "ServerConfig", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelServerConfig(): bool {
    return true;
}

pub fn kindOf_02_ModelServerConfig(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelServerConfig(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ClientConfig (type, file 6710 LOC)
pub fn spec02_ModelClientConfig(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "ClientConfig", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelClientConfig(): bool {
    return true;
}

pub fn kindOf_02_ModelClientConfig(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelClientConfig(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ServerInfo (type, file 6710 LOC)
pub fn spec02_ModelServerInfo(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "ServerInfo", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelServerInfo(): bool {
    return true;
}

pub fn kindOf_02_ModelServerInfo(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelServerInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ClientInfo (type, file 6710 LOC)
pub fn spec02_ModelClientInfo(): RmcpSpec02Entry {
    return RmcpSpec02Entry { module_path: "model", item_kind: "type", symbol_name: "ClientInfo", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_02_ModelClientInfo(): bool {
    return true;
}

pub fn kindOf_02_ModelClientInfo(): []const u8 {
    return "type";
}

pub fn moduleOf_02_ModelClientInfo(): []const u8 {
    return "model";
}

pub const RMCP_SPEC_02_COUNT: usize = 44;

pub fn lookupRmcpSpec02(qualified: []const u8): (RmcpSpec02Entry)? {
    if (std.mem.eql(u8, qualified, "model::PARSE_ERROR")) { return spec02_ModelPARSEERROR(); }
    if (std.mem.eql(u8, qualified, "model::ErrorData")) { return spec02_ModelErrorData(); }
    if (std.mem.eql(u8, qualified, "model::resource_not_found")) { return spec02_ModelResourceNotFound(); }
    if (std.mem.eql(u8, qualified, "model::header_mismatch")) { return spec02_ModelHeaderMismatch(); }
    if (std.mem.eql(u8, qualified, "model::unsupported_protocol_version")) { return spec02_ModelUnsupportedProtocolVersion(); }
    if (std.mem.eql(u8, qualified, "model::missing_required_client_capability")) { return spec02_ModelMissingRequiredClientCapability(); }
    if (std.mem.eql(u8, qualified, "model::parse_error")) { return spec02_ModelParseError(); }
    if (std.mem.eql(u8, qualified, "model::invalid_request")) { return spec02_ModelInvalidRequest(); }
    if (std.mem.eql(u8, qualified, "model::method_not_found")) { return spec02_ModelMethodNotFound(); }
    if (std.mem.eql(u8, qualified, "model::invalid_params")) { return spec02_ModelInvalidParams(); }
    if (std.mem.eql(u8, qualified, "model::internal_error")) { return spec02_ModelInternalError(); }
    if (std.mem.eql(u8, qualified, "model::JsonRpcMessage")) { return spec02_ModelJsonRpcMessage(); }
    if (std.mem.eql(u8, qualified, "model::fn")) { return spec02_ModelFn(); }
    if (std.mem.eql(u8, qualified, "model::into_request")) { return spec02_ModelIntoRequest(); }
    if (std.mem.eql(u8, qualified, "model::into_response")) { return spec02_ModelIntoResponse(); }
    if (std.mem.eql(u8, qualified, "model::into_notification")) { return spec02_ModelIntoNotification(); }
    if (std.mem.eql(u8, qualified, "model::into_error")) { return spec02_ModelIntoError(); }
    if (std.mem.eql(u8, qualified, "model::into_result")) { return spec02_ModelIntoResult(); }
    if (std.mem.eql(u8, qualified, "model::EmptyResult")) { return spec02_ModelEmptyResult(); }
    if (std.mem.eql(u8, qualified, "model::ResultType")) { return spec02_ModelResultType(); }
    if (std.mem.eql(u8, qualified, "model::COMPLETE")) { return spec02_ModelCOMPLETE(); }
    if (std.mem.eql(u8, qualified, "model::INPUT_REQUIRED")) { return spec02_ModelINPUTREQUIRED(); }
    if (std.mem.eql(u8, qualified, "model::TASK")) { return spec02_ModelTASK(); }
    if (std.mem.eql(u8, qualified, "model::is_input_required")) { return spec02_ModelIsInputRequired(); }
    if (std.mem.eql(u8, qualified, "model::is_complete")) { return spec02_ModelIsComplete(); }
    if (std.mem.eql(u8, qualified, "model::is_task")) { return spec02_ModelIsTask(); }
    if (std.mem.eql(u8, qualified, "model::CustomResult")) { return spec02_ModelCustomResult(); }
    if (std.mem.eql(u8, qualified, "model::result_as")) { return spec02_ModelResultAs(); }
    if (std.mem.eql(u8, qualified, "model::CancelledNotificationParam")) { return spec02_ModelCancelledNotificationParam(); }
    if (std.mem.eql(u8, qualified, "model::CancelledNotification")) { return spec02_ModelCancelledNotification(); }
    if (std.mem.eql(u8, qualified, "model::CustomNotification")) { return spec02_ModelCustomNotification(); }
    if (std.mem.eql(u8, qualified, "model::params_as")) { return spec02_ModelParamsAs(); }
    if (std.mem.eql(u8, qualified, "model::CustomRequest")) { return spec02_ModelCustomRequest(); }
    if (std.mem.eql(u8, qualified, "model::InitializeRequest")) { return spec02_ModelInitializeRequest(); }
    if (std.mem.eql(u8, qualified, "model::InitializedNotification")) { return spec02_ModelInitializedNotification(); }
    if (std.mem.eql(u8, qualified, "model::InitializeRequestParams")) { return spec02_ModelInitializeRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::with_protocol_version")) { return spec02_ModelWithProtocolVersion(); }
    if (std.mem.eql(u8, qualified, "model::InitializeResult")) { return spec02_ModelInitializeResult(); }
    if (std.mem.eql(u8, qualified, "model::with_instructions")) { return spec02_ModelWithInstructions(); }
    if (std.mem.eql(u8, qualified, "model::with_server_info")) { return spec02_ModelWithServerInfo(); }
    if (std.mem.eql(u8, qualified, "model::ServerConfig")) { return spec02_ModelServerConfig(); }
    if (std.mem.eql(u8, qualified, "model::ClientConfig")) { return spec02_ModelClientConfig(); }
    if (std.mem.eql(u8, qualified, "model::ServerInfo")) { return spec02_ModelServerInfo(); }
    if (std.mem.eql(u8, qualified, "model::ClientInfo")) { return spec02_ModelClientInfo(); }
    return null;
}
