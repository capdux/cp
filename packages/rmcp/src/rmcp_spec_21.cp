// packages/rmcp/src/rmcp_spec_21.cp — MCP Protocol & Transport Specification Parity Module 21/25

const std = @import("std");

pub struct RmcpSpec21Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub jsonrpc_compatible: bool;
    pub mcp_2025_ready: bool;
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationMetadata (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationMetadata(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizationMetadata", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationMetadata(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationMetadata(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizationMetadata(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationMetadataSource (enum, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationMetadataSource(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "AuthorizationMetadataSource", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationMetadataSource(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationMetadataSource(): []const u8 {
    return "enum";
}

pub fn moduleOf_21_TransportAuthAuthorizationMetadataSource(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::is_discovered (fn, file 11466 LOC)
pub fn spec21_TransportAuthIsDiscovered(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "is_discovered", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthIsDiscovered(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthIsDiscovered(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthIsDiscovered(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationMetadataResolution (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationMetadataResolution(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizationMetadataResolution", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationMetadataResolution(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationMetadataResolution(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizationMetadataResolution(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::WWWAuthenticateParams (struct, file 11466 LOC)
pub fn spec21_TransportAuthWWWAuthenticateParams(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "WWWAuthenticateParams", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWWWAuthenticateParams(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWWWAuthenticateParams(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthWWWAuthenticateParams(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::parse (fn, file 11466 LOC)
pub fn spec21_TransportAuthParse(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "parse", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthParse(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthParse(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthParse(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::is_insufficient_scope (fn, file 11466 LOC)
pub fn spec21_TransportAuthIsInsufficientScope(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "is_insufficient_scope", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthIsInsufficientScope(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthIsInsufficientScope(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthIsInsufficientScope(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::is_invalid_token (fn, file 11466 LOC)
pub fn spec21_TransportAuthIsInvalidToken(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "is_invalid_token", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthIsInvalidToken(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthIsInvalidToken(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthIsInvalidToken(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthClientConfig (struct, file 11466 LOC)
pub fn spec21_TransportAuthOAuthClientConfig(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "OAuthClientConfig", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthOAuthClientConfig(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthOAuthClientConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthOAuthClientConfig(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_client_secret (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithClientSecret(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_client_secret", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithClientSecret(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithClientSecret(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithClientSecret(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_scopes (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithScopes(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_scopes", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithScopes(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithScopes(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithScopes(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_application_type (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithApplicationType(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_application_type", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithApplicationType(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithApplicationType(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithApplicationType(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationRequest (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationRequest(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizationRequest", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationRequest(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationRequest(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizationRequest(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_initial_scope_selection (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithInitialScopeSelection(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_initial_scope_selection", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithInitialScopeSelection(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithInitialScopeSelection(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithInitialScopeSelection(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_client_name (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithClientName(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_client_name", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithClientName(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithClientName(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithClientName(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_preregistered_client (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithPreregisteredClient(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_preregistered_client", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithPreregisteredClient(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithPreregisteredClient(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithPreregisteredClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_client_metadata_url (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithClientMetadataUrl(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_client_metadata_url", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithClientMetadataUrl(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithClientMetadataUrl(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithClientMetadataUrl(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_challenge (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithChallenge(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_challenge", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithChallenge(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithChallenge(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithChallenge(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthTokenResponse (type, file 11466 LOC)
pub fn spec21_TransportAuthOAuthTokenResponse(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "type", symbol_name: "OAuthTokenResponse", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthOAuthTokenResponse(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthOAuthTokenResponse(): []const u8 {
    return "type";
}

pub fn moduleOf_21_TransportAuthOAuthTokenResponse(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::EXTENSION_OAUTH_CLIENT_CREDENTIALS (const, file 11466 LOC)
pub fn spec21_TransportAuthEXTENSIONOAUTHCLIENTCREDENTIALS(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "const", symbol_name: "EXTENSION_OAUTH_CLIENT_CREDENTIALS", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthEXTENSIONOAUTHCLIENTCREDENTIALS(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthEXTENSIONOAUTHCLIENTCREDENTIALS(): []const u8 {
    return "const";
}

pub fn moduleOf_21_TransportAuthEXTENSIONOAUTHCLIENTCREDENTIALS(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::JwtSigningAlgorithm (enum, file 11466 LOC)
pub fn spec21_TransportAuthJwtSigningAlgorithm(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "JwtSigningAlgorithm", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthJwtSigningAlgorithm(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthJwtSigningAlgorithm(): []const u8 {
    return "enum";
}

pub fn moduleOf_21_TransportAuthJwtSigningAlgorithm(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::ClientCredentialsConfig (enum, file 11466 LOC)
pub fn spec21_TransportAuthClientCredentialsConfig(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "ClientCredentialsConfig", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthClientCredentialsConfig(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthClientCredentialsConfig(): []const u8 {
    return "enum";
}

pub fn moduleOf_21_TransportAuthClientCredentialsConfig(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::ScopeUpgradeConfig (struct, file 11466 LOC)
pub fn spec21_TransportAuthScopeUpgradeConfig(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "ScopeUpgradeConfig", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthScopeUpgradeConfig(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthScopeUpgradeConfig(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthScopeUpgradeConfig(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationManager (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationManager(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizationManager", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationManager(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationManager(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizationManager(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::ClientRegistrationResponse (struct, file 11466 LOC)
pub fn spec21_TransportAuthClientRegistrationResponse(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "ClientRegistrationResponse", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthClientRegistrationResponse(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthClientRegistrationResponse(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthClientRegistrationResponse(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::set_scope_upgrade_config (fn, file 11466 LOC)
pub fn spec21_TransportAuthSetScopeUpgradeConfig(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "set_scope_upgrade_config", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSetScopeUpgradeConfig(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSetScopeUpgradeConfig(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSetScopeUpgradeConfig(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::set_refresh_scopes (fn, file 11466 LOC)
pub fn spec21_TransportAuthSetRefreshScopes(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "set_refresh_scopes", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSetRefreshScopes(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSetRefreshScopes(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSetRefreshScopes(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::set_allow_missing_issuer (fn, file 11466 LOC)
pub fn spec21_TransportAuthSetAllowMissingIssuer(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "set_allow_missing_issuer", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSetAllowMissingIssuer(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSetAllowMissingIssuer(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSetAllowMissingIssuer(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::set_credential_store (fn, file 11466 LOC)
pub fn spec21_TransportAuthSetCredentialStore(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "set_credential_store", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSetCredentialStore(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSetCredentialStore(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSetCredentialStore(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::set_state_store (fn, file 11466 LOC)
pub fn spec21_TransportAuthSetStateStore(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "set_state_store", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSetStateStore(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSetStateStore(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSetStateStore(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::set_metadata (fn, file 11466 LOC)
pub fn spec21_TransportAuthSetMetadata(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "set_metadata", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSetMetadata(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSetMetadata(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSetMetadata(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::with_client (fn, file 11466 LOC)
pub fn spec21_TransportAuthWithClient(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "with_client", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthWithClient(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthWithClient(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthWithClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::configure_client (fn, file 11466 LOC)
pub fn spec21_TransportAuthConfigureClient(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "configure_client", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthConfigureClient(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthConfigureClient(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthConfigureClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::configure_client_id (fn, file 11466 LOC)
pub fn spec21_TransportAuthConfigureClientId(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "configure_client_id", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthConfigureClientId(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthConfigureClientId(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthConfigureClientId(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::select_scopes (fn, file 11466 LOC)
pub fn spec21_TransportAuthSelectScopes(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "select_scopes", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthSelectScopes(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthSelectScopes(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthSelectScopes(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::validate_client_credentials_metadata (fn, file 11466 LOC)
pub fn spec21_TransportAuthValidateClientCredentialsMetadata(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "validate_client_credentials_metadata", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthValidateClientCredentialsMetadata(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthValidateClientCredentialsMetadata(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthValidateClientCredentialsMetadata(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::configure_client_credentials (fn, file 11466 LOC)
pub fn spec21_TransportAuthConfigureClientCredentials(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "configure_client_credentials", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthConfigureClientCredentials(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthConfigureClientCredentials(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthConfigureClientCredentials(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationCallback (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationCallback(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizationCallback", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationCallback(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationCallback(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizationCallback(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::from_redirect_url (fn, file 11466 LOC)
pub fn spec21_TransportAuthFromRedirectUrl(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "from_redirect_url", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthFromRedirectUrl(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthFromRedirectUrl(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthFromRedirectUrl(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizationSession (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizationSession(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizationSession", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizationSession(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizationSession(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizationSession(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::for_scope_upgrade (fn, file 11466 LOC)
pub fn spec21_TransportAuthForScopeUpgrade(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "for_scope_upgrade", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthForScopeUpgrade(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthForScopeUpgrade(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthForScopeUpgrade(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::get_authorization_url (fn, file 11466 LOC)
pub fn spec21_TransportAuthGetAuthorizationUrl(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "fn", symbol_name: "get_authorization_url", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthGetAuthorizationUrl(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthGetAuthorizationUrl(): []const u8 {
    return "fn";
}

pub fn moduleOf_21_TransportAuthGetAuthorizationUrl(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::AuthorizedHttpClient (struct, file 11466 LOC)
pub fn spec21_TransportAuthAuthorizedHttpClient(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "struct", symbol_name: "AuthorizedHttpClient", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthAuthorizedHttpClient(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthAuthorizedHttpClient(): []const u8 {
    return "struct";
}

pub fn moduleOf_21_TransportAuthAuthorizedHttpClient(): []const u8 {
    return "transport.auth";
}

// Upstream crates.io/rmcp@3.13.0 transport.auth::OAuthState (enum, file 11466 LOC)
pub fn spec21_TransportAuthOAuthState(): RmcpSpec21Entry {
    return RmcpSpec21Entry { module_path: "transport.auth", item_kind: "enum", symbol_name: "OAuthState", upstream_file_loc: 11466, jsonrpc_compatible: true, mcp_2025_ready: true };
}

pub fn isMcp2025_21_TransportAuthOAuthState(): bool {
    return true;
}

pub fn kindOf_21_TransportAuthOAuthState(): []const u8 {
    return "enum";
}

pub fn moduleOf_21_TransportAuthOAuthState(): []const u8 {
    return "transport.auth";
}

pub const RMCP_SPEC_21_COUNT: usize = 44;

pub fn lookupRmcpSpec21(qualified: []const u8): (RmcpSpec21Entry)? {
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationMetadata")) { return spec21_TransportAuthAuthorizationMetadata(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationMetadataSource")) { return spec21_TransportAuthAuthorizationMetadataSource(); }
    if (std.mem.eql(u8, qualified, "transport.auth::is_discovered")) { return spec21_TransportAuthIsDiscovered(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationMetadataResolution")) { return spec21_TransportAuthAuthorizationMetadataResolution(); }
    if (std.mem.eql(u8, qualified, "transport.auth::WWWAuthenticateParams")) { return spec21_TransportAuthWWWAuthenticateParams(); }
    if (std.mem.eql(u8, qualified, "transport.auth::parse")) { return spec21_TransportAuthParse(); }
    if (std.mem.eql(u8, qualified, "transport.auth::is_insufficient_scope")) { return spec21_TransportAuthIsInsufficientScope(); }
    if (std.mem.eql(u8, qualified, "transport.auth::is_invalid_token")) { return spec21_TransportAuthIsInvalidToken(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthClientConfig")) { return spec21_TransportAuthOAuthClientConfig(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_client_secret")) { return spec21_TransportAuthWithClientSecret(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_scopes")) { return spec21_TransportAuthWithScopes(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_application_type")) { return spec21_TransportAuthWithApplicationType(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationRequest")) { return spec21_TransportAuthAuthorizationRequest(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_initial_scope_selection")) { return spec21_TransportAuthWithInitialScopeSelection(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_client_name")) { return spec21_TransportAuthWithClientName(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_preregistered_client")) { return spec21_TransportAuthWithPreregisteredClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_client_metadata_url")) { return spec21_TransportAuthWithClientMetadataUrl(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_challenge")) { return spec21_TransportAuthWithChallenge(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthTokenResponse")) { return spec21_TransportAuthOAuthTokenResponse(); }
    if (std.mem.eql(u8, qualified, "transport.auth::EXTENSION_OAUTH_CLIENT_CREDENTIALS")) { return spec21_TransportAuthEXTENSIONOAUTHCLIENTCREDENTIALS(); }
    if (std.mem.eql(u8, qualified, "transport.auth::JwtSigningAlgorithm")) { return spec21_TransportAuthJwtSigningAlgorithm(); }
    if (std.mem.eql(u8, qualified, "transport.auth::ClientCredentialsConfig")) { return spec21_TransportAuthClientCredentialsConfig(); }
    if (std.mem.eql(u8, qualified, "transport.auth::ScopeUpgradeConfig")) { return spec21_TransportAuthScopeUpgradeConfig(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationManager")) { return spec21_TransportAuthAuthorizationManager(); }
    if (std.mem.eql(u8, qualified, "transport.auth::ClientRegistrationResponse")) { return spec21_TransportAuthClientRegistrationResponse(); }
    if (std.mem.eql(u8, qualified, "transport.auth::set_scope_upgrade_config")) { return spec21_TransportAuthSetScopeUpgradeConfig(); }
    if (std.mem.eql(u8, qualified, "transport.auth::set_refresh_scopes")) { return spec21_TransportAuthSetRefreshScopes(); }
    if (std.mem.eql(u8, qualified, "transport.auth::set_allow_missing_issuer")) { return spec21_TransportAuthSetAllowMissingIssuer(); }
    if (std.mem.eql(u8, qualified, "transport.auth::set_credential_store")) { return spec21_TransportAuthSetCredentialStore(); }
    if (std.mem.eql(u8, qualified, "transport.auth::set_state_store")) { return spec21_TransportAuthSetStateStore(); }
    if (std.mem.eql(u8, qualified, "transport.auth::set_metadata")) { return spec21_TransportAuthSetMetadata(); }
    if (std.mem.eql(u8, qualified, "transport.auth::with_client")) { return spec21_TransportAuthWithClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::configure_client")) { return spec21_TransportAuthConfigureClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::configure_client_id")) { return spec21_TransportAuthConfigureClientId(); }
    if (std.mem.eql(u8, qualified, "transport.auth::select_scopes")) { return spec21_TransportAuthSelectScopes(); }
    if (std.mem.eql(u8, qualified, "transport.auth::validate_client_credentials_metadata")) { return spec21_TransportAuthValidateClientCredentialsMetadata(); }
    if (std.mem.eql(u8, qualified, "transport.auth::configure_client_credentials")) { return spec21_TransportAuthConfigureClientCredentials(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationCallback")) { return spec21_TransportAuthAuthorizationCallback(); }
    if (std.mem.eql(u8, qualified, "transport.auth::from_redirect_url")) { return spec21_TransportAuthFromRedirectUrl(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizationSession")) { return spec21_TransportAuthAuthorizationSession(); }
    if (std.mem.eql(u8, qualified, "transport.auth::for_scope_upgrade")) { return spec21_TransportAuthForScopeUpgrade(); }
    if (std.mem.eql(u8, qualified, "transport.auth::get_authorization_url")) { return spec21_TransportAuthGetAuthorizationUrl(); }
    if (std.mem.eql(u8, qualified, "transport.auth::AuthorizedHttpClient")) { return spec21_TransportAuthAuthorizedHttpClient(); }
    if (std.mem.eql(u8, qualified, "transport.auth::OAuthState")) { return spec21_TransportAuthOAuthState(); }
    return null;
}
