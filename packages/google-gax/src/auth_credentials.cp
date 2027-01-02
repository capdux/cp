// packages/google-gax/src/auth_credentials.cp
// Google Cloud Auth, CallCredentials, MetadataMap, OAuth2 TokenCache, Universe Domain validation,
// mTLS endpoint policy, and gRPC ServiceConfig retry/timeout policy parser.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { Status, parseStatus } from "./status.cp";
import { BackoffSettings } from "./gax_settings.cp";
import { DEFAULT_UNIVERSE_DOMAIN } from "./grpc_fallback.cp";

/// Single gRPC metadata key-value entry (`grpc.Metadata`).
pub struct MetadataEntry {
    pub key: string = "";
    pub value: string = "";
    pub isBinary: bool = false;
}

/// Ordered multi-value gRPC Metadata container (`src/grpc.js`).
pub struct MetadataMap {
    pub entries: ManagedVec<MetadataEntry>? = null;

    pub static fn init(): MetadataMap {
        return MetadataMap{ entries: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.entries != null) {
            const v = &_.entries.?;
            v.deinit();
            _.entries = null;
        }
    }

    pub fn add(*_, alloc: std.mem.Allocator, key: string, value: string): void! {
        if (_.entries == null) {
            _.entries = ManagedVec<MetadataEntry>.init(alloc);
        }
        const v = &_.entries.?;
        try v.push(MetadataEntry{
            key: key,
            value: value,
            isBinary: std.mem.endsWith(u8, key, "-bin"),
        });
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: string, value: string): void! {
        if (_.entries != null) {
            const v = &_.entries.?;
            const items = v.asMutSlice();
            let i: usize = 0;
            while (i < items.len) {
                if (eqIgnoreCase(items[i].key, key)) {
                    items[i].value = value;
                    return;
                }
                i += 1;
            }
        }
        try _.add(alloc, key, value);
    }

    pub fn getFirst(key: string): string? {
        if (_.entries != null) {
            const items = _.entries.?.asSlice();
            let i: usize = 0;
            while (i < items.len) {
                if (eqIgnoreCase(items[i].key, key)) return items[i].value;
                i += 1;
            }
        }
        return null;
    }

    pub fn remove(*_, key: string): usize {
        let removed: usize = 0;
        if (_.entries != null) {
            const v = &_.entries.?;
            let i: usize = 0;
            while (i < v.length()) {
                if (eqIgnoreCase(v.asSlice()[i].key, key)) {
                    * = v.orderedRemove(i);
                    removed += 1;
                } else {
                    i += 1;
                }
            }
        }
        return removed;
    }

    pub fn mergeFrom(*_, alloc: std.mem.Allocator, other: MetadataMap): void! {
        if (other.entries != null) {
            const items = other.entries.?.asSlice();
            if (_.entries == null) {
                _.entries = ManagedVec<MetadataEntry>.init(alloc);
            }
            const v = &_.entries.?;
            let i: usize = 0;
            while (i < items.len) {
                try v.push(items[i]);
                i += 1;
            }
        }
    }

    pub fn count(): usize {
        if (_.entries != null) return _.entries.?.length();
        return 0;
    }
}

/// OAuth2 Bearer Access Token with expiration tracking.
pub struct OAuth2Token {
    pub accessToken: string = "";
    pub tokenType: string = "Bearer";
    pub expiresAtMs: u64 = 0;
    pub universeDomain: string = DEFAULT_UNIVERSE_DOMAIN;
    pub quotaProjectId: string = "";

    /// Check if token is valid with a safety skew buffer (default 60 seconds).
    pub fn isValidAt(nowMs: u64, skewMs: u64): bool {
        if (_.accessToken.len == 0) return false;
        if (_.expiresAtMs == 0) return true;
        return nowMs + skewMs < _.expiresAtMs;
    }

    pub fn formatAuthHeader(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "{s} {s}", .{ _.tokenType, _.accessToken });
    }
}

/// Authentication credential strategy (`CallCredentials` in `src/grpc.js`).
pub enum CredentialKind {
    None = 0,
    OAuth2Bearer = 1,
    ApiKey = 2,
    MtlsCertificate = 3,
    ExternalAccount = 4,
}

/// Cached OAuth2 / API-key credential provider with universe-domain validation.
pub struct CredentialsProvider {
    pub kind: CredentialKind;
    pub cachedToken: OAuth2Token;
    pub apiKey: string;
    pub clientUniverseDomain: string;
    pub quotaProjectId: string;
    pub refreshCount: u64;

    pub static fn withToken(token: OAuth2Token, clientUniverse: string): CredentialsProvider {
        return CredentialsProvider{
            kind: CredentialKind.OAuth2Bearer,
            cachedToken: token,
            apiKey: "",
            clientUniverseDomain: if (clientUniverse.len > 0) clientUniverse else DEFAULT_UNIVERSE_DOMAIN,
            quotaProjectId: token.quotaProjectId,
            refreshCount: 0,
        };
    }

    pub static fn withApiKey(apiKey: string, quotaProjectId: string): CredentialsProvider {
        return CredentialsProvider{
            kind: CredentialKind.ApiKey,
            cachedToken: OAuth2Token{},
            apiKey: apiKey,
            clientUniverseDomain: DEFAULT_UNIVERSE_DOMAIN,
            quotaProjectId: quotaProjectId,
            refreshCount: 0,
        };
    }

    /// Validate that credential universe domain matches client universe domain (AIP-4115).
    pub fn validateUniverseDomain(): bool {
        if (_.kind != CredentialKind.OAuth2Bearer) return true;
        if (_.cachedToken.universeDomain.len == 0) return true;
        return eqIgnoreCase(_.cachedToken.universeDomain, _.clientUniverseDomain);
    }

    /// Apply auth & quota project headers onto a `MetadataMap`.
    pub fn applyToMetadata(*_, alloc: std.mem.Allocator, md: *MetadataMap, nowMs: u64): bool! {
        if (!_.validateUniverseDomain()) return false;
        switch (_.kind) {
            CredentialKind.OAuth2Bearer => {
                if (!_.cachedToken.isValidAt(nowMs, 60000)) return false;
                try md.set(alloc, "authorization", _.cachedToken.accessToken);
            },
            CredentialKind.ApiKey => {
                if (_.apiKey.len == 0) return false;
                try md.set(alloc, "x-goog-api-key", _.apiKey);
            },
            else => {},
        }
        if (_.quotaProjectId.len > 0) {
            try md.set(alloc, "x-goog-user-project", _.quotaProjectId);
        }
        return true;
    }

    pub fn updateToken(*_, newToken: OAuth2Token) {
        _.cachedToken = newToken;
        _.refreshCount += 1;
    }
}

/// mTLS mode selector (`GOOGLE_API_USE_MTLS_ENDPOINT` = `"never"` | `"auto"` | `"always"`).
pub enum MtlsEndpointMode {
    Never = 0,
    Auto = 1,
    Always = 2,
}

pub fn parseMtlsMode(raw: string): MtlsEndpointMode {
    const s = trim(raw);
    if (eqIgnoreCase(s, "never")) return MtlsEndpointMode.Never;
    if (eqIgnoreCase(s, "always")) return MtlsEndpointMode.Always;
    return MtlsEndpointMode.Auto;
}

/// Decide whether to route to the mTLS endpoint based on env policy & client cert availability (`src/grpc.js`).
pub fn shouldUseMtlsEndpoint(mode: MtlsEndpointMode, hasClientCert: bool, isCustomEndpoint: bool): bool {
    if (isCustomEndpoint) return false;
    return switch (mode) {
        MtlsEndpointMode.Never => false,
        MtlsEndpointMode.Always => true,
        MtlsEndpointMode.Auto => hasClientCert,
    };
}

/// gRPC channel keepalive & message size options (`grpc.ChannelOptions`).
pub struct GrpcChannelOptions {
    pub maxReceiveMessageLength: i64 = -1, // unlimited by default in google-gax
    pub maxSendMessageLength: i64 = -1,
    pub keepaliveTimeMs: u32 = 30000,
    pub keepaliveTimeoutMs: u32 = 10000,
    pub keepalivePermitWithoutCalls: bool = false,
    pub initialReconnectBackoffMs: u32 = 1000,
    pub maxReconnectBackoffMs: u32 = 120000,
    pub enableRetries: bool = true,
    pub primaryUserAgent: string = "google-gax/6.18.0",
}

/// Parse gRPC duration string (`"30s"`, `"0.5s"`, `"150ms"`) into milliseconds.
pub fn parseGrpcDurationMs(raw: string): u64? {
    const s = trim(raw);
    if (s.len == 0) return null;
    if (std.mem.endsWith(u8, s, "ms")) {
        return std.fmt.parseInt(u64, s[0 .. s.len - 2], 10) catch null;
    }
    if (std.mem.endsWith(u8, s, "s")) {
        const numStr = s[0 .. s.len - 1];
        if (dot := std.mem.indexOfScalar(u8, numStr, '.')) {
            const whole = std.fmt.parseInt(u64, numStr[0..dot], 10) catch return null;
            const fracStr = numStr[dot + 1 ..];
            let fracMs: u64 = 0;
            if (fracStr.len >= 3) {
                fracMs = std.fmt.parseInt(u64, fracStr[0..3], 10) catch 0;
            } else if (fracStr.len == 2) {
                fracMs = (std.fmt.parseInt(u64, fracStr, 10) catch 0) * 10;
            } else if (fracStr.len == 1) {
                fracMs = (std.fmt.parseInt(u64, fracStr, 10) catch 0) * 100;
            }
            return whole * 1000 + fracMs;
        }
        const whole = std.fmt.parseInt(u64, numStr, 10) catch return null;
        return whole * 1000;
    }
    return null;
}

/// gRPC ServiceConfig retry policy (`methodConfig[].retryPolicy`).
pub struct ServiceConfigRetryPolicy {
    pub maxAttempts: u32 = 5;
    pub initialBackoffMs: u64 = 100;
    pub maxBackoffMs: u64 = 60000;
    pub backoffMultiplier: f64 = 1.3;
    pub retryableCodes: ManagedVec<Status>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.retryableCodes != null) {
            const v = &_.retryableCodes.?;
            v.deinit();
            _.retryableCodes = null;
        }
    }

    pub fn toBackoffSettings(): BackoffSettings {
        return BackoffSettings{
            initialRetryDelayMillis: _.initialBackoffMs,
            retryDelayMultiplier: _.backoffMultiplier,
            maxRetryDelayMillis: _.maxBackoffMs,
            maxRetries: if (_.maxAttempts > 1) _.maxAttempts - 1 else 0,
        };
    }

    pub fn isRetryable(code: Status): bool {
        if (_.retryableCodes != null) {
            const items = _.retryableCodes.?.asSlice();
            let i: usize = 0;
            while (i < items.len) {
                if (items[i] == code) return true;
                i += 1;
            }
        }
        return false;
    }
}

/// Convert a comma-separated list of status names (`"UNAVAILABLE,DEADLINE_EXCEEDED"`) into `ServiceConfigRetryPolicy`.
pub fn buildRetryPolicyFromNames(
    alloc: std.mem.Allocator,
    maxAttempts: u32,
    initialBackoff: string,
    maxBackoff: string,
    multiplier: f64,
    codesCsv: string,
): ServiceConfigRetryPolicy! {
    let pol = ServiceConfigRetryPolicy{
        maxAttempts: maxAttempts,
        initialBackoffMs: parseGrpcDurationMs(initialBackoff) ?? 100,
        maxBackoffMs: parseGrpcDurationMs(maxBackoff) ?? 60000,
        backoffMultiplier: multiplier,
        retryableCodes: ManagedVec<Status>.init(alloc),
    };
    errdefer pol.deinit(alloc);

    let it = std.mem.splitScalar(u8, codesCsv, ',');
    while (tok := it.next()) {
        const cleaned = trim(tok);
        if (cleaned.len == 0) continue;
        const v = &pol.retryableCodes.?;
        try v.push(parseStatus(cleaned));
    }
    return pol;
}
