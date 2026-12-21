// packages/google-gax/src/auth_jwt.cp
// Google Cloud Service Account JWT, Base64URL encoding, ADC source discovery,
// GCE Metadata Server URL builders, and IAM impersonation helpers.

const std = @import("std");
import { Base64 } from "cap:encoding";

/// Standard Google Cloud Compute Engine Metadata Server base URL.
pub const METADATA_SERVER_HOST: string = "metadata.google.internal";
pub const METADATA_FLAVOR_HEADER: string = "Metadata-Flavor";
pub const METADATA_FLAVOR_VALUE: string = "Google";

/// Application Default Credentials (ADC) discovery source.
pub enum AdcSourceKind {
    None = 0,
    EnvCredentialsFile = 1,
    WellKnownUserCreds = 2,
    MetadataServer = 3,
    ExplicitOptions = 4,
}

/// Base64URL encode without trailing `=` padding (RFC 7515 / JWT).
pub fn base64UrlEncode(alloc: std.mem.Allocator, input: []const u8): []u8! {
    const stdB64 = try Base64.encodeAlloc(alloc, input);
    defer { unsafe { alloc.free(stdB64); } }

    let len = stdB64.len;
    while (len > 0 && stdB64[len - 1] == '=') {
        len -= 1;
    }
    let out = try unsafe { alloc.alloc(u8, len) };
    let i: usize = 0;
    while (i < len) {
        const ch = stdB64[i];
        if (ch == '+') {
            out[i] = '-';
        } else if (ch == '/') {
            out[i] = '_';
        } else {
            out[i] = ch;
        }
        i += 1;
    }
    return out;
}

/// Base64URL decode (restoring `+`, `/`, and `=` padding).
pub fn base64UrlDecode(alloc: std.mem.Allocator, input: string): []u8! {
    const rem = input.len % 4;
    const padLen: usize = if (rem == 0) 0 else (4 - rem);
    let buf = try unsafe { alloc.alloc(u8, input.len + padLen) };
    defer { unsafe { alloc.free(buf); } }
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '-') {
            buf[i] = '+';
        } else if (ch == '_') {
            buf[i] = '/';
        } else {
            buf[i] = ch;
        }
        i += 1;
    }
    let p: usize = 0;
    while (p < padLen) {
        buf[input.len + p] = '=';
        p += 1;
    }
    return Base64.decodeAlloc(alloc, buf);
}

/// Google Service Account JSON key metadata.
pub struct ServiceAccountInfo {
    pub projectId: string = "";
    pub clientEmail: string = "";
    pub privateKeyId: string = "";
    pub tokenUri: string = "https://oauth2.googleapis.com/token";
    pub universeDomain: string = "googleapis.com";
}

/// Self-signed JWT claims for direct Google API authentication (AIP-4111).
pub struct SelfSignedJwtClaims {
    pub iss: string = "";
    pub sub: string = "";
    pub aud: string = "";
    pub iat: i64 = 0;
    pub exp: i64 = 0;
    pub scope: string = "";
}

/// Build the unsigned `<base64url(header)>.<base64url(claims)>` JWT signing input for RS256.
pub fn buildJwtSigningInput(
    alloc: std.mem.Allocator,
    keyId: string,
    claims: SelfSignedJwtClaims,
): []u8! {
    const headerJson = if (keyId.len > 0)
        try std.fmt.allocPrint(alloc, "{{\"alg\":\"RS256\",\"typ\":\"JWT\",\"kid\":\"{s}\"}}", .{ keyId })
    else
        try unsafe { alloc.dupe(u8, "{\"alg\":\"RS256\",\"typ\":\"JWT\"}") };
    defer { unsafe { alloc.free(headerJson); } }

    const claimsJson = if (claims.scope.len > 0)
        try std.fmt.allocPrint(
            alloc,
            "{{\"iss\":\"{s}\",\"sub\":\"{s}\",\"aud\":\"{s}\",\"scope\":\"{s}\",\"iat\":{d},\"exp\":{d}}}",
            .{ claims.iss, claims.sub, claims.aud, claims.scope, claims.iat, claims.exp },
        )
    else
        try std.fmt.allocPrint(
            alloc,
            "{{\"iss\":\"{s}\",\"sub\":\"{s}\",\"aud\":\"{s}\",\"iat\":{d},\"exp\":{d}}}",
            .{ claims.iss, claims.sub, claims.aud, claims.iat, claims.exp },
        );
    defer { unsafe { alloc.free(claimsJson); } }

    const h64 = try base64UrlEncode(alloc, headerJson);
    defer { unsafe { alloc.free(h64); } }
    const c64 = try base64UrlEncode(alloc, claimsJson);
    defer { unsafe { alloc.free(c64); } }

    return std.fmt.allocPrint(alloc, "{s}.{s}", .{ h64, c64 });
}

/// Determine ADC discovery source priority given environment availability.
pub fn resolveAdcSource(
    hasExplicitCreds: bool,
    envCredsPath: string,
    hasWellKnownFile: bool,
    onGceMetadata: bool,
): AdcSourceKind {
    if (hasExplicitCreds) return AdcSourceKind.ExplicitOptions;
    if (envCredsPath.len > 0) return AdcSourceKind.EnvCredentialsFile;
    if (hasWellKnownFile) return AdcSourceKind.WellKnownUserCreds;
    if (onGceMetadata) return AdcSourceKind.MetadataServer;
    return AdcSourceKind.None;
}

/// Build GCE Metadata Server access-token URL for a service account (`"default"` or email).
pub fn buildMetadataTokenUrl(alloc: std.mem.Allocator, serviceAccount: string, scopesCsv: string): []u8! {
    const sa = if (serviceAccount.len > 0) serviceAccount else "default";
    if (scopesCsv.len > 0) {
        return std.fmt.allocPrint(
            alloc,
            "http://{s}/computeMetadata/v1/instance/service-accounts/{s}/token?scopes={s}",
            .{ METADATA_SERVER_HOST, sa, scopesCsv },
        );
    }
    return std.fmt.allocPrint(
        alloc,
        "http://{s}/computeMetadata/v1/instance/service-accounts/{s}/token",
        .{ METADATA_SERVER_HOST, sa },
    );
}

/// Build GCE Metadata Server project-id discovery URL.
pub fn buildMetadataProjectIdUrl(alloc: std.mem.Allocator): []u8! {
    return std.fmt.allocPrint(alloc, "http://{s}/computeMetadata/v1/project/project-id", .{ METADATA_SERVER_HOST });
}

/// Build IAM Credentials API `generateAccessToken` impersonation URL.
pub fn buildImpersonationTokenUrl(alloc: std.mem.Allocator, targetServiceAccount: string, universeDomain: string): []u8! {
    const dom = if (universeDomain.len > 0) universeDomain else "googleapis.com";
    return std.fmt.allocPrint(
        alloc,
        "https://iamcredentials.{s}/v1/projects/-/serviceAccounts/{s}:generateAccessToken",
        .{ dom, targetServiceAccount },
    );
}
