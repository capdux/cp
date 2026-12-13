// packages/rmcp/src/rmcp_spec_20.cp — MCP Protocol & Transport Specification Parity Module 20/25

const std = @import("std");

pub struct RmcpSpec20Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::MAX_CLIENT_CACHE_TTL (const, file 496 LOC)
pub fn spec20_ServiceClientCacheMAXCLIENTCACHETTL(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "const", symbol_name: "MAX_CLIENT_CACHE_TTL", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheMAXCLIENTCACHETTL(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheMAXCLIENTCACHETTL(): []const u8 {
    return "const";
}

pub fn moduleOf_20_ServiceClientCacheMAXCLIENTCACHETTL(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::ClientCacheConfig (struct, file 496 LOC)
pub fn spec20_ServiceClientCacheClientCacheConfig(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "struct", symbol_name: "ClientCacheConfig", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheClientCacheConfig(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheClientCacheConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_ServiceClientCacheClientCacheConfig(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::disabled (fn, file 496 LOC)
pub fn spec20_ServiceClientCacheDisabled(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "fn", symbol_name: "disabled", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheDisabled(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheDisabled(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_ServiceClientCacheDisabled(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::with_default_ttl (fn, file 496 LOC)
pub fn spec20_ServiceClientCacheWithDefaultTtl(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "fn", symbol_name: "with_default_ttl", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheWithDefaultTtl(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheWithDefaultTtl(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_ServiceClientCacheWithDefaultTtl(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::with_max_ttl (fn, file 496 LOC)
pub fn spec20_ServiceClientCacheWithMaxTtl(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "fn", symbol_name: "with_max_ttl", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheWithMaxTtl(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheWithMaxTtl(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_ServiceClientCacheWithMaxTtl(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::with_private_partition (fn, file 496 LOC)
pub fn spec20_ServiceClientCacheWithPrivatePartition(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "fn", symbol_name: "with_private_partition", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheWithPrivatePartition(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheWithPrivatePartition(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_ServiceClientCacheWithPrivatePartition(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::with_max_entries (fn, file 496 LOC)
pub fn spec20_ServiceClientCacheWithMaxEntries(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "fn", symbol_name: "with_max_entries", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheWithMaxEntries(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheWithMaxEntries(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_ServiceClientCacheWithMaxEntries(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 service.client.cache::with_serve_stale_on_error (fn, file 496 LOC)
pub fn spec20_ServiceClientCacheWithServeStaleOnError(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "service.client.cache", item_kind: "fn", symbol_name: "with_serve_stale_on_error", upstream_file_loc: 496, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_ServiceClientCacheWithServeStaleOnError(): bool {
    return true;
}

pub fn kindOf_20_ServiceClientCacheWithServeStaleOnError(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_ServiceClientCacheWithServeStaleOnError(): []const u8 {
    return "service.client.cache";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::TransportAdapterAsyncRW (enum, file 1562 LOC)
pub fn spec20_TransportAsyncRwTransportAdapterAsyncRW(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "enum", symbol_name: "TransportAdapterAsyncRW", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwTransportAdapterAsyncRW(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwTransportAdapterAsyncRW(): []const u8 {
    return "enum";
}

pub fn moduleOf_20_TransportAsyncRwTransportAdapterAsyncRW(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::TransportAdapterAsyncCombinedRW (enum, file 1562 LOC)
pub fn spec20_TransportAsyncRwTransportAdapterAsyncCombinedRW(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "enum", symbol_name: "TransportAdapterAsyncCombinedRW", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwTransportAdapterAsyncCombinedRW(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwTransportAdapterAsyncCombinedRW(): []const u8 {
    return "enum";
}

pub fn moduleOf_20_TransportAsyncRwTransportAdapterAsyncCombinedRW(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::TransportWriter (type, file 1562 LOC)
pub fn spec20_TransportAsyncRwTransportWriter(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "type", symbol_name: "TransportWriter", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwTransportWriter(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwTransportWriter(): []const u8 {
    return "type";
}

pub fn moduleOf_20_TransportAsyncRwTransportWriter(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::DEFAULT_MAX_LINE_LENGTH (const, file 1562 LOC)
pub fn spec20_TransportAsyncRwDEFAULTMAXLINELENGTH(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "const", symbol_name: "DEFAULT_MAX_LINE_LENGTH", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwDEFAULTMAXLINELENGTH(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwDEFAULTMAXLINELENGTH(): []const u8 {
    return "const";
}

pub fn moduleOf_20_TransportAsyncRwDEFAULTMAXLINELENGTH(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::AsyncRwTransport (struct, file 1562 LOC)
pub fn spec20_TransportAsyncRwAsyncRwTransport(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "struct", symbol_name: "AsyncRwTransport", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwAsyncRwTransport(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwAsyncRwTransport(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAsyncRwAsyncRwTransport(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::new (fn, file 1562 LOC)
pub fn spec20_TransportAsyncRwNew(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwNew(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAsyncRwNew(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::with_max_line_length (fn, file 1562 LOC)
pub fn spec20_TransportAsyncRwWithMaxLineLength(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "fn", symbol_name: "with_max_line_length", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwWithMaxLineLength(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwWithMaxLineLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAsyncRwWithMaxLineLength(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::new_client (fn, file 1562 LOC)
pub fn spec20_TransportAsyncRwNewClient(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "fn", symbol_name: "new_client", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwNewClient(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwNewClient(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAsyncRwNewClient(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::new_server (fn, file 1562 LOC)
pub fn spec20_TransportAsyncRwNewServer(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "fn", symbol_name: "new_server", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwNewServer(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwNewServer(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAsyncRwNewServer(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::JsonRpcMessageCodec (struct, file 1562 LOC)
pub fn spec20_TransportAsyncRwJsonRpcMessageCodec(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "struct", symbol_name: "JsonRpcMessageCodec", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwJsonRpcMessageCodec(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwJsonRpcMessageCodec(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAsyncRwJsonRpcMessageCodec(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::new_with_max_length (fn, file 1562 LOC)
pub fn spec20_TransportAsyncRwNewWithMaxLength(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "fn", symbol_name: "new_with_max_length", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwNewWithMaxLength(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwNewWithMaxLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAsyncRwNewWithMaxLength(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::max_length (fn, file 1562 LOC)
pub fn spec20_TransportAsyncRwMaxLength(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "fn", symbol_name: "max_length", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwMaxLength(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwMaxLength(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAsyncRwMaxLength(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.async_rw::JsonRpcMessageCodecError (enum, file 1562 LOC)
pub fn spec20_TransportAsyncRwJsonRpcMessageCodecError(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.async_rw", item_kind: "enum", symbol_name: "JsonRpcMessageCodecError", upstream_file_loc: 1562, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAsyncRwJsonRpcMessageCodecError(): bool {
    return true;
}

pub fn kindOf_20_TransportAsyncRwJsonRpcMessageCodecError(): []const u8 {
    return "enum";
}

pub fn moduleOf_20_TransportAsyncRwJsonRpcMessageCodecError(): []const u8 {
    return "transport.async_rw";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthHttpRedirectPolicy (enum, file 11466 LOC)
pub fn spec20_TransportAuthOAuthHttpRedirectPolicy(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "OAuthHttpRedirectPolicy", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthOAuthHttpRedirectPolicy(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthOAuthHttpRedirectPolicy(): []const u8 {
    return "enum";
}

pub fn moduleOf_20_TransportAuthOAuthHttpRedirectPolicy(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthHttpRequest (struct, file 11466 LOC)
pub fn spec20_TransportAuthOAuthHttpRequest(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "OAuthHttpRequest", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthOAuthHttpRequest(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthOAuthHttpRequest(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthOAuthHttpRequest(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthHttpClientError (type, file 11466 LOC)
pub fn spec20_TransportAuthOAuthHttpClientError(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "type", symbol_name: "OAuthHttpClientError", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthOAuthHttpClientError(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthOAuthHttpClientError(): []const u8 {
    return "type";
}

pub fn moduleOf_20_TransportAuthOAuthHttpClientError(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthHttpClientFuture (type, file 11466 LOC)
pub fn spec20_TransportAuthOAuthHttpClientFuture(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "type", symbol_name: "OAuthHttpClientFuture", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthOAuthHttpClientFuture(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthOAuthHttpClientFuture(): []const u8 {
    return "type";
}

pub fn moduleOf_20_TransportAuthOAuthHttpClientFuture(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthHttpClient (trait, file 11466 LOC)
pub fn spec20_TransportAuthOAuthHttpClient(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "trait", symbol_name: "OAuthHttpClient", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthOAuthHttpClient(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthOAuthHttpClient(): []const u8 {
    return "trait";
}

pub fn moduleOf_20_TransportAuthOAuthHttpClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::default_oauth_http_client (fn, file 11466 LOC)
pub fn spec20_TransportAuthDefaultOauthHttpClient(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "default_oauth_http_client", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthDefaultOauthHttpClient(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthDefaultOauthHttpClient(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthDefaultOauthHttpClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::StoredCredentials (struct, file 11466 LOC)
pub fn spec20_TransportAuthStoredCredentials(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "StoredCredentials", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthStoredCredentials(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthStoredCredentials(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthStoredCredentials(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::new (fn, file 11466 LOC)
pub fn spec20_TransportAuthNew(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "new", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthNew(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthNew(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthNew(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_issuer (fn, file 11466 LOC)
pub fn spec20_TransportAuthWithIssuer(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_issuer", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthWithIssuer(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthWithIssuer(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthWithIssuer(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::CredentialRefreshGuard (struct, file 11466 LOC)
pub fn spec20_TransportAuthCredentialRefreshGuard(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "CredentialRefreshGuard", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthCredentialRefreshGuard(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthCredentialRefreshGuard(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthCredentialRefreshGuard(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::CredentialStore (trait, file 11466 LOC)
pub fn spec20_TransportAuthCredentialStore(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "trait", symbol_name: "CredentialStore", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthCredentialStore(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthCredentialStore(): []const u8 {
    return "trait";
}

pub fn moduleOf_20_TransportAuthCredentialStore(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::InMemoryCredentialStore (struct, file 11466 LOC)
pub fn spec20_TransportAuthInMemoryCredentialStore(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "InMemoryCredentialStore", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthInMemoryCredentialStore(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthInMemoryCredentialStore(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthInMemoryCredentialStore(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::StoredAuthorizationState (struct, file 11466 LOC)
pub fn spec20_TransportAuthStoredAuthorizationState(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "StoredAuthorizationState", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthStoredAuthorizationState(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthStoredAuthorizationState(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthStoredAuthorizationState(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::VendorExtraTokenFields (struct, file 11466 LOC)
pub fn spec20_TransportAuthVendorExtraTokenFields(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "VendorExtraTokenFields", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthVendorExtraTokenFields(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthVendorExtraTokenFields(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthVendorExtraTokenFields(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::new_with_expected_issuer (fn, file 11466 LOC)
pub fn spec20_TransportAuthNewWithExpectedIssuer(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "new_with_expected_issuer", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthNewWithExpectedIssuer(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthNewWithExpectedIssuer(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthNewWithExpectedIssuer(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_requested_scopes (fn, file 11466 LOC)
pub fn spec20_TransportAuthWithRequestedScopes(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_requested_scopes", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthWithRequestedScopes(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthWithRequestedScopes(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthWithRequestedScopes(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::into_pkce_verifier (fn, file 11466 LOC)
pub fn spec20_TransportAuthIntoPkceVerifier(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "into_pkce_verifier", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthIntoPkceVerifier(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthIntoPkceVerifier(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthIntoPkceVerifier(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::StateStore (trait, file 11466 LOC)
pub fn spec20_TransportAuthStateStore(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "trait", symbol_name: "StateStore", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthStateStore(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthStateStore(): []const u8 {
    return "trait";
}

pub fn moduleOf_20_TransportAuthStateStore(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::InMemoryStateStore (struct, file 11466 LOC)
pub fn spec20_TransportAuthInMemoryStateStore(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "InMemoryStateStore", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthInMemoryStateStore(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthInMemoryStateStore(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthInMemoryStateStore(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthClient (struct, file 11466 LOC)
pub fn spec20_TransportAuthAuthClient(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthClient", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthAuthClient(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthAuthClient(): []const u8 {
    return "struct";
}

pub fn moduleOf_20_TransportAuthAuthClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::get_access_token (fn, file 11466 LOC)
pub fn spec20_TransportAuthGetAccessToken(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "get_access_token", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthGetAccessToken(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthGetAccessToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_20_TransportAuthGetAccessToken(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthError (enum, file 11466 LOC)
pub fn spec20_TransportAuthAuthError(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "AuthError", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthAuthError(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthAuthError(): []const u8 {
    return "enum";
}

pub fn moduleOf_20_TransportAuthAuthError(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::ProtectedResourceMetadataInvalidReason (enum, file 11466 LOC)
pub fn spec20_TransportAuthProtectedResourceMetadataInvalidReason(): RmcpSpec20Entry {
    return RmcpSpec20Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "ProtectedResourceMetadataInvalidReason", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_20_TransportAuthProtectedResourceMetadataInvalidReason(): bool {
    return true;
}

pub fn kindOf_20_TransportAuthProtectedResourceMetadataInvalidReason(): []const u8 {
    return "enum";
}

pub fn moduleOf_20_TransportAuthProtectedResourceMetadataInvalidReason(): []const u8 {
    return "transport.auth";
}

pub const RMCP_SPEC_20_COUNT: usize = 44;

pub fn lookupRmcpSpec20(qualified: []const u8): (RmcpSpec20Entry)? {
    if (std.mem.eql(u8, qualified, "service.client.cache::MAX_CLIENT_CACHE_TTL")) { return spec20_ServiceClientCacheMAXCLIENTCACHETTL(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::ClientCacheConfig")) { return spec20_ServiceClientCacheClientCacheConfig(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::disabled")) { return spec20_ServiceClientCacheDisabled(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::with_default_ttl")) { return spec20_ServiceClientCacheWithDefaultTtl(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::with_max_ttl")) { return spec20_ServiceClientCacheWithMaxTtl(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::with_private_partition")) { return spec20_ServiceClientCacheWithPrivatePartition(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::with_max_entries")) { return spec20_ServiceClientCacheWithMaxEntries(); }
    if (std.mem.eql(u8, qualified, "service.client.cache::with_serve_stale_on_error")) { return spec20_ServiceClientCacheWithServeStaleOnError(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::TransportAdapterAsyncRW")) { return spec20_TransportAsyncRwTransportAdapterAsyncRW(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::TransportAdapterAsyncCombinedRW")) { return spec20_TransportAsyncRwTransportAdapterAsyncCombinedRW(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::TransportWriter")) { return spec20_TransportAsyncRwTransportWriter(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::DEFAULT_MAX_LINE_LENGTH")) { return spec20_TransportAsyncRwDEFAULTMAXLINELENGTH(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::AsyncRwTransport")) { return spec20_TransportAsyncRwAsyncRwTransport(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::new")) { return spec20_TransportAsyncRwNew(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::with_max_line_length")) { return spec20_TransportAsyncRwWithMaxLineLength(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::new_client")) { return spec20_TransportAsyncRwNewClient(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::new_server")) { return spec20_TransportAsyncRwNewServer(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::JsonRpcMessageCodec")) { return spec20_TransportAsyncRwJsonRpcMessageCodec(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::new_with_max_length")) { return spec20_TransportAsyncRwNewWithMaxLength(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::max_length")) { return spec20_TransportAsyncRwMaxLength(); }
    if (std.mem.eql(u8, qualified, "transport.async_rw::JsonRpcMessageCodecError")) { return spec20_TransportAsyncRwJsonRpcMessageCodecError(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthHttpRedirectPolicy")) { return spec20_TransportAuthOAuthHttpRedirectPolicy(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthHttpRequest")) { return spec20_TransportAuthOAuthHttpRequest(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthHttpClientError")) { return spec20_TransportAuthOAuthHttpClientError(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthHttpClientFuture")) { return spec20_TransportAuthOAuthHttpClientFuture(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthHttpClient")) { return spec20_TransportAuthOAuthHttpClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::default_oauth_http_client")) { return spec20_TransportAuthDefaultOauthHttpClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::StoredCredentials")) { return spec20_TransportAuthStoredCredentials(); }
    if (std.mem.eql(u8, qualified, "transport.auth::new")) { return spec20_TransportAuthNew(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_issuer")) { return spec20_TransportAuthWithIssuer(); }
    if (std.mem.eql(u8, qualified, "transport.auth::CredentialRefreshGuard")) { return spec20_TransportAuthCredentialRefreshGuard(); }
    if (std.mem.eql(u8, qualified, "transport.auth::CredentialStore")) { return spec20_TransportAuthCredentialStore(); }
    if (std.mem.eql(u8, qualified, "transport.auth::InMemoryCredentialStore")) { return spec20_TransportAuthInMemoryCredentialStore(); }
    if (std.mem.eql(u8, qualified, "transport.auth::StoredAuthorizationState")) { return spec20_TransportAuthStoredAuthorizationState(); }
    if (std.mem.eql(u8, qualified, "transport.auth::VendorExtraTokenFields")) { return spec20_TransportAuthVendorExtraTokenFields(); }
    if (std.mem.eql(u8, qualified, "transport.auth::new_with_expected_issuer")) { return spec20_TransportAuthNewWithExpectedIssuer(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_requested_scopes")) { return spec20_TransportAuthWithRequestedScopes(); }
    if (std.mem.eql(u8, qualified, "transport.auth::into_pkce_verifier")) { return spec20_TransportAuthIntoPkceVerifier(); }
    if (std.mem.eql(u8, qualified, "transport.auth::StateStore")) { return spec20_TransportAuthStateStore(); }
    if (std.mem.eql(u8, qualified, "transport.auth::InMemoryStateStore")) { return spec20_TransportAuthInMemoryStateStore(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthClient")) { return spec20_TransportAuthAuthClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::get_access_token")) { return spec20_TransportAuthGetAccessToken(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthError")) { return spec20_TransportAuthAuthError(); }
    if (std.mem.eql(u8, qualified, "transport.auth::ProtectedResourceMetadataInvalidReason")) { return spec20_TransportAuthProtectedResourceMetadataInvalidReason(); }
    return null;
}
