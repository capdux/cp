// packages/google-gax/src/client_universe.cp
// Google Cloud Universe Domain validation (AIP-4115), regional/multi-regional endpoints,
// and Private Service Connect (PSC) host helpers.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { DEFAULT_UNIVERSE_DOMAIN } from "./grpc_fallback.cp";

/// Validate a Google Cloud universe domain string (lowercase DNS labels separated by `.`).
pub fn isValidUniverseDomain(raw: string): bool {
    const s = trim(raw);
    if (s.len < 3 || s.len > 253) return false;
    if (s[0] == '.' || s[s.len - 1] == '.') return false;
    let hasDot = false;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '.') {
            if (i > 0 && s[i - 1] == '.') return false;
            hasDot = true;
        } else {
            const ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-';
            if (!ok) return false;
        }
        i += 1;
    }
    return hasDot;
}

/// Universe endpoint configuration for sovereign / TPC / standard Google Cloud universes.
pub struct UniverseConfig {
    pub universeDomain: string = DEFAULT_UNIVERSE_DOMAIN;
    pub servicePrefix: string = "";
    pub region: string = "";
    pub useMtls: bool = false;
    pub useRep: bool = false; // Regional Endpoint (REP): <service>.<region>.rep.<universe>

    /// Format the canonical API host for this universe configuration.
    pub fn buildHost(alloc: std.mem.Allocator): []u8! {
        const dom = if (_.universeDomain.len > 0) _.universeDomain else DEFAULT_UNIVERSE_DOMAIN;
        if (_.useRep && _.region.len > 0) {
            return std.fmt.allocPrint(alloc, "{s}.{s}.rep.{s}", .{ _.servicePrefix, _.region, dom });
        }
        if (_.region.len > 0) {
            if (_.useMtls) {
                return std.fmt.allocPrint(alloc, "{s}-{s}.mtls.{s}", .{ _.region, _.servicePrefix, dom });
            }
            return std.fmt.allocPrint(alloc, "{s}-{s}.{s}", .{ _.region, _.servicePrefix, dom });
        }
        if (_.useMtls) {
            return std.fmt.allocPrint(alloc, "{s}.mtls.{s}", .{ _.servicePrefix, dom });
        }
        return std.fmt.allocPrint(alloc, "{s}.{s}", .{ _.servicePrefix, dom });
    }
}

/// Check if a host targets Google Private Service Connect (`*.p.googleapis.com`).
pub fn isPrivateServiceConnectHost(host: string): bool {
    return std.mem.endsWith(u8, trim(host), ".p.googleapis.com");
}

/// Check if a host targets a Google Cloud Regional Endpoint (`*.rep.<domain>`).
pub fn isRegionalRepHost(host: string): bool {
    return std.mem.indexOf(u8, host, ".rep.") != null;
}

/// Build a standard location-prefixed regional endpoint (`<region>-<service>.<universeDomain>`).
pub fn buildRegionalEndpoint(alloc: std.mem.Allocator, region: string, service: string, universeDomain: string): []u8! {
    const dom = if (universeDomain.len > 0) universeDomain else DEFAULT_UNIVERSE_DOMAIN;
    if (region.len == 0) {
        return std.fmt.allocPrint(alloc, "{s}.{s}", .{ service, dom });
    }
    return std.fmt.allocPrint(alloc, "{s}-{s}.{s}", .{ region, service, dom });
}

/// Extract the universe domain suffix from a standard `<service>.<universe>` host.
pub fn extractUniverseFromHost(host: string): string {
    const s = trim(host);
    if (dot := std.mem.indexOfScalar(u8, s, '.')) {
        const rest = s[dot + 1 ..];
        if (std.mem.startsWith(u8, rest, "mtls.")) {
            return rest["mtls.".len..];
        }
        return rest;
    }
    return DEFAULT_UNIVERSE_DOMAIN;
}

/// Check if two universe domains match case-insensitively (defaulting empty to `googleapis.com`).
pub fn universeDomainsEqual(a: string, b: string): bool {
    const ua = if (a.len > 0) a else DEFAULT_UNIVERSE_DOMAIN;
    const ub = if (b.len > 0) b else DEFAULT_UNIVERSE_DOMAIN;
    return eqIgnoreCase(ua, ub);
}

/// Resolve OAuth2 token endpoint for a given universe domain (`https://oauth2.<universe>/token`).
pub fn buildUniverseTokenUri(alloc: std.mem.Allocator, universeDomain: string): []u8! {
    const dom = if (universeDomain.len > 0) universeDomain else DEFAULT_UNIVERSE_DOMAIN;
    return std.fmt.allocPrint(alloc, "https://oauth2.{s}/token", .{ dom });
}

/// Resolve STS token exchange endpoint for a given universe domain (`https://sts.<universe>/v1/token`).
pub fn buildUniverseStsUri(alloc: std.mem.Allocator, universeDomain: string): []u8! {
    const dom = if (universeDomain.len > 0) universeDomain else DEFAULT_UNIVERSE_DOMAIN;
    return std.fmt.allocPrint(alloc, "https://sts.{s}/v1/token", .{ dom });
}

/// Resolve IAM Credentials endpoint for a given universe domain.
pub fn buildUniverseIamCredsHost(alloc: std.mem.Allocator, universeDomain: string): []u8! {
    const dom = if (universeDomain.len > 0) universeDomain else DEFAULT_UNIVERSE_DOMAIN;
    return std.fmt.allocPrint(alloc, "iamcredentials.{s}", .{ dom });
}

/// Check if a service host uses the restricted/private VIP (`restricted.googleapis.com` / `private.googleapis.com`).
pub fn isVpcScRestrictedHost(host: string): bool {
    const s = trim(host);
    return eqIgnoreCase(s, "restricted.googleapis.com") || eqIgnoreCase(s, "private.googleapis.com");
}

/// Check whether `host` is a default public Google API host.
pub fn isDefaultPublicUniverse(universeDomain: string): bool {
    if (universeDomain.len == 0) return true;
    return eqIgnoreCase(trim(universeDomain), DEFAULT_UNIVERSE_DOMAIN);
}

/// Resolve canonical HTTPS base URL for a service & universe configuration.
pub fn buildUniverseBaseUrl(alloc: std.mem.Allocator, cfg: UniverseConfig, port: u16): []u8! {
    const host = try cfg.buildHost(alloc);
    defer { unsafe { alloc.free(host); } }
    if (port == 0 || port == 443) {
        return std.fmt.allocPrint(alloc, "https://{s}", .{ host });
    }
    return std.fmt.allocPrint(alloc, "https://{s}:{d}", .{ host, port });
}

/// Check if an endpoint string explicitly specifies a non-default TCP port.
pub fn hasExplicitPort(endpoint: string): bool {
    const s = trim(endpoint);
    if (colon := std.mem.lastIndexOfScalar(u8, s, ':')) {
        if (colon + 1 < s.len) {
            const parsed = std.fmt.parseInt(u16, s[colon + 1 ..], 10) catch return false;
            return parsed > 0;
        }
    }
    return false;
}
