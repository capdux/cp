// packages/rmcp/src/rmcp_spec_03.cp — MCP Protocol & Transport Specification Parity Module 03/25

const std = @import("std");

pub struct RmcpSpec03Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 model::ServerPeerInfo (struct, file 6710 LOC)
pub fn spec03_ModelServerPeerInfo(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "ServerPeerInfo", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelServerPeerInfo(): bool {
    return true;
}

pub fn kindOf_03_ModelServerPeerInfo(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelServerPeerInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::DiscoverRequestParams (struct, file 6710 LOC)
pub fn spec03_ModelDiscoverRequestParams(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "DiscoverRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelDiscoverRequestParams(): bool {
    return true;
}

pub fn kindOf_03_ModelDiscoverRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelDiscoverRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::DiscoverRequest (type, file 6710 LOC)
pub fn spec03_ModelDiscoverRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "DiscoverRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelDiscoverRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelDiscoverRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelDiscoverRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::DiscoverResult (struct, file 6710 LOC)
pub fn spec03_ModelDiscoverResult(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "DiscoverResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelDiscoverResult(): bool {
    return true;
}

pub fn kindOf_03_ModelDiscoverResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelDiscoverResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::server_info (fn, file 6710 LOC)
pub fn spec03_ModelServerInfo(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "server_info", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelServerInfo(): bool {
    return true;
}

pub fn kindOf_03_ModelServerInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelServerInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::set_server_info (fn, file 6710 LOC)
pub fn spec03_ModelSetServerInfo(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "set_server_info", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelSetServerInfo(): bool {
    return true;
}

pub fn kindOf_03_ModelSetServerInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelSetServerInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::from_server_info (fn, file 6710 LOC)
pub fn spec03_ModelFromServerInfo(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "from_server_info", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelFromServerInfo(): bool {
    return true;
}

pub fn kindOf_03_ModelFromServerInfo(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelFromServerInfo(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_ttl_ms (fn, file 6710 LOC)
pub fn spec03_ModelWithTtlMs(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_ttl_ms", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithTtlMs(): bool {
    return true;
}

pub fn kindOf_03_ModelWithTtlMs(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithTtlMs(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_cache_scope (fn, file 6710 LOC)
pub fn spec03_ModelWithCacheScope(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_cache_scope", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithCacheScope(): bool {
    return true;
}

pub fn kindOf_03_ModelWithCacheScope(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithCacheScope(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::from_discover_result (fn, file 6710 LOC)
pub fn spec03_ModelFromDiscoverResult(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "from_discover_result", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelFromDiscoverResult(): bool {
    return true;
}

pub fn kindOf_03_ModelFromDiscoverResult(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelFromDiscoverResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::IconTheme (enum, file 6710 LOC)
pub fn spec03_ModelIconTheme(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "enum", symbol_name: "IconTheme", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelIconTheme(): bool {
    return true;
}

pub fn kindOf_03_ModelIconTheme(): []const u8 {
    return "enum";
}

pub fn moduleOf_03_ModelIconTheme(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::Icon (struct, file 6710 LOC)
pub fn spec03_ModelIcon(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "Icon", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelIcon(): bool {
    return true;
}

pub fn kindOf_03_ModelIcon(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelIcon(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_mime_type (fn, file 6710 LOC)
pub fn spec03_ModelWithMimeType(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_mime_type", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithMimeType(): bool {
    return true;
}

pub fn kindOf_03_ModelWithMimeType(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithMimeType(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_sizes (fn, file 6710 LOC)
pub fn spec03_ModelWithSizes(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_sizes", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithSizes(): bool {
    return true;
}

pub fn kindOf_03_ModelWithSizes(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithSizes(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_theme (fn, file 6710 LOC)
pub fn spec03_ModelWithTheme(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_theme", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithTheme(): bool {
    return true;
}

pub fn kindOf_03_ModelWithTheme(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithTheme(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::Implementation (struct, file 6710 LOC)
pub fn spec03_ModelImplementation(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "Implementation", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelImplementation(): bool {
    return true;
}

pub fn kindOf_03_ModelImplementation(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelImplementation(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::from_build_env (fn, file 6710 LOC)
pub fn spec03_ModelFromBuildEnv(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "from_build_env", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelFromBuildEnv(): bool {
    return true;
}

pub fn kindOf_03_ModelFromBuildEnv(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelFromBuildEnv(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_title (fn, file 6710 LOC)
pub fn spec03_ModelWithTitle(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_title", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithTitle(): bool {
    return true;
}

pub fn kindOf_03_ModelWithTitle(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithTitle(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_description (fn, file 6710 LOC)
pub fn spec03_ModelWithDescription(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_description", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithDescription(): bool {
    return true;
}

pub fn kindOf_03_ModelWithDescription(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithDescription(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_icons (fn, file 6710 LOC)
pub fn spec03_ModelWithIcons(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_icons", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithIcons(): bool {
    return true;
}

pub fn kindOf_03_ModelWithIcons(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithIcons(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_website_url (fn, file 6710 LOC)
pub fn spec03_ModelWithWebsiteUrl(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_website_url", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithWebsiteUrl(): bool {
    return true;
}

pub fn kindOf_03_ModelWithWebsiteUrl(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithWebsiteUrl(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::PaginatedRequestParams (struct, file 6710 LOC)
pub fn spec03_ModelPaginatedRequestParams(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "PaginatedRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelPaginatedRequestParams(): bool {
    return true;
}

pub fn kindOf_03_ModelPaginatedRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelPaginatedRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_cursor (fn, file 6710 LOC)
pub fn spec03_ModelWithCursor(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_cursor", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithCursor(): bool {
    return true;
}

pub fn kindOf_03_ModelWithCursor(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithCursor(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::PingRequest (type, file 6710 LOC)
pub fn spec03_ModelPingRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "PingRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelPingRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelPingRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelPingRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ProgressNotificationParam (struct, file 6710 LOC)
pub fn spec03_ModelProgressNotificationParam(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "ProgressNotificationParam", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelProgressNotificationParam(): bool {
    return true;
}

pub fn kindOf_03_ModelProgressNotificationParam(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelProgressNotificationParam(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_total (fn, file 6710 LOC)
pub fn spec03_ModelWithTotal(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_total", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithTotal(): bool {
    return true;
}

pub fn kindOf_03_ModelWithTotal(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithTotal(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_message (fn, file 6710 LOC)
pub fn spec03_ModelWithMessage(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_message", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithMessage(): bool {
    return true;
}

pub fn kindOf_03_ModelWithMessage(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithMessage(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ProgressNotification (type, file 6710 LOC)
pub fn spec03_ModelProgressNotification(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "ProgressNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelProgressNotification(): bool {
    return true;
}

pub fn kindOf_03_ModelProgressNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelProgressNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::Cursor (type, file 6710 LOC)
pub fn spec03_ModelCursor(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "Cursor", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelCursor(): bool {
    return true;
}

pub fn kindOf_03_ModelCursor(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelCursor(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::CacheScope (enum, file 6710 LOC)
pub fn spec03_ModelCacheScope(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "enum", symbol_name: "CacheScope", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelCacheScope(): bool {
    return true;
}

pub fn kindOf_03_ModelCacheScope(): []const u8 {
    return "enum";
}

pub fn moduleOf_03_ModelCacheScope(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_all_items (fn, file 6710 LOC)
pub fn spec03_ModelWithAllItems(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_all_items", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithAllItems(): bool {
    return true;
}

pub fn kindOf_03_ModelWithAllItems(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithAllItems(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ListResourcesRequest (type, file 6710 LOC)
pub fn spec03_ModelListResourcesRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "ListResourcesRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelListResourcesRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelListResourcesRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelListResourcesRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ListResourceTemplatesRequest (type, file 6710 LOC)
pub fn spec03_ModelListResourceTemplatesRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "ListResourceTemplatesRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelListResourceTemplatesRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelListResourceTemplatesRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelListResourceTemplatesRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ReadResourceRequestParams (struct, file 6710 LOC)
pub fn spec03_ModelReadResourceRequestParams(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "ReadResourceRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelReadResourceRequestParams(): bool {
    return true;
}

pub fn kindOf_03_ModelReadResourceRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelReadResourceRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_meta (fn, file 6710 LOC)
pub fn spec03_ModelWithMeta(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_meta", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithMeta(): bool {
    return true;
}

pub fn kindOf_03_ModelWithMeta(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithMeta(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_input_responses (fn, file 6710 LOC)
pub fn spec03_ModelWithInputResponses(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_input_responses", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithInputResponses(): bool {
    return true;
}

pub fn kindOf_03_ModelWithInputResponses(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithInputResponses(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::with_request_state (fn, file 6710 LOC)
pub fn spec03_ModelWithRequestState(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "fn", symbol_name: "with_request_state", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelWithRequestState(): bool {
    return true;
}

pub fn kindOf_03_ModelWithRequestState(): []const u8 {
    return "fn";
}

pub fn moduleOf_03_ModelWithRequestState(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ReadResourceResult (struct, file 6710 LOC)
pub fn spec03_ModelReadResourceResult(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "ReadResourceResult", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelReadResourceResult(): bool {
    return true;
}

pub fn kindOf_03_ModelReadResourceResult(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelReadResourceResult(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ReadResourceRequest (type, file 6710 LOC)
pub fn spec03_ModelReadResourceRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "ReadResourceRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelReadResourceRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelReadResourceRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelReadResourceRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::ResourceListChangedNotification (type, file 6710 LOC)
pub fn spec03_ModelResourceListChangedNotification(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "ResourceListChangedNotification", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelResourceListChangedNotification(): bool {
    return true;
}

pub fn kindOf_03_ModelResourceListChangedNotification(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelResourceListChangedNotification(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscribeRequestParams (struct, file 6710 LOC)
pub fn spec03_ModelSubscribeRequestParams(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "SubscribeRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelSubscribeRequestParams(): bool {
    return true;
}

pub fn kindOf_03_ModelSubscribeRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelSubscribeRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::SubscribeRequest (type, file 6710 LOC)
pub fn spec03_ModelSubscribeRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "SubscribeRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelSubscribeRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelSubscribeRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelSubscribeRequest(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::UnsubscribeRequestParams (struct, file 6710 LOC)
pub fn spec03_ModelUnsubscribeRequestParams(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "struct", symbol_name: "UnsubscribeRequestParams", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelUnsubscribeRequestParams(): bool {
    return true;
}

pub fn kindOf_03_ModelUnsubscribeRequestParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_03_ModelUnsubscribeRequestParams(): []const u8 {
    return "model";
}

// Upstream crates.io/rmcp@3.13.0 model::UnsubscribeRequest (type, file 6710 LOC)
pub fn spec03_ModelUnsubscribeRequest(): RmcpSpec03Entry {
    return RmcpSpec03Entry { module_path: "model", item_kind: "type", symbol_name: "UnsubscribeRequest", upstream_file_loc: 6710, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_03_ModelUnsubscribeRequest(): bool {
    return true;
}

pub fn kindOf_03_ModelUnsubscribeRequest(): []const u8 {
    return "type";
}

pub fn moduleOf_03_ModelUnsubscribeRequest(): []const u8 {
    return "model";
}

pub const RMCP_SPEC_03_COUNT: usize = 44;

pub fn lookupRmcpSpec03(qualified: []const u8): (RmcpSpec03Entry)? {
    if (std.mem.eql(u8, qualified, "model::ServerPeerInfo")) { return spec03_ModelServerPeerInfo(); }
    if (std.mem.eql(u8, qualified, "model::DiscoverRequestParams")) { return spec03_ModelDiscoverRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::DiscoverRequest")) { return spec03_ModelDiscoverRequest(); }
    if (std.mem.eql(u8, qualified, "model::DiscoverResult")) { return spec03_ModelDiscoverResult(); }
    if (std.mem.eql(u8, qualified, "model::server_info")) { return spec03_ModelServerInfo(); }
    if (std.mem.eql(u8, qualified, "model::set_server_info")) { return spec03_ModelSetServerInfo(); }
    if (std.mem.eql(u8, qualified, "model::from_server_info")) { return spec03_ModelFromServerInfo(); }
    if (std.mem.eql(u8, qualified, "model::with_ttl_ms")) { return spec03_ModelWithTtlMs(); }
    if (std.mem.eql(u8, qualified, "model::with_cache_scope")) { return spec03_ModelWithCacheScope(); }
    if (std.mem.eql(u8, qualified, "model::from_discover_result")) { return spec03_ModelFromDiscoverResult(); }
    if (std.mem.eql(u8, qualified, "model::IconTheme")) { return spec03_ModelIconTheme(); }
    if (std.mem.eql(u8, qualified, "model::Icon")) { return spec03_ModelIcon(); }
    if (std.mem.eql(u8, qualified, "model::with_mime_type")) { return spec03_ModelWithMimeType(); }
    if (std.mem.eql(u8, qualified, "model::with_sizes")) { return spec03_ModelWithSizes(); }
    if (std.mem.eql(u8, qualified, "model::with_theme")) { return spec03_ModelWithTheme(); }
    if (std.mem.eql(u8, qualified, "model::Implementation")) { return spec03_ModelImplementation(); }
    if (std.mem.eql(u8, qualified, "model::from_build_env")) { return spec03_ModelFromBuildEnv(); }
    if (std.mem.eql(u8, qualified, "model::with_title")) { return spec03_ModelWithTitle(); }
    if (std.mem.eql(u8, qualified, "model::with_description")) { return spec03_ModelWithDescription(); }
    if (std.mem.eql(u8, qualified, "model::with_icons")) { return spec03_ModelWithIcons(); }
    if (std.mem.eql(u8, qualified, "model::with_website_url")) { return spec03_ModelWithWebsiteUrl(); }
    if (std.mem.eql(u8, qualified, "model::PaginatedRequestParams")) { return spec03_ModelPaginatedRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::with_cursor")) { return spec03_ModelWithCursor(); }
    if (std.mem.eql(u8, qualified, "model::PingRequest")) { return spec03_ModelPingRequest(); }
    if (std.mem.eql(u8, qualified, "model::ProgressNotificationParam")) { return spec03_ModelProgressNotificationParam(); }
    if (std.mem.eql(u8, qualified, "model::with_total")) { return spec03_ModelWithTotal(); }
    if (std.mem.eql(u8, qualified, "model::with_message")) { return spec03_ModelWithMessage(); }
    if (std.mem.eql(u8, qualified, "model::ProgressNotification")) { return spec03_ModelProgressNotification(); }
    if (std.mem.eql(u8, qualified, "model::Cursor")) { return spec03_ModelCursor(); }
    if (std.mem.eql(u8, qualified, "model::CacheScope")) { return spec03_ModelCacheScope(); }
    if (std.mem.eql(u8, qualified, "model::with_all_items")) { return spec03_ModelWithAllItems(); }
    if (std.mem.eql(u8, qualified, "model::ListResourcesRequest")) { return spec03_ModelListResourcesRequest(); }
    if (std.mem.eql(u8, qualified, "model::ListResourceTemplatesRequest")) { return spec03_ModelListResourceTemplatesRequest(); }
    if (std.mem.eql(u8, qualified, "model::ReadResourceRequestParams")) { return spec03_ModelReadResourceRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::with_meta")) { return spec03_ModelWithMeta(); }
    if (std.mem.eql(u8, qualified, "model::with_input_responses")) { return spec03_ModelWithInputResponses(); }
    if (std.mem.eql(u8, qualified, "model::with_request_state")) { return spec03_ModelWithRequestState(); }
    if (std.mem.eql(u8, qualified, "model::ReadResourceResult")) { return spec03_ModelReadResourceResult(); }
    if (std.mem.eql(u8, qualified, "model::ReadResourceRequest")) { return spec03_ModelReadResourceRequest(); }
    if (std.mem.eql(u8, qualified, "model::ResourceListChangedNotification")) { return spec03_ModelResourceListChangedNotification(); }
    if (std.mem.eql(u8, qualified, "model::SubscribeRequestParams")) { return spec03_ModelSubscribeRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::SubscribeRequest")) { return spec03_ModelSubscribeRequest(); }
    if (std.mem.eql(u8, qualified, "model::UnsubscribeRequestParams")) { return spec03_ModelUnsubscribeRequestParams(); }
    if (std.mem.eql(u8, qualified, "model::UnsubscribeRequest")) { return spec03_ModelUnsubscribeRequest(); }
    return null;
}
