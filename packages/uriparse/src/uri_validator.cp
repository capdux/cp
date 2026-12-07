// Strict RFC 3986 URI security & boundary validation policy checker.
const std = @import("std");
import { URI } from "./uri.cp";
import { HostKind } from "./authority.cp";

/// Policy violation categories reported by `validateUriPolicy`.
pub enum PolicyViolation {
    None,
    ExceedsMaxLength,
    DisallowedScheme,
    CredentialsNotAllowed,
    MissingAuthority,
    PrivateOrLoopbackHost,
    LinkLocalOrMetadataHost,
    DisallowedPort,
    PathTraversalDetected,
    FragmentNotAllowed,
}

/// Configurable validation policy for outbound/inbound URI boundary checks.
pub struct UriPolicy {
    pub max_length: usize,
    pub allow_http: bool,
    pub allow_https: bool,
    pub allow_credentials: bool,
    pub allow_private_ips: bool,
    pub allow_loopback: bool,
    pub allow_fragments: bool,
    pub require_authority: bool,
    pub forbid_dot_segments: bool,
    pub allowed_ports: []const u16,

    /// Strict production default policy for outbound web requests (HTTPS only, no private/loopback/metadata hosts, no credentials).
    pub static fn strictOutbound(): UriPolicy {
        return UriPolicy {
            max_length: 2048,
            allow_http: false,
            allow_https: true,
            allow_credentials: false,
            allow_private_ips: false,
            allow_loopback: false,
            allow_fragments: false,
            require_authority: true,
            forbid_dot_segments: true,
            allowed_ports: &.{},
        };
    }

    /// Permissive development policy allowing HTTP/HTTPS and localhost.
    pub static fn permissiveWeb(): UriPolicy {
        return UriPolicy {
            max_length: 8192,
            allow_http: true,
            allow_https: true,
            allow_credentials: false,
            allow_private_ips: true,
            allow_loopback: true,
            allow_fragments: true,
            require_authority: true,
            forbid_dot_segments: false,
            allowed_ports: &.{},
        };
    }
}

/// Result of evaluating a `URI` against a `UriPolicy`.
pub struct PolicyResult {
    pub ok: bool,
    pub violation: PolicyViolation,

    pub static fn pass(): PolicyResult {
        return PolicyResult { ok: true, violation: .None };
    }

    pub static fn fail(v: PolicyViolation): PolicyResult {
        return PolicyResult { ok: false, violation: v };
    }
}

/// Checks if an IPv4 address falls in RFC 3927 link-local (`169.254.0.0/16`) or CGNAT (`100.64.0.0/10`)
/// or cloud metadata ranges.
pub fn isLinkLocalOrSpecialIpv4(octets: [4]u8): bool {
    if (octets[0] == 169 && octets[1] == 254) return true;
    if (octets[0] == 100 && octets[1] >= 64 && octets[1] <= 127) return true;
    if (octets[0] == 0) return true;
    if (octets[0] >= 224) return true; // multicast / reserved
    return false;
}

/// Checks if an IPv6 address is link-local (`fe80::/10`), unique-local (`fc00::/7`), or unspecified (`::`).
pub fn isPrivateOrLinkLocalIpv6(segs: [8]u16): bool {
    if ((segs[0] & 0xfe00) == 0xfc00) return true; // fc00::/7 unique local
    if ((segs[0] & 0xffc0) == 0xfe80) return true; // fe80::/10 link-local
    if (segs[0] == 0 && segs[1] == 0 && segs[2] == 0 && segs[3] == 0 &&
        segs[4] == 0 && segs[5] == 0 && segs[6] == 0 && segs[7] == 0)
    {
        return true;
    }
    return false;
}

/// Evaluates `uri` against `policy` and returns a `PolicyResult`.
pub fn validateUriPolicy(uri: *const URI, raw_len: usize, policy: UriPolicy): PolicyResult {
    if (raw_len > policy.max_length) {
        return PolicyResult.fail(.ExceedsMaxLength);
    }

    const sc = uri.scheme();
    const is_http = sc.eqlStr("http");
    const is_https = sc.eqlStr("https");
    if ((is_http && !policy.allow_http) || (is_https && !policy.allow_https) || (!is_http && !is_https)) {
        return PolicyResult.fail(.DisallowedScheme);
    }

    if (!policy.allow_fragments && uri.hasFragment()) {
        return PolicyResult.fail(.FragmentNotAllowed);
    }

    if (policy.forbid_dot_segments) {
        const segs = uri.path().segments();
        for (i of 0..segs.len) {
            if (segs[i].isDot() || segs[i].isDotDot()) {
                return PolicyResult.fail(.PathTraversalDetected);
            }
        }
    }

    const auth_opt = uri.authority();
    if (auth_opt == null) {
        if (policy.require_authority) return PolicyResult.fail(.MissingAuthority);
        return PolicyResult.pass();
    }
    const auth = auth_opt.?;

    if (!policy.allow_credentials && (auth.hasUsername() || auth.hasPassword())) {
        return PolicyResult.fail(.CredentialsNotAllowed);
    }

    if (policy.allowed_ports.len > 0) {
        const eff_port = auth.port orelse sc.defaultPort();
        if (ep := eff_port) {
            let port_ok = false;
            for (i of 0..policy.allowed_ports.len) {
                if (policy.allowed_ports[i] == ep) {
                    port_ok = true;
                    break;
                }
            }
            if (!port_ok) return PolicyResult.fail(.DisallowedPort);
        }
    }

    switch (auth.host.kind) {
        .IPv4 => {
            if (!policy.allow_loopback && auth.host.ipv4.isLoopback()) {
                return PolicyResult.fail(.PrivateOrLoopbackHost);
            }
            if (!policy.allow_private_ips && auth.host.ipv4.isPrivate()) {
                return PolicyResult.fail(.PrivateOrLoopbackHost);
            }
            if (!policy.allow_private_ips && isLinkLocalOrSpecialIpv4(auth.host.ipv4.octets)) {
                return PolicyResult.fail(.LinkLocalOrMetadataHost);
            }
        },
        .IPv6 => {
            if (!policy.allow_loopback && auth.host.ipv6.isLoopback()) {
                return PolicyResult.fail(.PrivateOrLoopbackHost);
            }
            if (!policy.allow_private_ips && isPrivateOrLinkLocalIpv6(auth.host.ipv6.segments)) {
                return PolicyResult.fail(.LinkLocalOrMetadataHost);
            }
        },
        .RegisteredName => {
            const rn = auth.host.reg_name.asStr();
            if (!policy.allow_loopback && (std.ascii.eqlIgnoreCase(rn, "localhost") || std.ascii.endsWithIgnoreCase(rn, ".localhost"))) {
                return PolicyResult.fail(.PrivateOrLoopbackHost);
            }
        },
    }

    return PolicyResult.pass();
}

/// Convenience one-shot helper: parses `raw_uri` strictly and validates against `policy`.
pub fn checkUriStringPolicy(alloc: std.mem.Allocator, raw_uri: []const u8, policy: UriPolicy): !PolicyResult {
    let u = try URI.parse(alloc, raw_uri);
    defer u.deinit();
    return validateUriPolicy(&u, raw_uri.len, policy);
}
