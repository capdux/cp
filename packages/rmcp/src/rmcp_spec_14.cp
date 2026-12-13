// packages/rmcp/src/rmcp_spec_14.cp — MCP Protocol & Transport Specification Parity Module 14/25

const std = @import("std");

pub struct RmcpSpec14Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::LegacyEnumSchema (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaLegacyEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "LegacyEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaLegacyEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaLegacyEnumSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaLegacyEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::UntitledSingleSelectEnumSchema (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaUntitledSingleSelectEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "UntitledSingleSelectEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaUntitledSingleSelectEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaUntitledSingleSelectEnumSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaUntitledSingleSelectEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::TitledSingleSelectEnumSchema (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaTitledSingleSelectEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "TitledSingleSelectEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaTitledSingleSelectEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaTitledSingleSelectEnumSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaTitledSingleSelectEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::SingleSelectEnumSchema (enum, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaSingleSelectEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "enum", symbol_name: "SingleSelectEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaSingleSelectEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaSingleSelectEnumSchema(): []const u8 {
    return "enum";
}

pub fn moduleOf_14_ModelElicitationSchemaSingleSelectEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::UntitledItems (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaUntitledItems(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "UntitledItems", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaUntitledItems(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaUntitledItems(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaUntitledItems(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::TitledItems (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaTitledItems(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "TitledItems", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaTitledItems(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaTitledItems(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaTitledItems(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::UntitledMultiSelectEnumSchema (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaUntitledMultiSelectEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "UntitledMultiSelectEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaUntitledMultiSelectEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaUntitledMultiSelectEnumSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaUntitledMultiSelectEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::TitledMultiSelectEnumSchema (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaTitledMultiSelectEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "TitledMultiSelectEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaTitledMultiSelectEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaTitledMultiSelectEnumSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaTitledMultiSelectEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_title (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaWithTitle(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_title", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaWithTitle(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaWithTitle(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaWithTitle(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_description (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaWithDescription(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_description", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaWithDescription(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaWithDescription(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaWithDescription(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_min_items (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaWithMinItems(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_min_items", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaWithMinItems(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaWithMinItems(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaWithMinItems(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_max_items (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaWithMaxItems(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_max_items", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaWithMaxItems(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaWithMaxItems(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaWithMaxItems(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::MultiSelectEnumSchema (enum, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaMultiSelectEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "enum", symbol_name: "MultiSelectEnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaMultiSelectEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaMultiSelectEnumSchema(): []const u8 {
    return "enum";
}

pub fn moduleOf_14_ModelElicitationSchemaMultiSelectEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::EnumSchema (enum, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaEnumSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "enum", symbol_name: "EnumSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaEnumSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaEnumSchema(): []const u8 {
    return "enum";
}

pub fn moduleOf_14_ModelElicitationSchemaEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::SingleSelect (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaSingleSelect(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "SingleSelect", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaSingleSelect(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaSingleSelect(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaSingleSelect(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::MultiSelect (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaMultiSelect(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "MultiSelect", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaMultiSelect(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaMultiSelect(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaMultiSelect(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::EnumSchemaBuilder (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaEnumSchemaBuilder(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "EnumSchemaBuilder", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaEnumSchemaBuilder(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaEnumSchemaBuilder(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaEnumSchemaBuilder(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::untitled (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaUntitled(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "untitled", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaUntitled(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaUntitled(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaUntitled(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::enum_titles (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaEnumTitles(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "enum_titles", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaEnumTitles(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaEnumTitles(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaEnumTitles(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::multiselect (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaMultiselect(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "multiselect", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaMultiselect(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaMultiselect(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaMultiselect(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::build (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaBuild(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "build", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaBuild(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaBuild(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaBuild(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::single_select (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaSingleSelect_21(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "single_select", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaSingleSelect_21(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaSingleSelect_21(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaSingleSelect_21(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::min_items (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaMinItems(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "min_items", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaMinItems(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaMinItems(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaMinItems(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::max_items (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaMaxItems(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "max_items", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaMaxItems(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaMaxItems(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaMaxItems(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::builder (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaBuilder(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "builder", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaBuilder(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaBuilder(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaBuilder(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::ElicitationSchema (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaElicitationSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "ElicitationSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaElicitationSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaElicitationSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaElicitationSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::from_json_schema (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaFromJsonSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "from_json_schema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaFromJsonSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaFromJsonSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaFromJsonSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::from_type (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaFromType(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "from_type", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaFromType(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaFromType(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaFromType(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_required (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaWithRequired(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_required", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaWithRequired(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaWithRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaWithRequired(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_schema (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaWithSchema(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_schema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaWithSchema(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaWithSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaWithSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::ElicitationSchemaBuilder (struct, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaElicitationSchemaBuilder(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "ElicitationSchemaBuilder", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaElicitationSchemaBuilder(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaElicitationSchemaBuilder(): []const u8 {
    return "struct";
}

pub fn moduleOf_14_ModelElicitationSchemaElicitationSchemaBuilder(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::string_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaStringProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "string_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaStringProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaStringProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaStringProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_string_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredStringProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_string_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredStringProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredStringProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredStringProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::number_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaNumberProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "number_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaNumberProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaNumberProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaNumberProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_number_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredNumberProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_number_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredNumberProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredNumberProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredNumberProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::integer_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaIntegerProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "integer_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaIntegerProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaIntegerProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaIntegerProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_integer_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredIntegerProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_integer_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredIntegerProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredIntegerProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredIntegerProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::bool_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaBoolProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "bool_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaBoolProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaBoolProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaBoolProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_bool_property (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredBoolProperty(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_bool_property", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredBoolProperty(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredBoolProperty(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredBoolProperty(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_string (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredString(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_string", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredString(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredString(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredString(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_string (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaOptionalString(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_string", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaOptionalString(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaOptionalString(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaOptionalString(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_email (fn, file 2625 LOC)
pub fn spec14_ModelElicitationSchemaRequiredEmail(): RmcpSpec14Entry {
    return RmcpSpec14Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_email", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_14_ModelElicitationSchemaRequiredEmail(): bool {
    return true;
}

pub fn kindOf_14_ModelElicitationSchemaRequiredEmail(): []const u8 {
    return "fn";
}

pub fn moduleOf_14_ModelElicitationSchemaRequiredEmail(): []const u8 {
    return "model.elicitation_schema";
}

pub const RMCP_SPEC_14_COUNT: usize = 44;

pub fn lookupRmcpSpec14(qualified: []const u8): (RmcpSpec14Entry)? {
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::LegacyEnumSchema")) { return spec14_ModelElicitationSchemaLegacyEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::UntitledSingleSelectEnumSchema")) { return spec14_ModelElicitationSchemaUntitledSingleSelectEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::TitledSingleSelectEnumSchema")) { return spec14_ModelElicitationSchemaTitledSingleSelectEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::SingleSelectEnumSchema")) { return spec14_ModelElicitationSchemaSingleSelectEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::UntitledItems")) { return spec14_ModelElicitationSchemaUntitledItems(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::TitledItems")) { return spec14_ModelElicitationSchemaTitledItems(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::UntitledMultiSelectEnumSchema")) { return spec14_ModelElicitationSchemaUntitledMultiSelectEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::TitledMultiSelectEnumSchema")) { return spec14_ModelElicitationSchemaTitledMultiSelectEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_title")) { return spec14_ModelElicitationSchemaWithTitle(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_description")) { return spec14_ModelElicitationSchemaWithDescription(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_min_items")) { return spec14_ModelElicitationSchemaWithMinItems(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_max_items")) { return spec14_ModelElicitationSchemaWithMaxItems(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::MultiSelectEnumSchema")) { return spec14_ModelElicitationSchemaMultiSelectEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::EnumSchema")) { return spec14_ModelElicitationSchemaEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::SingleSelect")) { return spec14_ModelElicitationSchemaSingleSelect(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::MultiSelect")) { return spec14_ModelElicitationSchemaMultiSelect(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::EnumSchemaBuilder")) { return spec14_ModelElicitationSchemaEnumSchemaBuilder(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::untitled")) { return spec14_ModelElicitationSchemaUntitled(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::enum_titles")) { return spec14_ModelElicitationSchemaEnumTitles(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::multiselect")) { return spec14_ModelElicitationSchemaMultiselect(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::build")) { return spec14_ModelElicitationSchemaBuild(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::single_select")) { return spec14_ModelElicitationSchemaSingleSelect_21(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::min_items")) { return spec14_ModelElicitationSchemaMinItems(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::max_items")) { return spec14_ModelElicitationSchemaMaxItems(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::builder")) { return spec14_ModelElicitationSchemaBuilder(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::ElicitationSchema")) { return spec14_ModelElicitationSchemaElicitationSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::from_json_schema")) { return spec14_ModelElicitationSchemaFromJsonSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::from_type")) { return spec14_ModelElicitationSchemaFromType(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_required")) { return spec14_ModelElicitationSchemaWithRequired(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_schema")) { return spec14_ModelElicitationSchemaWithSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::ElicitationSchemaBuilder")) { return spec14_ModelElicitationSchemaElicitationSchemaBuilder(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::property")) { return spec14_ModelElicitationSchemaProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_property")) { return spec14_ModelElicitationSchemaRequiredProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::string_property")) { return spec14_ModelElicitationSchemaStringProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_string_property")) { return spec14_ModelElicitationSchemaRequiredStringProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::number_property")) { return spec14_ModelElicitationSchemaNumberProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_number_property")) { return spec14_ModelElicitationSchemaRequiredNumberProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::integer_property")) { return spec14_ModelElicitationSchemaIntegerProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_integer_property")) { return spec14_ModelElicitationSchemaRequiredIntegerProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::bool_property")) { return spec14_ModelElicitationSchemaBoolProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_bool_property")) { return spec14_ModelElicitationSchemaRequiredBoolProperty(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_string")) { return spec14_ModelElicitationSchemaRequiredString(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_string")) { return spec14_ModelElicitationSchemaOptionalString(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_email")) { return spec14_ModelElicitationSchemaRequiredEmail(); }
    return null;
}
