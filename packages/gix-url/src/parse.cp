// Git URL classification and parsing (URLs, SCP-like SSH, remote helpers, file URLs, local paths).
//
// Ported 1:1 from `gix_url::parse` (crates.io/gix-url@0.41.0).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Scheme, SchemeKind, UrlError } from "./scheme.cp";
import { ParsedUrl } from "./simple_url.cp";
import { Url, isValidRemoteHelperName } from "./url.cp";

/// Maximum permitted byte length of the scheme or host portion of a URL.
const MAX_URL_PART_LEN: usize = 1024;

/// The syntax used to interpret an input location.
pub enum UrlKind {
    /// A URL containing a `scheme://` separator.
    Url,
    /// An SCP-like SSH location such as `user@host:path`.
    Scp,
    /// A local filesystem path.
    Local,

    /// Return the human-readable description of this `UrlKind`.
    pub fn asStr(): []const u8 {
        if (_ == UrlKind.Url) return "URL";
        if (_ == UrlKind.Scp) return "SCP-like target";
        return "local path";
    }
}

/// Discriminant for `InputScheme`.
pub enum InputSchemeKind {
    Url,
    Scp,
    Local,
    RemoteHelper,
}

/// Classification of an input Git remote location before full parsing.
pub struct InputScheme {
    pub kind: InputSchemeKind;
    /// Byte offset of `://` (for `Url`), `:` (for `Scp`), or `::` (for `RemoteHelper`).
    pub pos: usize;
}

/// Find the end of a `<helper>::<address>` prefix if valid.
pub fn findRemoteHelperEnd(input: []const u8): usize? {
    const helperEnd = std.mem.indexOf(u8, input, "::") ?? return null;
    if (isValidRemoteHelperName(input[0..helperEnd])) {
        return helperEnd;
    }
    return null;
}

/// Check if `input` starts with a Windows drive prefix like `C:\` or `C:/` or `C:`.
fn hasWindowsDriveAt(input: []const u8, colonPos: usize): bool {
    if (colonPos != 1 || input.len < 2) return false;
    return std.ascii.isAlphabetic(input[0]) && input[1] == ':';
}

/// Classify `input` into RemoteHelper, Url, Scp, or Local.
pub fn findScheme(input: []const u8): InputScheme {
    // 1. `<helper>::<address>` takes precedence over `://`
    if (helperEnd := findRemoteHelperEnd(input)) {
        return InputScheme { kind: InputSchemeKind.RemoteHelper, pos: helperEnd };
    }

    // 2. Standard `scheme://...`
    if (protoEnd := std.mem.indexOf(u8, input, "://")) {
        return InputScheme { kind: InputSchemeKind.Url, pos: protoEnd };
    }

    // 3. Find colon for SCP-like syntax, skipping IPv6 brackets `[...]`
    let colonPos: usize? = null;
    if (input.len > 0 && input[0] == '[') {
        if (bracketEnd := std.mem.indexOfScalar(u8, input, ']')) {
            if (relColon := std.mem.indexOfScalar(u8, input[bracketEnd + 1..], ':')) {
                colonPos = bracketEnd + 1 + relColon;
            }
        } else {
            colonPos = std.mem.indexOfScalar(u8, input, ':');
        }
    } else {
        colonPos = std.mem.indexOfScalar(u8, input, ':');
    }

    if (colon := colonPos) {
        const explicitlyLocal = std.mem.indexOfScalar(u8, input[0..colon], '/') != null;
        const isWindows = @import("builtin").os.tag == .windows;
        const hasDrive = isWindows && hasWindowsDriveAt(input, colon);
        if (!explicitlyLocal && !hasDrive) {
            return InputScheme { kind: InputSchemeKind.Scp, pos: colon };
        }
    }

    return InputScheme { kind: InputSchemeKind.Local, pos: 0 };
}

/// Parse remote-helper syntax `<helper>::<address>`.
pub fn parseRemoteHelper(allocator: std.mem.Allocator, input: []const u8, helperEnd: usize): Url! {
    const helperName = unsafe { allocator.dupe(u8, input[0..helperEnd]) } catch return UrlError.OutOfMemory;
    const addr = unsafe { allocator.dupe(u8, input[helperEnd + 2..]) } catch return UrlError.OutOfMemory;
    const scheme = if (std.mem.eql(u8, helperName, "ext"))
        Scheme.ext()
    else
        Scheme.helper(helperName);
    return Url {
        serializeAlternativeForm: true,
        pathWithPercentEscapes: null,
        scheme: scheme,
        user: null,
        password: null,
        host: null,
        port: null,
        path: addr,
    };
}

/// Parse a `scheme://...` URL (other than `file://`).
pub fn parseUrl(allocator: std.mem.Allocator, input: []const u8, protocolEnd: usize): Url! {
    const afterProto = input[protocolEnd + 3..];
    const schemeSlice = input[0..protocolEnd];
    const isHttp = std.mem.eql(u8, schemeSlice, "http") || std.mem.eql(u8, schemeSlice, "https");

    // Count non-whitespace bytes after leading slashes up to path start
    let bytesToPath: usize = 0;
    let leadingSlashes: bool = true;
    let i: usize = 0;
    while (i < afterProto.len) {
        const b = afterProto[i];
        if (!std.ascii.isWhitespace(b)) {
            if (leadingSlashes && (b == '/' || b == '\\')) {
                i += 1;
                continue;
            }
            leadingSlashes = false;
            if (b == '/' || (isHttp && (b == '?' || b == '#'))) {
                break;
            }
            bytesToPath += 1;
        }
        i += 1;
    }

    if (bytesToPath > MAX_URL_PART_LEN || protocolEnd > MAX_URL_PART_LEN) {
        return UrlError.HostTooLong;
    }
    if (!std.unicode.utf8ValidateSlice(input)) {
        return UrlError.InvalidUtf8;
    }

    const parsed = ParsedUrl.parse(allocator, input)?;
    if (std.mem.eql(u8, parsed.scheme, "ext")) {
        const fullDup = unsafe { allocator.dupe(u8, input) } catch return UrlError.OutOfMemory;
        return Url {
            serializeAlternativeForm: true,
            pathWithPercentEscapes: null,
            scheme: Scheme.ext(),
            user: null,
            password: null,
            host: null,
            port: null,
            path: fullDup,
        };
    }

    const scheme = Scheme.fromStr(parsed.scheme);
    if (scheme.isSshOrGit() && parsed.path.len == 0) {
        return UrlError.MissingRepositoryPath;
    }

    let finalPath: []const u8 = parsed.path;
    if (parsed.path.len == 0 && scheme.isHttp()) {
        finalPath = unsafe { allocator.dupe(u8, "/") } catch return UrlError.OutOfMemory;
    } else if (scheme.isSshOrGit() && std.mem.startsWith(u8, parsed.path, "/~")) {
        finalPath = unsafe { allocator.dupe(u8, parsed.path[1..]) } catch return UrlError.OutOfMemory;
    }

    let user: ([]const u8)? = null;
    if (parsed.username.len > 0 || parsed.password != null) {
        user = parsed.username;
    }

    // SSH ignores an empty port, but retains brackets around the host.
    let host: ([]const u8)? = parsed.host;
    if (scheme.kind == SchemeKind.Ssh) {
        if (h := host) {
            if (h.len > 0 && h[0] == '[') {
                if (std.mem.endsWith(u8, h, "]:")) {
                    host = h[0..h.len - 1];
                }
            } else if (h.len > 0 && h[h.len - 1] == ':') {
                // Only strip trailing colon if there is exactly 1 colon in host
                let colonCount: usize = 0;
                let ci: usize = 0;
                while (ci < h.len) {
                    if (h[ci] == ':') colonCount += 1;
                    ci += 1;
                }
                if (colonCount == 1) {
                    host = h[0..h.len - 1];
                }
            }
        }
    }

    return Url {
        serializeAlternativeForm: false,
        pathWithPercentEscapes: parsed.pathWithPercentEscapes,
        scheme: scheme,
        user: user,
        password: parsed.password,
        host: host,
        port: parsed.port,
        path: finalPath,
    };
}

/// Parse an SCP-like SSH target such as `git@github.com:org/repo.git`.
pub fn parseScp(allocator: std.mem.Allocator, input: []const u8, colon: usize): Url! {
    if (!std.unicode.utf8ValidateSlice(input)) {
        return UrlError.InvalidUtf8;
    }
    const hostPart = input[0..colon];
    const pathPart = input[colon + 1..];
    if (pathPart.len == 0) {
        return UrlError.MissingRepositoryPath;
    }

    // Split at the last `@`, just as OpenSSH does.
    let user: ([]const u8)? = null;
    let rawHost: []const u8 = hostPart;
    if (atPos := std.mem.lastIndexOfScalar(u8, hostPart, '@')) {
        user = unsafe { allocator.dupe(u8, hostPart[0..atPos]) } catch return UrlError.OutOfMemory;
        rawHost = hostPart[atPos + 1..];
    }

    // Escape literal '%' in SCP host as "%25" before passing to ParsedUrl.
    let escBuf = OwnedBytes.init(allocator);
    escBuf.appendSlice("ssh://") catch return UrlError.OutOfMemory;
    let hi: usize = 0;
    while (hi < rawHost.len) {
        if (rawHost[hi] == '%') {
            escBuf.appendSlice("%25") catch return UrlError.OutOfMemory;
        } else {
            escBuf.appendByte(rawHost[hi]) catch return UrlError.OutOfMemory;
        }
        hi += 1;
    }
    const synthUrl = escBuf.toOwnedSlice() catch return UrlError.OutOfMemory;
    const parsed = ParsedUrl.parse(allocator, synthUrl)?;

    // Strip leading '/' from paths starting with '/~'
    const cleanPathSlice = if (std.mem.startsWith(u8, pathPart, "/~")) pathPart[1..] else pathPart;
    const cleanPath = unsafe { allocator.dupe(u8, cleanPathSlice) } catch return UrlError.OutOfMemory;

    return Url {
        serializeAlternativeForm: true,
        pathWithPercentEscapes: null,
        scheme: Scheme.fromStr(parsed.scheme),
        user: user,
        password: null,
        host: parsed.host,
        port: parsed.port,
        path: cleanPath,
    };
}

/// Parse a `file://` URL.
pub fn parseFileUrl(allocator: std.mem.Allocator, input: []const u8, protocolColon: usize): Url! {
    if (!std.unicode.utf8ValidateSlice(input)) {
        return UrlError.InvalidUtf8;
    }
    const afterProto = input[protocolColon + 3..];
    const isWindows = @import("builtin").os.tag == .windows;

    let firstSlashOpt = std.mem.indexOfScalar(u8, afterProto, '/');
    if (firstSlashOpt == null && isWindows) {
        firstSlashOpt = std.mem.indexOfScalar(u8, afterProto, '\\');
    }
    const firstSlash = firstSlashOpt ?? return UrlError.MissingRepositoryPath;

    let winSpecial: ([]const u8)? = null;
    if (isWindows) {
        const candidate = if (firstSlash == 0) afterProto[1..] else afterProto;
        if (candidate.len >= 2 && std.ascii.isAlphabetic(candidate[0]) && candidate[1] == ':') {
            winSpecial = candidate;
        }
    }

    let host: ([]const u8)? = null;
    if (winSpecial == null && firstSlash > 0) {
        host = unsafe { allocator.dupe(u8, afterProto[0..firstSlash]) } catch return UrlError.OutOfMemory;
    }

    const pathSlice = winSpecial ?? afterProto[firstSlash..];
    let localUrl = parseLocal(allocator, pathSlice)?;
    localUrl.serializeAlternativeForm = false;
    localUrl.host = host;
    return localUrl;
}

/// Parse a bare local filesystem path.
pub fn parseLocal(allocator: std.mem.Allocator, input: []const u8): Url! {
    if (input.len == 0) {
        return UrlError.EmptyLocalPath;
    }
    const pathDup = unsafe { allocator.dupe(u8, input) } catch return UrlError.OutOfMemory;
    return Url {
        serializeAlternativeForm: true,
        pathWithPercentEscapes: null,
        scheme: Scheme.file(),
        password: null,
        user: null,
        host: null,
        port: null,
        path: pathDup,
    };
}

/// Parse a Git remote location from `input`.
///
/// Accepts standard URLs, SCP-like SSH locations, remote-helper locations (`<helper>::<address>`),
/// `file://` URLs, and bare local filesystem paths.
pub fn parse(allocator: std.mem.Allocator, input: []const u8): Url! {
    const classified = findScheme(input);
    if (classified.kind == InputSchemeKind.RemoteHelper) {
        return parseRemoteHelper(allocator, input, classified.pos);
    }
    if (classified.kind == InputSchemeKind.Local) {
        return parseLocal(allocator, input);
    }
    if (classified.kind == InputSchemeKind.Url) {
        if (std.mem.eql(u8, input[0..classified.pos], "file")) {
            return parseFileUrl(allocator, input, classified.pos);
        }
        return parseUrl(allocator, input, classified.pos);
    }
    return parseScp(allocator, input, classified.pos);
}

/// Create a `Url` from parts and validate it by serializing and parsing back.
///
/// Mirrors `Url::from_parts()` in `crates.io/gix-url@0.41.0`.
pub fn fromParts(
    allocator: std.mem.Allocator,
    scheme: Scheme,
    user: ([]const u8)?,
    password: ([]const u8)?,
    host: ([]const u8)?,
    port: u16?,
    path: []const u8,
    serializeAlternativeForm: bool,
): Url! {
    if (scheme.kind == SchemeKind.Helper) {
        if (!isValidRemoteHelperName(scheme.asStr())) {
            return UrlError.InvalidRemoteHelperName;
        }
    }
    const isHttp = scheme.isHttp();
    const candidate = Url {
        scheme: scheme,
        user: user,
        password: password,
        host: host,
        port: port,
        path: path,
        serializeAlternativeForm: serializeAlternativeForm,
        pathWithPercentEscapes: null,
    };
    const serialized = candidate.toBString(allocator)?;
    let parsed = parse(allocator, serialized)?;
    if (isHttp) {
        if (path.len > 0) {
            parsed.path = unsafe { allocator.dupe(u8, path) } catch return UrlError.OutOfMemory;
        }
        parsed.pathWithPercentEscapes = null;
    }
    return parsed;
}
