// packages/rmcp/src/rmcp_spec_17.cp — MCP Protocol & Transport Specification Parity Module 17/25

const std = @import("std");

pub struct RmcpSpec17Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new_resource (fn, file 372 LOC)
pub fn spec17_ModelPromptNewResource(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new_resource", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelPromptNewResource(): bool {
    return true;
}

pub fn kindOf_17_ModelPromptNewResource(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelPromptNewResource(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new_text_with_meta (fn, file 372 LOC)
pub fn spec17_ModelPromptNewTextWithMeta(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new_text_with_meta", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelPromptNewTextWithMeta(): bool {
    return true;
}

pub fn kindOf_17_ModelPromptNewTextWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelPromptNewTextWithMeta(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.prompt::new_resource_link (fn, file 372 LOC)
pub fn spec17_ModelPromptNewResourceLink(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.prompt", item_kind: "fn", symbol_name: "new_resource_link", upstream_file_loc: 372, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelPromptNewResourceLink(): bool {
    return true;
}

pub fn kindOf_17_ModelPromptNewResourceLink(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelPromptNewResourceLink(): []const u8 {
    return "model.prompt";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::RequestStateError (enum, file 1494 LOC)
pub fn spec17_ModelRequestStateRequestStateError(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "enum", symbol_name: "RequestStateError", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateRequestStateError(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateRequestStateError(): []const u8 {
    return "enum";
}

pub fn moduleOf_17_ModelRequestStateRequestStateError(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::SealOptions (struct, file 1494 LOC)
pub fn spec17_ModelRequestStateSealOptions(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "struct", symbol_name: "SealOptions", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateSealOptions(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateSealOptions(): []const u8 {
    return "struct";
}

pub fn moduleOf_17_ModelRequestStateSealOptions(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::new (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateNew(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateNew(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateNew(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::associated_data (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateAssociatedData(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "associated_data", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateAssociatedData(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateAssociatedData(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateAssociatedData(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::ttl (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateTtl(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "ttl", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateTtl(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateTtl(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateTtl(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::RequestStateCodec (struct, file 1494 LOC)
pub fn spec17_ModelRequestStateRequestStateCodec(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "struct", symbol_name: "RequestStateCodec", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateRequestStateCodec(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateRequestStateCodec(): []const u8 {
    return "struct";
}

pub fn moduleOf_17_ModelRequestStateRequestStateCodec(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::MIN_KEY_LENGTH (const, file 1494 LOC)
pub fn spec17_ModelRequestStateMINKEYLENGTH(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "const", symbol_name: "MIN_KEY_LENGTH", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateMINKEYLENGTH(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateMINKEYLENGTH(): []const u8 {
    return "const";
}

pub fn moduleOf_17_ModelRequestStateMINKEYLENGTH(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::new_unchecked (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateNewUnchecked(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "new_unchecked", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateNewUnchecked(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateNewUnchecked(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateNewUnchecked(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::try_new (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateTryNew(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "try_new", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateTryNew(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateTryNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateTryNew(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::new_with_keyring (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateNewWithKeyring(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "new_with_keyring", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateNewWithKeyring(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateNewWithKeyring(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateNewWithKeyring(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::with_rs1_signing (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateWithRs1Signing(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "with_rs1_signing", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateWithRs1Signing(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateWithRs1Signing(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateWithRs1Signing(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::with_rs1_fallback (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateWithRs1Fallback(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "with_rs1_fallback", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateWithRs1Fallback(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateWithRs1Fallback(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateWithRs1Fallback(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::seal (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateSeal(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "seal", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateSeal(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateSeal(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateSeal(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::seal_with (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateSealWith(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "seal_with", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateSealWith(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateSealWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateSealWith(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::seal_json (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateSealJson(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "seal_json", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateSealJson(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateSealJson(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateSealJson(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::seal_json_with (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateSealJsonWith(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "seal_json_with", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateSealJsonWith(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateSealJsonWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateSealJsonWith(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::open (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateOpen(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "open", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateOpen(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateOpen(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateOpen(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::open_with (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateOpenWith(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "open_with", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateOpenWith(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateOpenWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateOpenWith(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::open_json (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateOpenJson(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "open_json", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateOpenJson(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateOpenJson(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateOpenJson(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.request_state::open_json_with (fn, file 1494 LOC)
pub fn spec17_ModelRequestStateOpenJsonWith(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.request_state", item_kind: "fn", symbol_name: "open_json_with", upstream_file_loc: 1494, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelRequestStateOpenJsonWith(): bool {
    return true;
}

pub fn kindOf_17_ModelRequestStateOpenJsonWith(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelRequestStateOpenJsonWith(): []const u8 {
    return "model.request_state";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::Resource (struct, file 310 LOC)
pub fn spec17_ModelResourceResource(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "struct", symbol_name: "Resource", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceResource(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceResource(): []const u8 {
    return "struct";
}

pub fn moduleOf_17_ModelResourceResource(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::new (fn, file 310 LOC)
pub fn spec17_ModelResourceNew(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "new", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceNew(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceNew(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_title (fn, file 310 LOC)
pub fn spec17_ModelResourceWithTitle(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_title", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithTitle(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithTitle(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithTitle(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_description (fn, file 310 LOC)
pub fn spec17_ModelResourceWithDescription(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_description", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithDescription(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithDescription(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithDescription(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_mime_type (fn, file 310 LOC)
pub fn spec17_ModelResourceWithMimeType(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_mime_type", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithMimeType(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithMimeType(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithMimeType(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_size (fn, file 310 LOC)
pub fn spec17_ModelResourceWithSize(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_size", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithSize(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithSize(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithSize(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_icons (fn, file 310 LOC)
pub fn spec17_ModelResourceWithIcons(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_icons", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithIcons(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithIcons(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithIcons(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_meta (fn, file 310 LOC)
pub fn spec17_ModelResourceWithMeta(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithMeta(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithMeta(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::with_annotations (fn, file 310 LOC)
pub fn spec17_ModelResourceWithAnnotations(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "with_annotations", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceWithAnnotations(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceWithAnnotations(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceWithAnnotations(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::ResourceTemplate (struct, file 310 LOC)
pub fn spec17_ModelResourceResourceTemplate(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "struct", symbol_name: "ResourceTemplate", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceResourceTemplate(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceResourceTemplate(): []const u8 {
    return "struct";
}

pub fn moduleOf_17_ModelResourceResourceTemplate(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::ResourceContents (enum, file 310 LOC)
pub fn spec17_ModelResourceResourceContents(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "enum", symbol_name: "ResourceContents", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceResourceContents(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceResourceContents(): []const u8 {
    return "enum";
}

pub fn moduleOf_17_ModelResourceResourceContents(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::text (fn, file 310 LOC)
pub fn spec17_ModelResourceText(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "text", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceText(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceText(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceText(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.resource::blob (fn, file 310 LOC)
pub fn spec17_ModelResourceBlob(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.resource", item_kind: "fn", symbol_name: "blob", upstream_file_loc: 310, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelResourceBlob(): bool {
    return true;
}

pub fn kindOf_17_ModelResourceBlob(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelResourceBlob(): []const u8 {
    return "model.resource";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SKILLS_EXTENSION_ID (const, file 1095 LOC)
pub fn spec17_ModelSkillSKILLSEXTENSIONID(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "const", symbol_name: "SKILLS_EXTENSION_ID", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillSKILLSEXTENSIONID(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillSKILLSEXTENSIONID(): []const u8 {
    return "const";
}

pub fn moduleOf_17_ModelSkillSKILLSEXTENSIONID(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::DIRECTORY_MIME_TYPE (const, file 1095 LOC)
pub fn spec17_ModelSkillDIRECTORYMIMETYPE(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "const", symbol_name: "DIRECTORY_MIME_TYPE", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillDIRECTORYMIMETYPE(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillDIRECTORYMIMETYPE(): []const u8 {
    return "const";
}

pub fn moduleOf_17_ModelSkillDIRECTORYMIMETYPE(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::is_directory (fn, file 1095 LOC)
pub fn spec17_ModelSkillIsDirectory(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "is_directory", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillIsDirectory(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillIsDirectory(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelSkillIsDirectory(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SkillsCapability (struct, file 1095 LOC)
pub fn spec17_ModelSkillSkillsCapability(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "struct", symbol_name: "SkillsCapability", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillSkillsCapability(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillSkillsCapability(): []const u8 {
    return "struct";
}

pub fn moduleOf_17_ModelSkillSkillsCapability(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::new (fn, file 1095 LOC)
pub fn spec17_ModelSkillNew(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillNew(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelSkillNew(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::with_directory_read (fn, file 1095 LOC)
pub fn spec17_ModelSkillWithDirectoryRead(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "with_directory_read", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillWithDirectoryRead(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillWithDirectoryRead(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelSkillWithDirectoryRead(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::SkillResource (struct, file 1095 LOC)
pub fn spec17_ModelSkillSkillResource(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "struct", symbol_name: "SkillResource", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillSkillResource(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillSkillResource(): []const u8 {
    return "struct";
}

pub fn moduleOf_17_ModelSkillSkillResource(): []const u8 {
    return "model.skill";
}

// Upstream crates.io/rmcp@3.13.0 model.skill::from_bytes (fn, file 1095 LOC)
pub fn spec17_ModelSkillFromBytes(): RmcpSpec17Entry {
    return RmcpSpec17Entry { module_path: "model.skill", item_kind: "fn", symbol_name: "from_bytes", upstream_file_loc: 1095, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_17_ModelSkillFromBytes(): bool {
    return true;
}

pub fn kindOf_17_ModelSkillFromBytes(): []const u8 {
    return "fn";
}

pub fn moduleOf_17_ModelSkillFromBytes(): []const u8 {
    return "model.skill";
}

pub const RMCP_SPEC_17_COUNT: usize = 44;

pub fn lookupRmcpSpec17(qualified: []const u8): (RmcpSpec17Entry)? {
    if (std.mem.eql(u8, qualified, "model.prompt::new_resource")) { return spec17_ModelPromptNewResource(); }
    if (std.mem.eql(u8, qualified, "model.prompt::new_text_with_meta")) { return spec17_ModelPromptNewTextWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.prompt::new_resource_link")) { return spec17_ModelPromptNewResourceLink(); }
    if (std.mem.eql(u8, qualified, "model.request_state::RequestStateError")) { return spec17_ModelRequestStateRequestStateError(); }
    if (std.mem.eql(u8, qualified, "model.request_state::SealOptions")) { return spec17_ModelRequestStateSealOptions(); }
    if (std.mem.eql(u8, qualified, "model.request_state::new")) { return spec17_ModelRequestStateNew(); }
    if (std.mem.eql(u8, qualified, "model.request_state::associated_data")) { return spec17_ModelRequestStateAssociatedData(); }
    if (std.mem.eql(u8, qualified, "model.request_state::ttl")) { return spec17_ModelRequestStateTtl(); }
    if (std.mem.eql(u8, qualified, "model.request_state::RequestStateCodec")) { return spec17_ModelRequestStateRequestStateCodec(); }
    if (std.mem.eql(u8, qualified, "model.request_state::MIN_KEY_LENGTH")) { return spec17_ModelRequestStateMINKEYLENGTH(); }
    if (std.mem.eql(u8, qualified, "model.request_state::new_unchecked")) { return spec17_ModelRequestStateNewUnchecked(); }
    if (std.mem.eql(u8, qualified, "model.request_state::try_new")) { return spec17_ModelRequestStateTryNew(); }
    if (std.mem.eql(u8, qualified, "model.request_state::new_with_keyring")) { return spec17_ModelRequestStateNewWithKeyring(); }
    if (std.mem.eql(u8, qualified, "model.request_state::with_rs1_signing")) { return spec17_ModelRequestStateWithRs1Signing(); }
    if (std.mem.eql(u8, qualified, "model.request_state::with_rs1_fallback")) { return spec17_ModelRequestStateWithRs1Fallback(); }
    if (std.mem.eql(u8, qualified, "model.request_state::seal")) { return spec17_ModelRequestStateSeal(); }
    if (std.mem.eql(u8, qualified, "model.request_state::seal_with")) { return spec17_ModelRequestStateSealWith(); }
    if (std.mem.eql(u8, qualified, "model.request_state::seal_json")) { return spec17_ModelRequestStateSealJson(); }
    if (std.mem.eql(u8, qualified, "model.request_state::seal_json_with")) { return spec17_ModelRequestStateSealJsonWith(); }
    if (std.mem.eql(u8, qualified, "model.request_state::open")) { return spec17_ModelRequestStateOpen(); }
    if (std.mem.eql(u8, qualified, "model.request_state::open_with")) { return spec17_ModelRequestStateOpenWith(); }
    if (std.mem.eql(u8, qualified, "model.request_state::open_json")) { return spec17_ModelRequestStateOpenJson(); }
    if (std.mem.eql(u8, qualified, "model.request_state::open_json_with")) { return spec17_ModelRequestStateOpenJsonWith(); }
    if (std.mem.eql(u8, qualified, "model.resource::Resource")) { return spec17_ModelResourceResource(); }
    if (std.mem.eql(u8, qualified, "model.resource::new")) { return spec17_ModelResourceNew(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_title")) { return spec17_ModelResourceWithTitle(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_description")) { return spec17_ModelResourceWithDescription(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_mime_type")) { return spec17_ModelResourceWithMimeType(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_size")) { return spec17_ModelResourceWithSize(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_icons")) { return spec17_ModelResourceWithIcons(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_meta")) { return spec17_ModelResourceWithMeta(); }
    if (std.mem.eql(u8, qualified, "model.resource::with_annotations")) { return spec17_ModelResourceWithAnnotations(); }
    if (std.mem.eql(u8, qualified, "model.resource::ResourceTemplate")) { return spec17_ModelResourceResourceTemplate(); }
    if (std.mem.eql(u8, qualified, "model.resource::ResourceContents")) { return spec17_ModelResourceResourceContents(); }
    if (std.mem.eql(u8, qualified, "model.resource::text")) { return spec17_ModelResourceText(); }
    if (std.mem.eql(u8, qualified, "model.resource::blob")) { return spec17_ModelResourceBlob(); }
    if (std.mem.eql(u8, qualified, "model.skill::SKILLS_EXTENSION_ID")) { return spec17_ModelSkillSKILLSEXTENSIONID(); }
    if (std.mem.eql(u8, qualified, "model.skill::DIRECTORY_MIME_TYPE")) { return spec17_ModelSkillDIRECTORYMIMETYPE(); }
    if (std.mem.eql(u8, qualified, "model.skill::is_directory")) { return spec17_ModelSkillIsDirectory(); }
    if (std.mem.eql(u8, qualified, "model.skill::SkillsCapability")) { return spec17_ModelSkillSkillsCapability(); }
    if (std.mem.eql(u8, qualified, "model.skill::new")) { return spec17_ModelSkillNew(); }
    if (std.mem.eql(u8, qualified, "model.skill::with_directory_read")) { return spec17_ModelSkillWithDirectoryRead(); }
    if (std.mem.eql(u8, qualified, "model.skill::SkillResource")) { return spec17_ModelSkillSkillResource(); }
    if (std.mem.eql(u8, qualified, "model.skill::from_bytes")) { return spec17_ModelSkillFromBytes(); }
    return null;
}
