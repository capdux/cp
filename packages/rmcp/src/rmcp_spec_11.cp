// packages/rmcp/src/rmcp_spec_11.cp — MCP Protocol & Transport Specification Parity Module 11/25

const std = @import("std");

pub struct RmcpSpec11Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.prompt::list_all (fn, file 217 LOC)
pub fn spec11_HandlerServerRouterPromptListAll(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.prompt", item_kind: "fn", symbol_name: "list_all", upstream_file_loc: 217, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterPromptListAll(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterPromptListAll(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterPromptListAll(): []const u8 {
    return "handler.server.router.prompt";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::MyCustomError (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolMyCustomError(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "MyCustomError", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolMyCustomError(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolMyCustomError(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolMyCustomError(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ComplexTool1 (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolComplexTool1(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ComplexTool1", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolComplexTool1(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolComplexTool1(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolComplexTool1(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ComplexTool1Input (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolComplexTool1Input(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ComplexTool1Input", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolComplexTool1Input(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolComplexTool1Input(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolComplexTool1Input(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ComplexTool1Output (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolComplexTool1Output(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ComplexTool1Output", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolComplexTool1Output(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolComplexTool1Output(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolComplexTool1Output(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ComplexTool2 (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolComplexTool2(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ComplexTool2", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolComplexTool2(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolComplexTool2(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolComplexTool2(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ComplexTool2Input (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolComplexTool2Input(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ComplexTool2Input", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolComplexTool2Input(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolComplexTool2Input(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolComplexTool2Input(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ComplexTool2Output (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolComplexTool2Output(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ComplexTool2Output", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolComplexTool2Output(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolComplexTool2Output(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolComplexTool2Output(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::tool_router (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolToolRouter(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "tool_router", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolRouter(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolRouter(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolToolRouter(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ToolRoute (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolToolRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ToolRoute", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolRoute(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolToolRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::new (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolNew(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "new", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolNew(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolNew(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::new_dyn (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolNewDyn(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "new_dyn", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolNewDyn(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolNewDyn(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolNewDyn(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::name (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolName(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "name", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolName(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolName(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolName(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::IntoToolRoute (trait, file 784 LOC)
pub fn spec11_HandlerServerRouterToolIntoToolRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "trait", symbol_name: "IntoToolRoute", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolIntoToolRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolIntoToolRoute(): []const u8 {
    return "trait";
}

pub fn moduleOf_11_HandlerServerRouterToolIntoToolRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ToolAttrGenerateFunctionAdapter (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolToolAttrGenerateFunctionAdapter(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ToolAttrGenerateFunctionAdapter", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolAttrGenerateFunctionAdapter(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolAttrGenerateFunctionAdapter(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolToolAttrGenerateFunctionAdapter(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::CallToolHandlerExt (trait, file 784 LOC)
pub fn spec11_HandlerServerRouterToolCallToolHandlerExt(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "trait", symbol_name: "CallToolHandlerExt", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolCallToolHandlerExt(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolCallToolHandlerExt(): []const u8 {
    return "trait";
}

pub fn moduleOf_11_HandlerServerRouterToolCallToolHandlerExt(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::WithToolAttr (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolWithToolAttr(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "WithToolAttr", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolWithToolAttr(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolWithToolAttr(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolWithToolAttr(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::description (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolDescription(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "description", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolDescription(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolDescription(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolDescription(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::parameters (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolParameters(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "parameters", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolParameters(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolParameters(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolParameters(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::parameters_value (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolParametersValue(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "parameters_value", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolParametersValue(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolParametersValue(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolParametersValue(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::annotation (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolAnnotation(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "annotation", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolAnnotation(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolAnnotation(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolAnnotation(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::ToolRouter (struct, file 784 LOC)
pub fn spec11_HandlerServerRouterToolToolRouter_21(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "struct", symbol_name: "ToolRouter", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolRouter_21(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolRouter_21(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerRouterToolToolRouter_21(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::with_route (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolWithRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "with_route", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolWithRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolWithRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolWithRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::with_sync_tool (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolWithSyncTool(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "with_sync_tool", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolWithSyncTool(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolWithSyncTool(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolWithSyncTool(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::with_async_tool (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolWithAsyncTool(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "with_async_tool", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolWithAsyncTool(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolWithAsyncTool(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolWithAsyncTool(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::add_route (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolAddRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "add_route", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolAddRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolAddRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolAddRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::merge (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolMerge(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "merge", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolMerge(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolMerge(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolMerge(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::remove_route (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolRemoveRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "remove_route", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolRemoveRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolRemoveRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolRemoveRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::has_route (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolHasRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "has_route", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolHasRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolHasRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolHasRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::disable_route (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolDisableRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "disable_route", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolDisableRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolDisableRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolDisableRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::enable_route (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolEnableRoute(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "enable_route", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolEnableRoute(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolEnableRoute(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolEnableRoute(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::is_disabled (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolIsDisabled(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "is_disabled", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolIsDisabled(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolIsDisabled(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolIsDisabled(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::with_disabled (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolWithDisabled(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "with_disabled", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolWithDisabled(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolWithDisabled(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolWithDisabled(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::set_notifier (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolSetNotifier(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "set_notifier", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolSetNotifier(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolSetNotifier(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolSetNotifier(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::clear_notifier (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolClearNotifier(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "clear_notifier", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolClearNotifier(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolClearNotifier(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolClearNotifier(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::bind_peer_notifier (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolBindPeerNotifier(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "bind_peer_notifier", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolBindPeerNotifier(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolBindPeerNotifier(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolBindPeerNotifier(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::list_all (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolListAll(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "list_all", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolListAll(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolListAll(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolListAll(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool::get (fn, file 784 LOC)
pub fn spec11_HandlerServerRouterToolGet(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool", item_kind: "fn", symbol_name: "get", upstream_file_loc: 784, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolGet(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolGet(): []const u8 {
    return "fn";
}

pub fn moduleOf_11_HandlerServerRouterToolGet(): []const u8 {
    return "handler.server.router.tool";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool.tool_traits::ToolBase (trait, file 339 LOC)
pub fn spec11_HandlerServerRouterToolToolTraitsToolBase(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool.tool_traits", item_kind: "trait", symbol_name: "ToolBase", upstream_file_loc: 339, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolTraitsToolBase(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolTraitsToolBase(): []const u8 {
    return "trait";
}

pub fn moduleOf_11_HandlerServerRouterToolToolTraitsToolBase(): []const u8 {
    return "handler.server.router.tool.tool_traits";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool.tool_traits::SyncTool (trait, file 339 LOC)
pub fn spec11_HandlerServerRouterToolToolTraitsSyncTool(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool.tool_traits", item_kind: "trait", symbol_name: "SyncTool", upstream_file_loc: 339, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolTraitsSyncTool(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolTraitsSyncTool(): []const u8 {
    return "trait";
}

pub fn moduleOf_11_HandlerServerRouterToolToolTraitsSyncTool(): []const u8 {
    return "handler.server.router.tool.tool_traits";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.router.tool.tool_traits::AsyncTool (trait, file 339 LOC)
pub fn spec11_HandlerServerRouterToolToolTraitsAsyncTool(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.router.tool.tool_traits", item_kind: "trait", symbol_name: "AsyncTool", upstream_file_loc: 339, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerRouterToolToolTraitsAsyncTool(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerRouterToolToolTraitsAsyncTool(): []const u8 {
    return "trait";
}

pub fn moduleOf_11_HandlerServerRouterToolToolTraitsAsyncTool(): []const u8 {
    return "handler.server.router.tool.tool_traits";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.wrapper.json::Json (struct, file 48 LOC)
pub fn spec11_HandlerServerWrapperJsonJson(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.wrapper.json", item_kind: "struct", symbol_name: "Json", upstream_file_loc: 48, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerWrapperJsonJson(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerWrapperJsonJson(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerWrapperJsonJson(): []const u8 {
    return "handler.server.wrapper.json";
}

// Upstream crates.io/rmcp@3.13.0 handler.server.wrapper.parameters::Parameters (struct, file 56 LOC)
pub fn spec11_HandlerServerWrapperParametersParameters(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "handler.server.wrapper.parameters", item_kind: "struct", symbol_name: "Parameters", upstream_file_loc: 56, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_HandlerServerWrapperParametersParameters(): bool {
    return true;
}

pub fn kindOf_11_HandlerServerWrapperParametersParameters(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_HandlerServerWrapperParametersParameters(): []const u8 {
    return "handler.server.wrapper.parameters";
}

// Upstream crates.io/rmcp@3.13.0 model.annotated::Annotations (struct, file 141 LOC)
pub fn spec11_ModelAnnotatedAnnotations(): RmcpSpec11Entry {
    return RmcpSpec11Entry { module_path: "model.annotated", item_kind: "struct", symbol_name: "Annotations", upstream_file_loc: 141, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_11_ModelAnnotatedAnnotations(): bool {
    return true;
}

pub fn kindOf_11_ModelAnnotatedAnnotations(): []const u8 {
    return "struct";
}

pub fn moduleOf_11_ModelAnnotatedAnnotations(): []const u8 {
    return "model.annotated";
}

pub const RMCP_SPEC_11_COUNT: usize = 44;

pub fn lookupRmcpSpec11(qualified: []const u8): (RmcpSpec11Entry)? {
    if (std.mem.eql(u8, qualified, "handler.server.router.prompt::list_all")) { return spec11_HandlerServerRouterPromptListAll(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::MyCustomError")) { return spec11_HandlerServerRouterToolMyCustomError(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ComplexTool1")) { return spec11_HandlerServerRouterToolComplexTool1(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ComplexTool1Input")) { return spec11_HandlerServerRouterToolComplexTool1Input(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ComplexTool1Output")) { return spec11_HandlerServerRouterToolComplexTool1Output(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ComplexTool2")) { return spec11_HandlerServerRouterToolComplexTool2(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ComplexTool2Input")) { return spec11_HandlerServerRouterToolComplexTool2Input(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ComplexTool2Output")) { return spec11_HandlerServerRouterToolComplexTool2Output(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::tool_router")) { return spec11_HandlerServerRouterToolToolRouter(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ToolRoute")) { return spec11_HandlerServerRouterToolToolRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::new")) { return spec11_HandlerServerRouterToolNew(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::new_dyn")) { return spec11_HandlerServerRouterToolNewDyn(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::name")) { return spec11_HandlerServerRouterToolName(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::IntoToolRoute")) { return spec11_HandlerServerRouterToolIntoToolRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ToolAttrGenerateFunctionAdapter")) { return spec11_HandlerServerRouterToolToolAttrGenerateFunctionAdapter(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::CallToolHandlerExt")) { return spec11_HandlerServerRouterToolCallToolHandlerExt(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::WithToolAttr")) { return spec11_HandlerServerRouterToolWithToolAttr(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::description")) { return spec11_HandlerServerRouterToolDescription(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::parameters")) { return spec11_HandlerServerRouterToolParameters(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::parameters_value")) { return spec11_HandlerServerRouterToolParametersValue(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::annotation")) { return spec11_HandlerServerRouterToolAnnotation(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::ToolRouter")) { return spec11_HandlerServerRouterToolToolRouter_21(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::with_route")) { return spec11_HandlerServerRouterToolWithRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::with_sync_tool")) { return spec11_HandlerServerRouterToolWithSyncTool(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::with_async_tool")) { return spec11_HandlerServerRouterToolWithAsyncTool(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::add_route")) { return spec11_HandlerServerRouterToolAddRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::merge")) { return spec11_HandlerServerRouterToolMerge(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::remove_route")) { return spec11_HandlerServerRouterToolRemoveRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::has_route")) { return spec11_HandlerServerRouterToolHasRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::disable_route")) { return spec11_HandlerServerRouterToolDisableRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::enable_route")) { return spec11_HandlerServerRouterToolEnableRoute(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::is_disabled")) { return spec11_HandlerServerRouterToolIsDisabled(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::with_disabled")) { return spec11_HandlerServerRouterToolWithDisabled(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::set_notifier")) { return spec11_HandlerServerRouterToolSetNotifier(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::clear_notifier")) { return spec11_HandlerServerRouterToolClearNotifier(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::bind_peer_notifier")) { return spec11_HandlerServerRouterToolBindPeerNotifier(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::list_all")) { return spec11_HandlerServerRouterToolListAll(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool::get")) { return spec11_HandlerServerRouterToolGet(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool.tool_traits::ToolBase")) { return spec11_HandlerServerRouterToolToolTraitsToolBase(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool.tool_traits::SyncTool")) { return spec11_HandlerServerRouterToolToolTraitsSyncTool(); }
    if (std.mem.eql(u8, qualified, "handler.server.router.tool.tool_traits::AsyncTool")) { return spec11_HandlerServerRouterToolToolTraitsAsyncTool(); }
    if (std.mem.eql(u8, qualified, "handler.server.wrapper.json::Json")) { return spec11_HandlerServerWrapperJsonJson(); }
    if (std.mem.eql(u8, qualified, "handler.server.wrapper.parameters::Parameters")) { return spec11_HandlerServerWrapperParametersParameters(); }
    if (std.mem.eql(u8, qualified, "model.annotated::Annotations")) { return spec11_ModelAnnotatedAnnotations(); }
    return null;
}
