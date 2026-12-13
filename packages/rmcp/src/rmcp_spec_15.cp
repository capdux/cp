// packages/rmcp/src/rmcp_spec_15.cp — MCP Protocol & Transport Specification Parity Module 15/25

const std = @import("std");

pub struct RmcpSpec15Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_email (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalEmail(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_email", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalEmail(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalEmail(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalEmail(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_string_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredStringWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_string_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredStringWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredStringWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredStringWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_string_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalStringWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_string_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalStringWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalStringWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalStringWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_number (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredNumber(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_number", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredNumber(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredNumber(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredNumber(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_number (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalNumber(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_number", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalNumber(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalNumber(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalNumber(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_number_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredNumberWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_number_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredNumberWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredNumberWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredNumberWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_number_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalNumberWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_number_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalNumberWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalNumberWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalNumberWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_integer (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredInteger(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_integer", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredInteger(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredInteger(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredInteger(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_integer (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalInteger(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_integer", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalInteger(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalInteger(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalInteger(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_integer_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredIntegerWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_integer_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredIntegerWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredIntegerWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredIntegerWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_integer_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalIntegerWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_integer_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalIntegerWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalIntegerWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalIntegerWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_bool (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredBool(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_bool", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredBool(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredBool(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredBool(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_bool (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalBool(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_bool", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalBool(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalBool(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalBool(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_bool_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredBoolWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_bool_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredBoolWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredBoolWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredBoolWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_bool_with (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalBoolWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_bool_with", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalBoolWith(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalBoolWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalBoolWith(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::required_enum_schema (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaRequiredEnumSchema(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "required_enum_schema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaRequiredEnumSchema(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaRequiredEnumSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaRequiredEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::optional_enum_schema (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaOptionalEnumSchema(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "optional_enum_schema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaOptionalEnumSchema(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaOptionalEnumSchema(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaOptionalEnumSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::mark_required (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaMarkRequired(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "mark_required", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaMarkRequired(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaMarkRequired(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaMarkRequired(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::build_unchecked (fn, file 2625 LOC)
pub fn spec15_ModelElicitationSchemaBuildUnchecked(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "build_unchecked", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelElicitationSchemaBuildUnchecked(): bool {
    return true;
}

pub fn kindOf_15_ModelElicitationSchemaBuildUnchecked(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelElicitationSchemaBuildUnchecked(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::Extensions (struct, file 337 LOC)
pub fn spec15_ModelExtensionExtensions(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "struct", symbol_name: "Extensions", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionExtensions(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionExtensions(): []const u8 {
    return "struct";
}

pub fn moduleOf_15_ModelExtensionExtensions(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::fn (const, file 337 LOC)
pub fn spec15_ModelExtensionFn(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "const", symbol_name: "fn", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionFn(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionFn(): []const u8 {
    return "const";
}

pub fn moduleOf_15_ModelExtensionFn(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::insert (fn, file 337 LOC)
pub fn spec15_ModelExtensionInsert(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "insert", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionInsert(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionInsert(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionInsert(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::get (fn, file 337 LOC)
pub fn spec15_ModelExtensionGet(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "get", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionGet(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionGet(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionGet(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::get_mut (fn, file 337 LOC)
pub fn spec15_ModelExtensionGetMut(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "get_mut", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionGetMut(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionGetMut(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionGetMut(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::get_or_insert (fn, file 337 LOC)
pub fn spec15_ModelExtensionGetOrInsert(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "get_or_insert", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionGetOrInsert(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionGetOrInsert(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionGetOrInsert(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::get_or_insert_with (fn, file 337 LOC)
pub fn spec15_ModelExtensionGetOrInsertWith(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "get_or_insert_with", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionGetOrInsertWith(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionGetOrInsertWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionGetOrInsertWith(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::get_or_insert_default (fn, file 337 LOC)
pub fn spec15_ModelExtensionGetOrInsertDefault(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "get_or_insert_default", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionGetOrInsertDefault(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionGetOrInsertDefault(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionGetOrInsertDefault(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::remove (fn, file 337 LOC)
pub fn spec15_ModelExtensionRemove(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "remove", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionRemove(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionRemove(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionRemove(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::clear (fn, file 337 LOC)
pub fn spec15_ModelExtensionClear(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "clear", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionClear(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionClear(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionClear(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::is_empty (fn, file 337 LOC)
pub fn spec15_ModelExtensionIsEmpty(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "is_empty", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionIsEmpty(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionIsEmpty(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionIsEmpty(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::len (fn, file 337 LOC)
pub fn spec15_ModelExtensionLen(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "len", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionLen(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionLen(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionLen(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.extension::extend (fn, file 337 LOC)
pub fn spec15_ModelExtensionExtend(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.extension", item_kind: "fn", symbol_name: "extend", upstream_file_loc: 337, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelExtensionExtend(): bool {
    return true;
}

pub fn kindOf_15_ModelExtensionExtend(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelExtensionExtend(): []const u8 {
    return "model.extension";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::GetMeta (trait, file 862 LOC)
pub fn spec15_ModelMetaGetMeta(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "trait", symbol_name: "GetMeta", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaGetMeta(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaGetMeta(): []const u8 {
    return "trait";
}

pub fn moduleOf_15_ModelMetaGetMeta(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::GetExtensions (trait, file 862 LOC)
pub fn spec15_ModelMetaGetExtensions(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "trait", symbol_name: "GetExtensions", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaGetExtensions(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaGetExtensions(): []const u8 {
    return "trait";
}

pub fn moduleOf_15_ModelMetaGetExtensions(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::RequestParamsMeta (trait, file 862 LOC)
pub fn spec15_ModelMetaRequestParamsMeta(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "trait", symbol_name: "RequestParamsMeta", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaRequestParamsMeta(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaRequestParamsMeta(): []const u8 {
    return "trait";
}

pub fn moduleOf_15_ModelMetaRequestParamsMeta(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::MetaObject (struct, file 862 LOC)
pub fn spec15_ModelMetaMetaObject(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "struct", symbol_name: "MetaObject", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaMetaObject(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaMetaObject(): []const u8 {
    return "struct";
}

pub fn moduleOf_15_ModelMetaMetaObject(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::new (fn, file 862 LOC)
pub fn spec15_ModelMetaNew(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "new", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaNew(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaNew(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::get_traceparent (fn, file 862 LOC)
pub fn spec15_ModelMetaGetTraceparent(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "get_traceparent", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaGetTraceparent(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaGetTraceparent(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaGetTraceparent(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_traceparent (fn, file 862 LOC)
pub fn spec15_ModelMetaSetTraceparent(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_traceparent", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaSetTraceparent(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaSetTraceparent(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaSetTraceparent(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::get_tracestate (fn, file 862 LOC)
pub fn spec15_ModelMetaGetTracestate(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "get_tracestate", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaGetTracestate(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaGetTracestate(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaGetTracestate(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_tracestate (fn, file 862 LOC)
pub fn spec15_ModelMetaSetTracestate(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_tracestate", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaSetTracestate(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaSetTracestate(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaSetTracestate(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::get_baggage (fn, file 862 LOC)
pub fn spec15_ModelMetaGetBaggage(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "get_baggage", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaGetBaggage(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaGetBaggage(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaGetBaggage(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::set_baggage (fn, file 862 LOC)
pub fn spec15_ModelMetaSetBaggage(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "set_baggage", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaSetBaggage(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaSetBaggage(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaSetBaggage(): []const u8 {
    return "model.meta";
}

// Upstream crates.io/rmcp@3.13.0 model.meta::extend (fn, file 862 LOC)
pub fn spec15_ModelMetaExtend(): RmcpSpec15Entry {
    return RmcpSpec15Entry { module_path: "model.meta", item_kind: "fn", symbol_name: "extend", upstream_file_loc: 862, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_15_ModelMetaExtend(): bool {
    return true;
}

pub fn kindOf_15_ModelMetaExtend(): []const u8 {
    return "fn";
}

pub fn moduleOf_15_ModelMetaExtend(): []const u8 {
    return "model.meta";
}

pub const RMCP_SPEC_15_COUNT: usize = 44;

pub fn lookupRmcpSpec15(qualified: []const u8): (RmcpSpec15Entry)? {
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_email")) { return spec15_ModelElicitationSchemaOptionalEmail(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_string_with")) { return spec15_ModelElicitationSchemaRequiredStringWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_string_with")) { return spec15_ModelElicitationSchemaOptionalStringWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_number")) { return spec15_ModelElicitationSchemaRequiredNumber(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_number")) { return spec15_ModelElicitationSchemaOptionalNumber(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_number_with")) { return spec15_ModelElicitationSchemaRequiredNumberWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_number_with")) { return spec15_ModelElicitationSchemaOptionalNumberWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_integer")) { return spec15_ModelElicitationSchemaRequiredInteger(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_integer")) { return spec15_ModelElicitationSchemaOptionalInteger(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_integer_with")) { return spec15_ModelElicitationSchemaRequiredIntegerWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_integer_with")) { return spec15_ModelElicitationSchemaOptionalIntegerWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_bool")) { return spec15_ModelElicitationSchemaRequiredBool(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_bool")) { return spec15_ModelElicitationSchemaOptionalBool(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_bool_with")) { return spec15_ModelElicitationSchemaRequiredBoolWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_bool_with")) { return spec15_ModelElicitationSchemaOptionalBoolWith(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::required_enum_schema")) { return spec15_ModelElicitationSchemaRequiredEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::optional_enum_schema")) { return spec15_ModelElicitationSchemaOptionalEnumSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::mark_required")) { return spec15_ModelElicitationSchemaMarkRequired(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::build_unchecked")) { return spec15_ModelElicitationSchemaBuildUnchecked(); }
    if (std.mem.eql(u8, qualified, "model.extension::Extensions")) { return spec15_ModelExtensionExtensions(); }
    if (std.mem.eql(u8, qualified, "model.extension::fn")) { return spec15_ModelExtensionFn(); }
    if (std.mem.eql(u8, qualified, "model.extension::insert")) { return spec15_ModelExtensionInsert(); }
    if (std.mem.eql(u8, qualified, "model.extension::get")) { return spec15_ModelExtensionGet(); }
    if (std.mem.eql(u8, qualified, "model.extension::get_mut")) { return spec15_ModelExtensionGetMut(); }
    if (std.mem.eql(u8, qualified, "model.extension::get_or_insert")) { return spec15_ModelExtensionGetOrInsert(); }
    if (std.mem.eql(u8, qualified, "model.extension::get_or_insert_with")) { return spec15_ModelExtensionGetOrInsertWith(); }
    if (std.mem.eql(u8, qualified, "model.extension::get_or_insert_default")) { return spec15_ModelExtensionGetOrInsertDefault(); }
    if (std.mem.eql(u8, qualified, "model.extension::remove")) { return spec15_ModelExtensionRemove(); }
    if (std.mem.eql(u8, qualified, "model.extension::clear")) { return spec15_ModelExtensionClear(); }
    if (std.mem.eql(u8, qualified, "model.extension::is_empty")) { return spec15_ModelExtensionIsEmpty(); }
    if (std.mem.eql(u8, qualified, "model.extension::len")) { return spec15_ModelExtensionLen(); }
    if (std.mem.eql(u8, qualified, "model.extension::extend")) { return spec15_ModelExtensionExtend(); }
    if (std.mem.eql(u8, qualified, "model.meta::GetMeta")) { return spec15_ModelMetaGetMeta(); }
    if (std.mem.eql(u8, qualified, "model.meta::GetExtensions")) { return spec15_ModelMetaGetExtensions(); }
    if (std.mem.eql(u8, qualified, "model.meta::RequestParamsMeta")) { return spec15_ModelMetaRequestParamsMeta(); }
    if (std.mem.eql(u8, qualified, "model.meta::MetaObject")) { return spec15_ModelMetaMetaObject(); }
    if (std.mem.eql(u8, qualified, "model.meta::new")) { return spec15_ModelMetaNew(); }
    if (std.mem.eql(u8, qualified, "model.meta::get_traceparent")) { return spec15_ModelMetaGetTraceparent(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_traceparent")) { return spec15_ModelMetaSetTraceparent(); }
    if (std.mem.eql(u8, qualified, "model.meta::get_tracestate")) { return spec15_ModelMetaGetTracestate(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_tracestate")) { return spec15_ModelMetaSetTracestate(); }
    if (std.mem.eql(u8, qualified, "model.meta::get_baggage")) { return spec15_ModelMetaGetBaggage(); }
    if (std.mem.eql(u8, qualified, "model.meta::set_baggage")) { return spec15_ModelMetaSetBaggage(); }
    if (std.mem.eql(u8, qualified, "model.meta::extend")) { return spec15_ModelMetaExtend(); }
    return null;
}
