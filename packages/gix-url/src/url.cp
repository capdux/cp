// Git URL struct, accessors, argument safety checks, query/fragment decoding,
// and canonical / alternative / remote-helper serialization.
//
// Ported 1:1 from `gix_url` (`lib.rs` & `impls.rs`, crates.io/gix-url@0.41.0).

const std = @import("std");
import { Scheme, SchemeKind, UrlError } from "./scheme.cp";
import {
    isValidIpv6,
    percentDecodeBytes,
    percentDecodedLen,
    percentEncodeHttpPath,
    percentEncodeUserinfo,
} from "./simple_url.cp";

/// Discriminant for `ArgumentSafety`.
pub enum ArgumentSafetyKind {
    /// May be safe. There is nothing to pass, so there is nothing dangerous.
    Absent,
    /// May be safe. The argument does not begin with `-` and will not be confused as an option.
    Usable,
    /// Dangerous! Begins with `-` and could be treated as an option.
    Dangerous,
}

/// Classification of a portion of a URL by whether it is syntactically safe to
/// pass as an argument to a command-line program.
pub struct ArgumentSafety {
    pub kind: ArgumentSafetyKind;
    pub value: ([]const u8)?;

    pub static fn absent(): ArgumentSafety {
        return ArgumentSafety { kind: ArgumentSafetyKind.Absent, value: null };
    }

    pub static fn usable(v: []const u8): ArgumentSafety {
        return ArgumentSafety { kind: ArgumentSafetyKind.Usable, value: v };
    }

    pub static fn dangerous(v: []const u8): ArgumentSafety {
        return ArgumentSafety { kind: ArgumentSafetyKind.Dangerous, value: v };
    }

    /// Return the value if `Usable`, or `null` for `Absent` / `Dangerous`.
    pub fn asUsable(): ([]const u8)? {
        if (_.kind == ArgumentSafetyKind.Usable) return _.value;
        return null;
    }

    /// Return true if this argument is `Dangerous` (starts with `-`).
    pub fn isDangerous(): bool {
        return _.kind == ArgumentSafetyKind.Dangerous;
    }

    /// Compare two `ArgumentSafety` values for equality.
    pub fn eql(other: ArgumentSafety): bool {
        if (_.kind != other.kind) return false;
        if (a := _.value) {
            if (b := other.value) {
                return std.mem.eql(u8, a, b);
            }
            return false;
        }
        return other.value == null;
    }
}

/// A single decoded HTTP query name/value pair.
pub struct QueryPair {
    pub name: []const u8;
    pub value: []const u8;
}

/// Decoded components returned by `Url.pathQueryFragment()`.
pub struct PathComponents {
    /// The repository path, with `/` used for an empty HTTP path.
    pub path: []const u8;
    /// Whether a `?` query delimiter was present.
    pub hasQuery: bool;
    /// HTTP query name/value pairs in input order, including duplicate names.
    pub query: []const QueryPair;
    /// The decoded HTTP fragment without its leading `#`, or `null` if absent.
    pub fragment: ([]const u8)?;
}

/// Return true if `b` begins with `-` (looks like a command-line option).
pub fn looksLikeCommandLineOption(b: []const u8): bool {
    return b.len > 0 && b[0] == '-';
}

/// Return true if `name` is a valid remote-helper name for `<helper>::<address>`.
pub fn isValidRemoteHelperName(input: []const u8): bool {
    if (input.len == 0 || !std.ascii.isAlphanumeric(input[0])) return false;
    let i: usize = 1;
    while (i < input.len) {
        const b = input[i];
        if (!(std.ascii.isAlphanumeric(b) || b == '+' || b == '-' || b == '.')) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Decode `+` as space in a query component using the original (possibly percent-encoded)
/// and already percent-decoded slices.
fn decodeQueryComponent(
    allocator: std.mem.Allocator,
    original: []const u8,
    decoded: []const u8,
    isEncoded: bool,
): ([]const u8)! {
    if (std.mem.indexOfScalar(u8, original, '+') == null) {
        return decoded;
    }
    let out = allocator.dupe(u8, decoded) catch return UrlError.OutOfMemory;
    let offset: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i < original.len) {
        if (original[i] == '+') {
            const part = original[start..i + 1];
            const partLen = if (isEncoded) percentDecodedLen(part) else part.len;
            offset += partLen;
            if (offset > 0 && offset <= out.len) {
                out[offset - 1] = ' ';
            }
            start = i + 1;
        }
        i += 1;
    }
    return out;
}

/// A URL with support for specialized Git-related capabilities.
///
/// Supports standard URLs, SCP-like SSH targets, remote helpers (`<helper>::<address>`),
/// `ext::` commands, `file://` URLs, and bare local filesystem paths.
pub struct Url {
    /// The URL scheme.
    pub scheme: Scheme;
    /// The user to impersonate on the remote (stored decoded).
    pub user: ([]const u8)?;
    /// The password associated with a user (stored decoded).
    pub password: ([]const u8)?;
    /// The host to connect to, or `null` for locations without a host.
    pub host: ([]const u8)?;
    /// Request alternative serialization (SCP-like, bare file path, or remote-helper form).
    pub serializeAlternativeForm: bool;
    /// The explicit port, if parsed or assigned.
    pub port: u16?;
    /// The path portion of the URL (decoded for URL schemes).
    pub path: []const u8;
    /// The original parsed path when it contains percent escapes, for lossless serialization.
    pub pathWithPercentEscapes: ([]const u8)?;

    /// Create a default `Url` (`Scheme.ssh()`, empty path, no user/password/host/port).
    pub static fn defaultUrl(): Url {
        return Url {
            scheme: Scheme.ssh(),
            user: null,
            password: null,
            host: null,
            serializeAlternativeForm: false,
            port: null,
            path: "",
            pathWithPercentEscapes: null,
        };
    }

    /// Create a `Url` from parts without validation (mirrors `testing::TestUrlExtension::from_parts_unchecked`).
    pub static fn fromPartsUnchecked(
        scheme: Scheme,
        user: ([]const u8)?,
        password: ([]const u8)?,
        host: ([]const u8)?,
        port: u16?,
        path: []const u8,
        serializeAlternativeForm: bool,
    ): Url {
        return Url {
            scheme: scheme,
            user: user,
            password: password,
            host: host,
            serializeAlternativeForm: serializeAlternativeForm,
            port: port,
            path: path,
            pathWithPercentEscapes: null,
        };
    }

    /// Set `user`, or unset it with `null`. Return the previous value.
    pub fn setUser(*_, newUser: ([]const u8)?): ([]const u8)? {
        const prev = _.user;
        _.user = newUser;
        return prev;
    }

    /// Set `password`, or unset it with `null`. Return the previous value.
    pub fn setPassword(*_, newPassword: ([]const u8)?): ([]const u8)? {
        const prev = _.password;
        _.password = newPassword;
        return prev;
    }

    /// Return a copy with `serializeAlternativeForm` set to `useAlternateForm`.
    pub fn withRequestAlternateForm(useAlternateForm: bool): Url {
        return Url {
            scheme: _.scheme,
            user: _.user,
            password: _.password,
            host: _.host,
            serializeAlternativeForm: useAlternateForm,
            port: _.port,
            path: _.path,
            pathWithPercentEscapes: _.pathWithPercentEscapes,
        };
    }

    /// Return the username mentioned in the URL, if present.
    pub fn getUser(): ([]const u8)? {
        return _.user;
    }

    /// Classify the username by whether it is safe to pass as a command-line argument.
    pub fn userAsArgument(): ArgumentSafety {
        if (u := _.user) {
            if (looksLikeCommandLineOption(u)) return ArgumentSafety.dangerous(u);
            return ArgumentSafety.usable(u);
        }
        return ArgumentSafety.absent();
    }

    /// Return the username if present and safe as a command-line argument.
    pub fn userArgumentSafe(): ([]const u8)? {
        return _.userAsArgument().asUsable();
    }

    /// Return the password mentioned in the URL, if present.
    pub fn getPassword(): ([]const u8)? {
        return _.password;
    }

    /// Return the host mentioned in the URL, if present.
    pub fn getHost(): ([]const u8)? {
        return _.host;
    }

    /// Return `host` without one enclosing pair of square brackets, if present.
    pub fn hostUnbracketed(): ([]const u8)? {
        if (h := _.host) {
            if (h.len >= 2 && h[0] == '[' && h[h.len - 1] == ']') {
                return h[1..h.len - 1];
            }
            return h;
        }
        return null;
    }

    /// Classify `hostUnbracketed()` by whether it is safe to pass as a command-line argument.
    pub fn hostAsArgument(): ArgumentSafety {
        if (h := _.hostUnbracketed()) {
            if (looksLikeCommandLineOption(h)) return ArgumentSafety.dangerous(h);
            return ArgumentSafety.usable(h);
        }
        return ArgumentSafety.absent();
    }

    /// Return `hostUnbracketed()` if present and safe as a command-line argument.
    pub fn hostArgumentSafe(): ([]const u8)? {
        return _.hostAsArgument().asUsable();
    }

    /// Return the retained percent-escaped path if decoding it still equals `_.path`.
    pub fn retainedPercentEscapedPath(allocator: std.mem.Allocator): ([]const u8)? {
        if (encoded := _.pathWithPercentEscapes) {
            const decBuf = percentDecodeBytes(allocator, encoded) catch return null;
            if (std.mem.eql(u8, decBuf, _.path)) {
                return encoded;
            }
        }
        return null;
    }

    /// Return the original percent-escaped spelling of `path` when it still matches
    /// the current path, or `_.path` otherwise.
    pub fn originalPath(allocator: std.mem.Allocator): []const u8 {
        if (enc := _.retainedPercentEscapedPath(allocator)) {
            return enc;
        }
        return _.path;
    }

    /// Return the decoded path, query name/value pairs, and fragment for HTTP and HTTPS.
    ///
    /// Other schemes return `_.path` unchanged with `hasQuery = false` and `fragment = null`.
    pub fn pathQueryFragment(allocator: std.mem.Allocator): PathComponents! {
        const emptyPairs: []const QueryPair = allocator.alloc(QueryPair, 0) catch return UrlError.OutOfMemory;
        if (!_.scheme.isHttp()) {
            return PathComponents {
                path: _.path,
                hasQuery: false,
                query: emptyPairs,
                fragment: null,
            };
        }

        const retained = _.retainedPercentEscapedPath(allocator);
        const isEncoded = retained != null;
        let original: []const u8 = retained ?? _.path;
        let decoded: []const u8 = _.path;

        // Locate path end ('?' or '#')
        let pathEnd: usize = original.len;
        let i: usize = 0;
        while (i < original.len) {
            if (original[i] == '?' || original[i] == '#') {
                pathEnd = i;
                break;
            }
            i += 1;
        }

        const pathOrig = original[0..pathEnd];
        const pathDecLen = if (isEncoded) percentDecodedLen(pathOrig) else pathOrig.len;
        let resPath: []const u8 = decoded[0..pathDecLen];
        if (resPath.len == 0) {
            resPath = "/";
        }
        decoded = decoded[pathDecLen..];
        original = original[pathEnd..];

        let hasQuery: bool = false;
        let queryList: std.ArrayListUnmanaged(QueryPair) = .empty;

        if (original.len > 0 && original[0] == '?') {
            hasQuery = true;
            const qAndF = original[1..];
            if (decoded.len > 0) decoded = decoded[1..];
            const qEnd = std.mem.indexOfScalar(u8, qAndF, '#') ?? qAndF.len;
            original = qAndF[qEnd..];

            const qSlice = qAndF[0..qEnd];
            let segStart: usize = 0;
            let segIndex: usize = 0;
            while (segStart <= qSlice.len) {
                let segEnd = segStart;
                while (segEnd < qSlice.len && qSlice[segEnd] != '&') {
                    segEnd += 1;
                }
                if (segIndex != 0 && decoded.len > 0) {
                    decoded = decoded[1..];
                }
                const pairOrig = qSlice[segStart..segEnd];
                const pairDecLen = if (isEncoded) percentDecodedLen(pairOrig) else pairOrig.len;
                let pairDec = decoded[0..pairDecLen];
                decoded = decoded[pairDecLen..];

                if (pairOrig.len > 0) {
                    const eqPos = std.mem.indexOfScalar(u8, pairOrig, '=') ?? pairOrig.len;
                    const nameOrig = pairOrig[0..eqPos];
                    const nameDecLen = if (isEncoded) percentDecodedLen(nameOrig) else nameOrig.len;
                    const nameDec = pairDec[0..nameDecLen];
                    const restDec = pairDec[nameDecLen..];

                    let valOrig: []const u8 = "";
                    let valDec: []const u8 = "";
                    if (eqPos < pairOrig.len) {
                        valOrig = pairOrig[eqPos + 1..];
                        if (restDec.len > 0) valDec = restDec[1..];
                    }

                    const finalName = decodeQueryComponent(allocator, nameOrig, nameDec, isEncoded)?;
                    const finalVal = decodeQueryComponent(allocator, valOrig, valDec, isEncoded)?;
                    queryList.append(allocator, QueryPair { name: finalName, value: finalVal }) catch return UrlError.OutOfMemory;
                }

                segIndex += 1;
                if (segEnd == qSlice.len) break;
                segStart = segEnd + 1;
            }
        }

        let frag: ([]const u8)? = null;
        if (original.len > 0 && original[0] == '#') {
            if (decoded.len > 0) {
                frag = decoded[1..];
            } else {
                frag = "";
            }
        }

        const ownedQuery = queryList.toOwnedSlice(allocator) catch return UrlError.OutOfMemory;
        return PathComponents {
            path: resPath,
            hasQuery: hasQuery,
            query: ownedQuery,
            fragment: frag,
        };
    }

    /// Return a slash-prefixed path if the bytes after `/` cannot be mistaken for a CLI option.
    pub fn pathArgumentSafe(): ([]const u8)? {
        if (_.path.len == 0 || _.path[0] != '/') return null;
        if (looksLikeCommandLineOption(_.path[1..])) return null;
        return _.path;
    }

    /// Return true if the path portion of the URL is `/`.
    pub fn pathIsRoot(): bool {
        return std.mem.eql(u8, _.path, "/");
    }

    /// Return the explicit port or the default port for `_.scheme`.
    pub fn portOrDefault(): u16? {
        if (p := _.port) return p;
        return _.scheme.defaultPort();
    }

    /// Return true if `_.host` contains a colon and is not already bracketed.
    pub fn hostNeedsBrackets(): bool {
        if (h := _.host) {
            return std.mem.indexOfScalar(u8, h, ':') != null && (h.len == 0 || h[0] != '[');
        }
        return false;
    }

    /// Resolve a `SchemeKind.File` path against `currentDir` in place.
    /// Other schemes are left unchanged.
    pub fn canonicalize(*_, allocator: std.mem.Allocator, currentDir: []const u8): bool! {
        if (_.scheme.kind != SchemeKind.File) {
            return true;
        }
        if (_.path.len > 0 && _.path[0] == '/') {
            const parts: [1][]const u8 = [_.path];
            const resolved = std.fs.path.resolve(allocator, &parts) catch return UrlError.OutOfMemory;
            _.path = resolved;
        } else {
            const parts: [2][]const u8 = [currentDir, _.path];
            const resolved = std.fs.path.resolve(allocator, &parts) catch return UrlError.OutOfMemory;
            _.path = resolved;
        }
        return true;
    }

    /// Return a cloned `Url` whose file path is resolved against `currentDir`.
    pub fn canonicalized(allocator: std.mem.Allocator, currentDir: []const u8): Url! {
        let copy = _.clone();
        * = copy.canonicalize(allocator, currentDir)?;
        return copy;
    }

    /// Return a shallow value copy of this `Url`.
    pub fn clone(): Url {
        return Url {
            scheme: _.scheme,
            user: _.user,
            password: _.password,
            host: _.host,
            serializeAlternativeForm: _.serializeAlternativeForm,
            port: _.port,
            path: _.path,
            pathWithPercentEscapes: _.pathWithPercentEscapes,
        };
    }

    /// Compare two `Url` instances for equality.
    pub fn eql(other: Url): bool {
        if (!_.scheme.eql(other.scheme)) return false;
        if (_.serializeAlternativeForm != other.serializeAlternativeForm) return false;
        if (_.port != other.port) return false;
        if (!std.mem.eql(u8, _.path, other.path)) return false;
        if (!optStrEql(_.user, other.user)) return false;
        if (!optStrEql(_.password, other.password)) return false;
        if (!optStrEql(_.host, other.host)) return false;
        return true;
    }

    /// Serialize this URL into a newly allocated byte slice (including password).
    pub fn toBString(allocator: std.mem.Allocator): ([]const u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;

        if (_.scheme.isRemoteHelperForm()) {
            if (_.scheme.kind == SchemeKind.Helper) {
                if (!isValidRemoteHelperName(_.scheme.asStr())) {
                    return UrlError.InvalidRemoteHelperName;
                }
            }
            if (_.user != null || _.password != null || _.host != null || _.port != null) {
                return UrlError.InvalidUrlStructure;
            }
            out.appendSlice(allocator, _.scheme.asStr()) catch return UrlError.OutOfMemory;
            out.appendSlice(allocator, "::") catch return UrlError.OutOfMemory;
            out.appendSlice(allocator, _.path) catch return UrlError.OutOfMemory;
            return out.toOwnedSlice(allocator) catch return UrlError.OutOfMemory;
        }

        let hostSupportsAlt: bool = true;
        if (_.scheme.kind == SchemeKind.Ssh) {
            if (h := _.host) {
                if (h.len > 0 && h[0] == '[') {
                    if (h.len < 2 || h[h.len - 1] != ']') {
                        hostSupportsAlt = false;
                    } else {
                        const inner = h[1..h.len - 1];
                        let hi: usize = 0;
                        while (hi < inner.len) {
                            const c = inner[hi];
                            if (c == ']' || c == '/' || c == '@' || std.ascii.isWhitespace(c)) {
                                hostSupportsAlt = false;
                                break;
                            }
                            hi += 1;
                        }
                    }
                }
            }
        }

        // Relative SSH paths must serialize in SCP-like alternative form.
        if (_.scheme.kind == SchemeKind.Ssh && _.path.len > 0 && _.path[0] != '/' && _.path[0] != '~') {
            if (_.password == null && _.port == null && _.host != null) {
                if (hostSupportsAlt) {
                    return _.serializeAlternative(allocator);
                }
                return UrlError.UnsupportedAlternativeForm;
            }
            return UrlError.UnsupportedAlternativeForm;
        }

        if (_.serializeAlternativeForm && _.password == null && _.port == null) {
            if ((_.scheme.kind == SchemeKind.File || _.scheme.kind == SchemeKind.Ssh) && hostSupportsAlt) {
                return _.serializeAlternative(allocator);
            }
        }

        return _.serializeCanonical(allocator);
    }

    /// Serialize this URL with any password redacted as `"redacted"` (mirrors `Display`).
    pub fn toDisplayString(allocator: std.mem.Allocator): ([]const u8)! {
        if (_.password != null) {
            let redacted = _.clone();
            redacted.password = "redacted";
            return redacted.toBString(allocator);
        }
        return _.toBString(allocator);
    }

    fn serializeAlternative(allocator: std.mem.Allocator): ([]const u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        const needsBrackets = _.hostNeedsBrackets();

        if (u := _.user) {
            const h = _.host ?? return UrlError.UserWithoutHost;
            out.appendSlice(allocator, u) catch return UrlError.OutOfMemory;
            out.append(allocator, '@') catch return UrlError.OutOfMemory;
            if (needsBrackets) out.append(allocator, '[') catch return UrlError.OutOfMemory;
            out.appendSlice(allocator, h) catch return UrlError.OutOfMemory;
            if (needsBrackets) out.append(allocator, ']') catch return UrlError.OutOfMemory;
        } else if (h := _.host) {
            if (needsBrackets) out.append(allocator, '[') catch return UrlError.OutOfMemory;
            out.appendSlice(allocator, h) catch return UrlError.OutOfMemory;
            if (needsBrackets) out.append(allocator, ']') catch return UrlError.OutOfMemory;
        }

        if (_.scheme.kind == SchemeKind.Ssh) {
            out.append(allocator, ':') catch return UrlError.OutOfMemory;
        }
        out.appendSlice(allocator, _.path) catch return UrlError.OutOfMemory;
        return out.toOwnedSlice(allocator) catch return UrlError.OutOfMemory;
    }

    fn serializeCanonical(allocator: std.mem.Allocator): ([]const u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        out.appendSlice(allocator, _.scheme.asStr()) catch return UrlError.OutOfMemory;
        out.appendSlice(allocator, "://") catch return UrlError.OutOfMemory;

        let hostHasPct: bool = false;
        if (h := _.host) {
            hostHasPct = std.mem.indexOfScalar(u8, h, '%') != null;
        }
        const needsBrackets = _.hostNeedsBrackets() && (_.port != null || hostHasPct);

        if (u := _.user) {
            const h = _.host ?? return UrlError.UserWithoutHost;
            const encUser = percentEncodeUserinfo(allocator, u, true)?;
            out.appendSlice(allocator, encUser) catch return UrlError.OutOfMemory;
            if (pw := _.password) {
                out.append(allocator, ':') catch return UrlError.OutOfMemory;
                const encPw = percentEncodeUserinfo(allocator, pw, false)?;
                out.appendSlice(allocator, encPw) catch return UrlError.OutOfMemory;
            }
            out.append(allocator, '@') catch return UrlError.OutOfMemory;
            appendCanonicalHost(allocator, &out, h, needsBrackets, _.scheme)?;
        } else if (h := _.host) {
            appendCanonicalHost(allocator, &out, h, needsBrackets, _.scheme)?;
        }

        if (p := _.port) {
            const pStr = std.fmt.allocPrint(allocator, ":{d}", .{p}) catch return UrlError.OutOfMemory;
            out.appendSlice(allocator, pStr) catch return UrlError.OutOfMemory;
        }

        if (_.scheme.isSshOrGit() && (_.path.len == 0 || _.path[0] != '/')) {
            out.append(allocator, '/') catch return UrlError.OutOfMemory;
        }

        if (encoded := _.retainedPercentEscapedPath(allocator)) {
            out.appendSlice(allocator, encoded) catch return UrlError.OutOfMemory;
        } else if (_.scheme.isHttp()) {
            const encPath = percentEncodeHttpPath(allocator, _.path)?;
            out.appendSlice(allocator, encPath) catch return UrlError.OutOfMemory;
        } else {
            out.appendSlice(allocator, _.path) catch return UrlError.OutOfMemory;
        }

        return out.toOwnedSlice(allocator) catch return UrlError.OutOfMemory;
    }
}

fn appendCanonicalHost(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    host: []const u8,
    bracket: bool,
    scheme: Scheme,
): bool! {
    let unbracketed: ([]const u8)? = null;
    if (host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']') {
        unbracketed = host[1..host.len - 1];
    }
    const isFileOrHttp = scheme.kind == SchemeKind.File || scheme.isHttp();
    if (bracket || (unbracketed != null && !isFileOrHttp)) {
        out.append(allocator, '[') catch return UrlError.OutOfMemory;
        const inner = unbracketed ?? host;
        const enc = percentEncodeUserinfo(allocator, inner, false)?;
        out.appendSlice(allocator, enc) catch return UrlError.OutOfMemory;
        out.append(allocator, ']') catch return UrlError.OutOfMemory;
    } else if (isFileOrHttp) {
        out.appendSlice(allocator, host) catch return UrlError.OutOfMemory;
    } else {
        const enc = percentEncodeUserinfo(allocator, host, !isValidIpv6(host))?;
        out.appendSlice(allocator, enc) catch return UrlError.OutOfMemory;
    }
    return true;
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) {
            return std.mem.eql(u8, va, vb);
        }
        return false;
    }
    return b == null;
}
