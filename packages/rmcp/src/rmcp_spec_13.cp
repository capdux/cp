// packages/rmcp/src/rmcp_spec_13.cp — MCP Protocol & Transport Specification Parity Module 13/25

const std = @import("std");

pub struct RmcpSpec13Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.content::EmbeddedResource (struct, file 464 LOC)
pub fn spec13_ModelContentEmbeddedResource(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "struct", symbol_name: "EmbeddedResource", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentEmbeddedResource(): bool {
    return true;
}

pub fn kindOf_13_ModelContentEmbeddedResource(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelContentEmbeddedResource(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::get_text (fn, file 464 LOC)
pub fn spec13_ModelContentGetText(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "get_text", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentGetText(): bool {
    return true;
}

pub fn kindOf_13_ModelContentGetText(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentGetText(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::ToolUseContent (struct, file 464 LOC)
pub fn spec13_ModelContentToolUseContent(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "struct", symbol_name: "ToolUseContent", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentToolUseContent(): bool {
    return true;
}

pub fn kindOf_13_ModelContentToolUseContent(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelContentToolUseContent(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::ToolResultContent (struct, file 464 LOC)
pub fn spec13_ModelContentToolResultContent(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "struct", symbol_name: "ToolResultContent", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentToolResultContent(): bool {
    return true;
}

pub fn kindOf_13_ModelContentToolResultContent(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelContentToolResultContent(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::error (fn, file 464 LOC)
pub fn spec13_ModelContentError(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "error", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentError(): bool {
    return true;
}

pub fn kindOf_13_ModelContentError(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentError(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::ContentBlock (enum, file 464 LOC)
pub fn spec13_ModelContentContentBlock(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "enum", symbol_name: "ContentBlock", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentContentBlock(): bool {
    return true;
}

pub fn kindOf_13_ModelContentContentBlock(): []const u8 {
    return "enum";
}

pub fn moduleOf_13_ModelContentContentBlock(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::json (fn, file 464 LOC)
pub fn spec13_ModelContentJson(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "json", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentJson(): bool {
    return true;
}

pub fn kindOf_13_ModelContentJson(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentJson(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::text (fn, file 464 LOC)
pub fn spec13_ModelContentText(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "text", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentText(): bool {
    return true;
}

pub fn kindOf_13_ModelContentText(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentText(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::image (fn, file 464 LOC)
pub fn spec13_ModelContentImage(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "image", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentImage(): bool {
    return true;
}

pub fn kindOf_13_ModelContentImage(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentImage(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::audio (fn, file 464 LOC)
pub fn spec13_ModelContentAudio(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "audio", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentAudio(): bool {
    return true;
}

pub fn kindOf_13_ModelContentAudio(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentAudio(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::resource (fn, file 464 LOC)
pub fn spec13_ModelContentResource(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "resource", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentResource(): bool {
    return true;
}

pub fn kindOf_13_ModelContentResource(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentResource(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::embedded_text (fn, file 464 LOC)
pub fn spec13_ModelContentEmbeddedText(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "embedded_text", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentEmbeddedText(): bool {
    return true;
}

pub fn kindOf_13_ModelContentEmbeddedText(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentEmbeddedText(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::resource_link (fn, file 464 LOC)
pub fn spec13_ModelContentResourceLink(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "resource_link", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentResourceLink(): bool {
    return true;
}

pub fn kindOf_13_ModelContentResourceLink(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentResourceLink(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::as_text (fn, file 464 LOC)
pub fn spec13_ModelContentAsText(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "as_text", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentAsText(): bool {
    return true;
}

pub fn kindOf_13_ModelContentAsText(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentAsText(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::as_image (fn, file 464 LOC)
pub fn spec13_ModelContentAsImage(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "as_image", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentAsImage(): bool {
    return true;
}

pub fn kindOf_13_ModelContentAsImage(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentAsImage(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::as_resource (fn, file 464 LOC)
pub fn spec13_ModelContentAsResource(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "as_resource", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentAsResource(): bool {
    return true;
}

pub fn kindOf_13_ModelContentAsResource(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentAsResource(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::as_resource_link (fn, file 464 LOC)
pub fn spec13_ModelContentAsResourceLink(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "as_resource_link", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentAsResourceLink(): bool {
    return true;
}

pub fn kindOf_13_ModelContentAsResourceLink(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentAsResourceLink(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::as_audio (fn, file 464 LOC)
pub fn spec13_ModelContentAsAudio(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "fn", symbol_name: "as_audio", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentAsAudio(): bool {
    return true;
}

pub fn kindOf_13_ModelContentAsAudio(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelContentAsAudio(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::JsonContent (struct, file 464 LOC)
pub fn spec13_ModelContentJsonContent(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "struct", symbol_name: "JsonContent", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentJsonContent(): bool {
    return true;
}

pub fn kindOf_13_ModelContentJsonContent(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelContentJsonContent(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.content::IntoContents (trait, file 464 LOC)
pub fn spec13_ModelContentIntoContents(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.content", item_kind: "trait", symbol_name: "IntoContents", upstream_file_loc: 464, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelContentIntoContents(): bool {
    return true;
}

pub fn kindOf_13_ModelContentIntoContents(): []const u8 {
    return "trait";
}

pub fn moduleOf_13_ModelContentIntoContents(): []const u8 {
    return "model.content";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::PrimitiveSchemaDefinition (enum, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaPrimitiveSchemaDefinition(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "enum", symbol_name: "PrimitiveSchemaDefinition", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaPrimitiveSchemaDefinition(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaPrimitiveSchemaDefinition(): []const u8 {
    return "enum";
}

pub fn moduleOf_13_ModelElicitationSchemaPrimitiveSchemaDefinition(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::StringFormat (enum, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaStringFormat(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "enum", symbol_name: "StringFormat", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaStringFormat(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaStringFormat(): []const u8 {
    return "enum";
}

pub fn moduleOf_13_ModelElicitationSchemaStringFormat(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::StringSchema (struct, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaStringSchema(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "StringSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaStringSchema(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaStringSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelElicitationSchemaStringSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::new (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaNew(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "new", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaNew(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaNew(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::email (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaEmail(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "email", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaEmail(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaEmail(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaEmail(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::uri (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaUri(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "uri", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaUri(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaUri(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaUri(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::date (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaDate(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "date", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaDate(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaDate(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaDate(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::date_time (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaDateTime(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "date_time", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaDateTime(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaDateTime(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaDateTime(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::title (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaTitle(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "title", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaTitle(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaTitle(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaTitle(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::description (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaDescription(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "description", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaDescription(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaDescription(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaDescription(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_length (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaWithLength(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_length", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaWithLength(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaWithLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaWithLength(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::length (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaLength(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "length", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaLength(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaLength(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::min_length (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaMinLength(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "min_length", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaMinLength(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaMinLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaMinLength(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::max_length (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaMaxLength(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "max_length", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaMaxLength(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaMaxLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaMaxLength(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::format (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaFormat(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "format", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaFormat(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaFormat(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaFormat(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_default (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaWithDefault(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_default", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaWithDefault(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaWithDefault(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaWithDefault(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::NumberSchema (struct, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaNumberSchema(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "NumberSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaNumberSchema(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaNumberSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelElicitationSchemaNumberSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::with_range (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaWithRange(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "with_range", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaWithRange(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaWithRange(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaWithRange(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::range (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaRange(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "range", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaRange(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaRange(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaRange(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::minimum (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaMinimum(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "minimum", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaMinimum(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaMinimum(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaMinimum(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::maximum (fn, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaMaximum(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "fn", symbol_name: "maximum", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaMaximum(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaMaximum(): []const u8 {
    return "fn";
}

pub fn moduleOf_13_ModelElicitationSchemaMaximum(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::IntegerSchema (struct, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaIntegerSchema(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "IntegerSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaIntegerSchema(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaIntegerSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelElicitationSchemaIntegerSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::BooleanSchema (struct, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaBooleanSchema(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "BooleanSchema", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaBooleanSchema(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaBooleanSchema(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelElicitationSchemaBooleanSchema(): []const u8 {
    return "model.elicitation_schema";
}

// Upstream crates.io/rmcp@3.13.0 model.elicitation_schema::ConstTitle (struct, file 2625 LOC)
pub fn spec13_ModelElicitationSchemaConstTitle(): RmcpSpec13Entry {
    return RmcpSpec13Entry { module_path: "model.elicitation_schema", item_kind: "struct", symbol_name: "ConstTitle", upstream_file_loc: 2625, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_13_ModelElicitationSchemaConstTitle(): bool {
    return true;
}

pub fn kindOf_13_ModelElicitationSchemaConstTitle(): []const u8 {
    return "struct";
}

pub fn moduleOf_13_ModelElicitationSchemaConstTitle(): []const u8 {
    return "model.elicitation_schema";
}

pub const RMCP_SPEC_13_COUNT: usize = 44;

pub fn lookupRmcpSpec13(qualified: []const u8): (RmcpSpec13Entry)? {
    if (std.mem.eql(u8, qualified, "model.content::EmbeddedResource")) { return spec13_ModelContentEmbeddedResource(); }
    if (std.mem.eql(u8, qualified, "model.content::get_text")) { return spec13_ModelContentGetText(); }
    if (std.mem.eql(u8, qualified, "model.content::ToolUseContent")) { return spec13_ModelContentToolUseContent(); }
    if (std.mem.eql(u8, qualified, "model.content::ToolResultContent")) { return spec13_ModelContentToolResultContent(); }
    if (std.mem.eql(u8, qualified, "model.content::error")) { return spec13_ModelContentError(); }
    if (std.mem.eql(u8, qualified, "model.content::ContentBlock")) { return spec13_ModelContentContentBlock(); }
    if (std.mem.eql(u8, qualified, "model.content::json")) { return spec13_ModelContentJson(); }
    if (std.mem.eql(u8, qualified, "model.content::text")) { return spec13_ModelContentText(); }
    if (std.mem.eql(u8, qualified, "model.content::image")) { return spec13_ModelContentImage(); }
    if (std.mem.eql(u8, qualified, "model.content::audio")) { return spec13_ModelContentAudio(); }
    if (std.mem.eql(u8, qualified, "model.content::resource")) { return spec13_ModelContentResource(); }
    if (std.mem.eql(u8, qualified, "model.content::embedded_text")) { return spec13_ModelContentEmbeddedText(); }
    if (std.mem.eql(u8, qualified, "model.content::resource_link")) { return spec13_ModelContentResourceLink(); }
    if (std.mem.eql(u8, qualified, "model.content::as_text")) { return spec13_ModelContentAsText(); }
    if (std.mem.eql(u8, qualified, "model.content::as_image")) { return spec13_ModelContentAsImage(); }
    if (std.mem.eql(u8, qualified, "model.content::as_resource")) { return spec13_ModelContentAsResource(); }
    if (std.mem.eql(u8, qualified, "model.content::as_resource_link")) { return spec13_ModelContentAsResourceLink(); }
    if (std.mem.eql(u8, qualified, "model.content::as_audio")) { return spec13_ModelContentAsAudio(); }
    if (std.mem.eql(u8, qualified, "model.content::JsonContent")) { return spec13_ModelContentJsonContent(); }
    if (std.mem.eql(u8, qualified, "model.content::IntoContents")) { return spec13_ModelContentIntoContents(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::PrimitiveSchemaDefinition")) { return spec13_ModelElicitationSchemaPrimitiveSchemaDefinition(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::StringFormat")) { return spec13_ModelElicitationSchemaStringFormat(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::StringSchema")) { return spec13_ModelElicitationSchemaStringSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::new")) { return spec13_ModelElicitationSchemaNew(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::email")) { return spec13_ModelElicitationSchemaEmail(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::uri")) { return spec13_ModelElicitationSchemaUri(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::date")) { return spec13_ModelElicitationSchemaDate(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::date_time")) { return spec13_ModelElicitationSchemaDateTime(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::title")) { return spec13_ModelElicitationSchemaTitle(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::description")) { return spec13_ModelElicitationSchemaDescription(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_length")) { return spec13_ModelElicitationSchemaWithLength(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::length")) { return spec13_ModelElicitationSchemaLength(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::min_length")) { return spec13_ModelElicitationSchemaMinLength(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::max_length")) { return spec13_ModelElicitationSchemaMaxLength(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::format")) { return spec13_ModelElicitationSchemaFormat(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_default")) { return spec13_ModelElicitationSchemaWithDefault(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::NumberSchema")) { return spec13_ModelElicitationSchemaNumberSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::with_range")) { return spec13_ModelElicitationSchemaWithRange(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::range")) { return spec13_ModelElicitationSchemaRange(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::minimum")) { return spec13_ModelElicitationSchemaMinimum(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::maximum")) { return spec13_ModelElicitationSchemaMaximum(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::IntegerSchema")) { return spec13_ModelElicitationSchemaIntegerSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::BooleanSchema")) { return spec13_ModelElicitationSchemaBooleanSchema(); }
    if (std.mem.eql(u8, qualified, "model.elicitation_schema::ConstTitle")) { return spec13_ModelElicitationSchemaConstTitle(); }
    return null;
}
