// Minimal RFC 3986 / Git-compatible URL parser and percent-encoding utilities.
//
// Ported 1:1 from `gix_url::simple_url` (crates.io/gix-url@0.41.0).

const std = @import("std");
import { UrlError } from "./scheme.cp";

/// A minimal parsed URL structure that extracts only what Git URLs require.
pub struct ParsedUrl {
    pub scheme: []const u8;
    pub username: []const u8;
    pub password: ([]const u8)?;
    pub host: ([]const u8)?;
    pub port: u16?;
    pub path: []const u8;
    /// The original path when it contains percent escapes, allowing lossless serialization.
    pub pathWithPercentEscapes: ([]const u8)?;

    /// Parse a URL string into its components.
    ///
    /// Expected format: `scheme://[user[:password]@]host[:port]/path`
    pub static fn parse(allocator: std.mem.Allocator, input: []const u8): ParsedUrl! {
        // Validate that the entire URL doesn't contain any whitespace (per RFC 3986)
        if (containsWhitespace(input) || !hasValidPercentEncoding(input)) {
            return UrlError.InvalidDomainCharacter;
        }

        // Find scheme by looking for first ':'
        const firstColon = std.mem.indexOfScalar(u8, input, ':') ?? return UrlError.RelativeUrlWithoutBase;
        const schemeStr = input[0..firstColon];
        if (!std.mem.startsWith(u8, input[firstColon..], "://")) {
            return UrlError.RelativeUrlWithoutBase;
        }
        const afterScheme = input[firstColon + 3..];

        // Check for empty or invalid scheme
        if (schemeStr.len == 0 || !std.ascii.isAlphabetic(schemeStr[0])) {
            return UrlError.RelativeUrlWithoutBase;
        }
        let si: usize = 0;
        while (si < schemeStr.len) {
            if (!isValidSchemeChar(schemeStr[si])) {
                return UrlError.RelativeUrlWithoutBase;
            }
            si += 1;
        }

        const isHttp = std.mem.eql(u8, schemeStr, "http") || std.mem.eql(u8, schemeStr, "https");

        // Git treats query and fragment delimiters as authority text outside HTTP URLs.
        let pathStart: usize = afterScheme.len;
        let pi: usize = 0;
        while (pi < afterScheme.len) {
            const c = afterScheme[pi];
            if (c == '/' || (isHttp && (c == '?' || c == '#'))) {
                pathStart = pi;
                break;
            }
            pi += 1;
        }

        const authority = afterScheme[0..pathStart];
        if (std.mem.indexOfScalar(u8, authority, '\\') != null) {
            return UrlError.InvalidDomainCharacter;
        }

        let decodedPath: []const u8 = "";
        let escapedPath: ([]const u8)? = null;
        if (pathStart < afterScheme.len) {
            const rawPath = afterScheme[pathStart..];
            decodedPath = percentDecodeUtf8(allocator, rawPath)?;
            if (std.mem.indexOfScalar(u8, rawPath, '%') != null) {
                escapedPath = unsafe { allocator.dupe(u8, rawPath) } catch return UrlError.OutOfMemory;
            }
        }

        const allowUnbracketedIpv6 = std.mem.eql(u8, schemeStr, "git") ||
            std.mem.eql(u8, schemeStr, "ssh") ||
            std.mem.eql(u8, schemeStr, "git+ssh") ||
            std.mem.eql(u8, schemeStr, "ssh+git");
        const strictAuthority = isHttp;

        let username: []const u8 = "";
        let password: ([]const u8)? = null;
        let host: ([]const u8)? = null;
        let port: u16? = null;

        if (atPos := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            const userInfo = authority[0..atPos];
            const hostPort = authority[atPos + 1..];

            if (colonPos := std.mem.indexOfScalar(u8, userInfo, ':')) {
                const userStr = userInfo[0..colonPos];
                const passStr = userInfo[colonPos + 1..];
                username = percentDecodeUtf8(allocator, userStr)?;
                if (passStr.len > 0) {
                    password = percentDecodeUtf8(allocator, passStr)?;
                }
            } else {
                username = percentDecodeUtf8(allocator, userInfo)?;
            }

            const hp = parseHostPort(allocator, hostPort, allowUnbracketedIpv6, strictAuthority)?;
            if (hp.host == null) {
                return UrlError.InvalidDomainCharacter;
            }
            host = hp.host;
            port = hp.port;
        } else {
            const hp = parseHostPort(allocator, authority, allowUnbracketedIpv6, strictAuthority)?;
            host = hp.host;
            port = hp.port;
        }

        const requiresHost = isHttp ||
            std.mem.eql(u8, schemeStr, "git") ||
            std.mem.eql(u8, schemeStr, "ssh") ||
            std.mem.eql(u8, schemeStr, "ftp") ||
            std.mem.eql(u8, schemeStr, "ftps");
        if (requiresHost && host == null) {
            return UrlError.SchemeRequiresHost;
        }

        const schemeDup = unsafe { allocator.dupe(u8, schemeStr) } catch return UrlError.OutOfMemory;
        return ParsedUrl {
            scheme: schemeDup,
            username: username,
            password: password,
            host: host,
            port: port,
            path: decodedPath,
            pathWithPercentEscapes: escapedPath,
        };
    }
}

/// Host and optional port parsed from a URL authority.
pub struct HostPort {
    pub host: ([]const u8)?;
    pub port: u16?;
}

/// Check if a byte is valid in a URL scheme: ASCII alphanumeric, `+`, `-`, or `.`.
pub fn isValidSchemeChar(c: u8): bool {
    return std.ascii.isAlphanumeric(c) || c == '+' || c == '-' || c == '.';
}

/// Return true if `input` contains any ASCII whitespace byte.
pub fn containsWhitespace(input: []const u8): bool {
    let i: usize = 0;
    while (i < input.len) {
        if (std.ascii.isWhitespace(input[i])) return true;
        i += 1;
    }
    return false;
}

/// Return true if every `%` in `input` is followed by two ASCII hex digits.
pub fn hasValidPercentEncoding(input: []const u8): bool {
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) return false;
            if (!std.ascii.isHex(input[i + 1]) || !std.ascii.isHex(input[i + 2])) {
                return false;
            }
            i += 3;
        } else {
            i += 1;
        }
    }
    return true;
}

/// Convert a single ASCII hex digit to its 0..15 numeric value.
fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Percent-decode arbitrary bytes without UTF-8 validation.
pub fn percentDecodeBytes(allocator: std.mem.Allocator, input: []const u8): ([]const u8)! {
    let buf = unsafe { allocator.alloc(u8, input.len) } catch return UrlError.OutOfMemory;
    let outLen: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    buf[outLen] = (hi << 4) | lo;
                    outLen += 1;
                    i += 3;
                    continue;
                }
            }
        }
        buf[outLen] = input[i];
        outLen += 1;
        i += 1;
    }
    return buf[0..outLen];
}

/// Return the decoded byte length of `input` when percent-decoded.
pub fn percentDecodedLen(input: []const u8): usize {
    let len: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len &&
            std.ascii.isHex(input[i + 1]) && std.ascii.isHex(input[i + 2]))
        {
            i += 3;
        } else {
            i += 1;
        }
        len += 1;
    }
    return len;
}

/// Decode a percent-encoded string and validate that the result is valid UTF-8.
pub fn percentDecodeUtf8(allocator: std.mem.Allocator, input: []const u8): ([]const u8)! {
    const decoded = percentDecodeBytes(allocator, input)?;
    if (!std.unicode.utf8ValidateSlice(decoded)) {
        return UrlError.InvalidDomainCharacter;
    }
    return decoded;
}

/// Return true if `b` must be percent-encoded in an HTTP path.
pub fn needsHttpPathEncode(b: u8): bool {
    if (b <= 0x1F || b >= 0x7F) return true;
    return b == ' ' || b == '"' || b == '%' || b == '<' || b == '>' ||
        b == '`' || b == '{' || b == '}';
}

/// Return true if `b` must be percent-encoded in URL userinfo.
pub fn needsUserinfoEncode(b: u8, encodeColon: bool): bool {
    if (b <= 0x1F || b >= 0x7F) return true;
    if (encodeColon && b == ':') return true;
    return b == ' ' || b == '"' || b == '#' || b == '%' || b == '/' ||
        b == '<' || b == '>' || b == '?' || b == '@' || b == '[' ||
        b == '\\' || b == ']' || b == '^' || b == '`' || b == '{' ||
        b == '|' || b == '}';
}

const HEX_UPPER: []const u8 = "0123456789ABCDEF";

/// Percent-encode `input` using HTTP path rules.
pub fn percentEncodeHttpPath(allocator: std.mem.Allocator, input: []const u8): ([]const u8)! {
    let extra: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (needsHttpPathEncode(input[i])) extra += 2;
        i += 1;
    }
    let out = unsafe { allocator.alloc(u8, input.len + extra) } catch return UrlError.OutOfMemory;
    let pos: usize = 0;
    i = 0;
    while (i < input.len) {
        const c = input[i];
        if (needsHttpPathEncode(c)) {
            out[pos] = '%';
            out[pos + 1] = HEX_UPPER[@as(usize, c >> 4)];
            out[pos + 2] = HEX_UPPER[@as(usize, c & 0x0F)];
            pos += 3;
        } else {
            out[pos] = c;
            pos += 1;
        }
        i += 1;
    }
    return out;
}

/// Percent-encode `input` using RFC 3986 userinfo rules.
pub fn percentEncodeUserinfo(
    allocator: std.mem.Allocator,
    input: []const u8,
    encodeColon: bool,
): ([]const u8)! {
    let extra: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (needsUserinfoEncode(input[i], encodeColon)) extra += 2;
        i += 1;
    }
    let out = unsafe { allocator.alloc(u8, input.len + extra) } catch return UrlError.OutOfMemory;
    let pos: usize = 0;
    i = 0;
    while (i < input.len) {
        const c = input[i];
        if (needsUserinfoEncode(c, encodeColon)) {
            out[pos] = '%';
            out[pos + 1] = HEX_UPPER[@as(usize, c >> 4)];
            out[pos + 2] = HEX_UPPER[@as(usize, c & 0x0F)];
            pos += 3;
        } else {
            out[pos] = c;
            pos += 1;
        }
        i += 1;
    }
    return out;
}

/// Lowercase an ASCII string into a newly allocated buffer.
pub fn toAsciiLower(allocator: std.mem.Allocator, input: []const u8): ([]const u8)! {
    let out = unsafe { allocator.alloc(u8, input.len) } catch return UrlError.OutOfMemory;
    let i: usize = 0;
    while (i < input.len) {
        out[i] = std.ascii.toLower(input[i]);
        i += 1;
    }
    return out;
}

/// Validate an IPv4 dotted-quad literal (e.g. `127.0.0.1`).
pub fn isValidIpv4(s: []const u8): bool {
    let octets: usize = 0;
    let i: usize = 0;
    while (i <= s.len) {
        let start = i;
        while (i < s.len && s[i] != '.') {
            i += 1;
        }
        const seg = s[start..i];
        if (seg.len == 0 || seg.len > 3) return false;
        if (seg.len > 1 && seg[0] == '0') return false;
        let val: u32 = 0;
        let j: usize = 0;
        while (j < seg.len) {
            if (!std.ascii.isDigit(seg[j])) return false;
            val = val * 10 + @as(u32, seg[j] - '0');
            j += 1;
        }
        if (val > 255) return false;
        octets += 1;
        if (i == s.len) break;
        i += 1;
    }
    return octets == 4;
}

/// Validate a standard IPv6 address literal without enclosing brackets or zone ID.
pub fn isValidIpv6(s: []const u8): bool {
    if (s.len < 2 || s.len > 45) return false;
    let hasDoubleColon: bool = false;
    let groups: usize = 0;
    let i: usize = 0;

    if (s[0] == ':') {
        if (s.len < 2 || s[1] != ':') return false;
        hasDoubleColon = true;
        i = 2;
        if (i == s.len) return true;
    }

    while (i < s.len) {
        const start = i;
        while (i < s.len && s[i] != ':') {
            i += 1;
        }
        const seg = s[start..i];
        if (seg.len == 0) {
            return false;
        }
        if (std.mem.indexOfScalar(u8, seg, '.') != null) {
            // Embedded IPv4 address must be the final two 16-bit groups.
            if (i != s.len || !isValidIpv4(seg)) return false;
            groups += 2;
            break;
        }
        if (seg.len > 4) return false;
        let j: usize = 0;
        while (j < seg.len) {
            if (!std.ascii.isHex(seg[j])) return false;
            j += 1;
        }
        groups += 1;
        if (i == s.len) break;
        // Consume ':'
        i += 1;
        if (i == s.len) return false;
        if (s[i] == ':') {
            if (hasDoubleColon) return false;
            hasDoubleColon = true;
            i += 1;
            if (i == s.len) break;
        }
    }

    if (hasDoubleColon) {
        return groups < 8;
    }
    return groups == 8;
}

/// Validate and normalize the contents of a bracketed IPv6 host literal (without brackets).
pub fn normalizeIpv6Literal(allocator: std.mem.Allocator, host: []const u8): ([]const u8)? {
    if (zonePos := std.mem.indexOf(u8, host, "%25")) {
        const address = host[0..zonePos];
        const zone = host[zonePos + 3..];
        if (!isValidIpv6(address) || zone.len == 0) {
            return null;
        }
        let pos: usize = 0;
        while (pos < zone.len) {
            const b = zone[pos];
            if (std.ascii.isAlphanumeric(b) || b == '-' || b == '.' || b == '_' || b == '~') {
                pos += 1;
            } else if (b == '%' && pos + 2 < zone.len &&
                std.ascii.isHex(zone[pos + 1]) && std.ascii.isHex(zone[pos + 2]))
            {
                pos += 3;
            } else {
                return null;
            }
        }
        const _chk = percentDecodeUtf8(allocator, zone) catch return null;
        * = _chk;
        const lowerAddr = toAsciiLower(allocator, address) catch return null;
        return std.fmt.allocPrint(allocator, "{s}%25{s}", .{ lowerAddr, zone }) catch return null;
    }

    if (!isValidIpv6(host)) return null;
    return toAsciiLower(allocator, host) catch return null;
}

/// Return true if all bytes in `host` are normalizable ASCII DNS hostname characters.
pub fn isNormalizableHostname(host: []const u8): bool {
    let i: usize = 0;
    while (i < host.len) {
        const c = host[i];
        if (!(std.ascii.isAlphanumeric(c) || c == '-' || c == '.' || c == '_' || c == '*')) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validate an HTTP/HTTPS hostname and lowercase DNS-like ASCII hostnames.
pub fn normalizeHttpHostname(allocator: std.mem.Allocator, host: []const u8): ([]const u8)! {
    let i: usize = 0;
    while (i < host.len) {
        const c = host[i];
        const ok = std.ascii.isAlphanumeric(c) ||
            c == '-' || c == '.' || c == '_' || c == '~' || c == '!' ||
            c == '$' || c == '&' || c == '\'' || c == '(' || c == ')' ||
            c == '*' || c == '+' || c == ',' || c == ';' || c == '=' || c == '%';
        if (!ok) {
            return UrlError.InvalidDomainCharacter;
        }
        i += 1;
    }
    if (isNormalizableHostname(host)) {
        return toAsciiLower(allocator, host);
    }
    return unsafe { allocator.dupe(u8, host) } catch return UrlError.OutOfMemory;
}

/// Decode percent escapes before normalizing DNS-like hostnames for non-HTTP authorities.
pub fn normalizeGitHostname(allocator: std.mem.Allocator, host: []const u8): ([]const u8)! {
    const decoded = percentDecodeUtf8(allocator, host)?;
    if (isNormalizableHostname(decoded)) {
        return toAsciiLower(allocator, decoded);
    }
    return decoded;
}

/// Parse an unsigned 16-bit decimal port string.
fn parsePortDigits(portStr: []const u8, strictAuthority: bool): u16! {
    if (portStr.len == 0) return UrlError.InvalidPort;
    let i: usize = 0;
    while (i < portStr.len) {
        if (!std.ascii.isDigit(portStr[i])) return UrlError.InvalidPort;
        i += 1;
    }
    const port = std.fmt.parseInt(u16, portStr, 10) catch return UrlError.InvalidPort;
    if (port == 0 && strictAuthority) {
        return UrlError.InvalidPort;
    }
    return port;
}

/// Parse `host[:port]` (including bracketed and unbracketed IPv6).
pub fn parseHostPort(
    allocator: std.mem.Allocator,
    hostPort: []const u8,
    allowUnbracketedIpv6: bool,
    strictAuthority: bool,
): HostPort! {
    if (hostPort.len == 0) {
        return HostPort { host: null, port: null };
    }

    // Handle bracketed IPv6 addresses: `[::1]` or `[::1]:port`
    if (hostPort[0] == '[') {
        const bracketEnd = std.mem.indexOfScalar(u8, hostPort, ']') ?? return UrlError.InvalidDomainCharacter;
        const inner = hostPort[1..bracketEnd];
        let normHost: []const u8 = "";
        if (h := normalizeIpv6Literal(allocator, inner)) {
            if (!strictAuthority) {
                normHost = percentDecodeUtf8(allocator, h)?;
            } else {
                normHost = h;
            }
        } else {
            if (!strictAuthority) {
                normHost = percentDecodeUtf8(allocator, inner)?;
            } else {
                return UrlError.InvalidDomainCharacter;
            }
        }

        const remaining = hostPort[bracketEnd + 1..];
        if (remaining.len == 0) {
            const bracketed = std.fmt.allocPrint(allocator, "[{s}]", .{normHost}) catch return UrlError.OutOfMemory;
            return HostPort { host: bracketed, port: null };
        }
        if (remaining[0] == ':') {
            const portStr = remaining[1..];
            if (portStr.len == 0) {
                const bracketedColon = std.fmt.allocPrint(allocator, "[{s}]:", .{normHost}) catch return UrlError.OutOfMemory;
                return HostPort { host: bracketedColon, port: null };
            }
            const portVal = parsePortDigits(portStr, strictAuthority)?;
            const bracketed = std.fmt.allocPrint(allocator, "[{s}]", .{normHost}) catch return UrlError.OutOfMemory;
            return HostPort { host: bracketed, port: portVal };
        }
        return UrlError.InvalidDomainCharacter;
    }

    if (allowUnbracketedIpv6) {
        if (isValidIpv6(hostPort) ||
            (hostPort[hostPort.len - 1] == ':' && isValidIpv6(hostPort[0..hostPort.len - 1])))
        {
            const lower = toAsciiLower(allocator, hostPort)?;
            return HostPort { host: lower, port: null };
        }
    }

    // Handle regular host:port. Unbracketed colons cannot be part of an HTTP host.
    if (colonPos := std.mem.lastIndexOfScalar(u8, hostPort, ':')) {
        const before = hostPort[0..colonPos];
        const after = hostPort[colonPos + 1..];
        if (before.len == 0 || std.mem.indexOfScalar(u8, before, ':') != null) {
            if (strictAuthority) {
                return UrlError.InvalidDomainCharacter;
            }
            const h = normalizeGitHostname(allocator, hostPort)?;
            return HostPort { host: h, port: null };
        }
        if (after.len == 0) {
            const baseHost = if (strictAuthority)
                normalizeHttpHostname(allocator, before)?
            else
                normalizeGitHostname(allocator, before)?;
            const withColon = std.fmt.allocPrint(allocator, "{s}:", .{baseHost}) catch return UrlError.OutOfMemory;
            return HostPort { host: withColon, port: null };
        }
        const portVal = parsePortDigits(after, strictAuthority)?;
        const baseHost = if (strictAuthority)
            normalizeHttpHostname(allocator, before)?
        else
            normalizeGitHostname(allocator, before)?;
        return HostPort { host: baseHost, port: portVal };
    }

    const finalHost = if (strictAuthority)
        normalizeHttpHostname(allocator, hostPort)?
    else
        normalizeGitHostname(allocator, hostPort)?;
    return HostPort { host: finalHost, port: null };
}
