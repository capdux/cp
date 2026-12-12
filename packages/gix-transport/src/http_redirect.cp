// HTTP redirect security policy, credential reuse checks, URL tail reconciliation, and header parsing.
// Ported from `crates.io/gix-transport@0.63.0` (`src/client/blocking_io/http/redirect.rs`).

const std = @import("std");
import { Url, SchemeKind, parse as parseUrl } from "gix-url";
import { ErrorClass, IoErrorKind, TransportError, AuthenticationRequired } from "./types.cp";

/// Policy action taken when an HTTP redirect response is received.
pub enum RedirectAction {
    /// Follow the redirect.
    Follow,
    /// Redirects are allowed, but configured request headers prevent automatic following.
    RejectConfiguredHeaders,
    /// Do not follow redirects.
    Stop,

    /// Determine redirect action from request configuration.
    pub static fn fromRequest(may_follow_redirects: bool, has_configured_request_headers: bool): RedirectAction {
        if (may_follow_redirects) {
            return if (has_configured_request_headers)
                RedirectAction.RejectConfiguredHeaders
            else
                RedirectAction.Follow;
        }
        return RedirectAction.Stop;
    }

    /// Check equality with another `RedirectAction`.
    pub fn eql(other: RedirectAction): bool {
        return _ == other;
    }
}

/// Pair of parsed URLs returned by `parseTwoUrls`.
struct TwoUrls {
    a: Url;
    b: Url;
}

/// Parse two URL strings using `gix-url`.
fn parseTwoUrls(alloc: std.mem.Allocator, a_str: []const u8, b_str: []const u8): TwoUrls? {
    const a = parseUrl(alloc, a_str) catch return null;
    const b = parseUrl(alloc, b_str) catch return null;
    return TwoUrls { a: a, b: b };
}

/// Return `true` if redirecting from `original_url` to `redirect_url` preserves or upgrades scheme security.
/// Allowed: `http -> http`, `https -> https`, `http -> https`.
/// Rejected: `https -> http`, or any non-HTTP(S) scheme (e.g. `ftp`, `file`, `ssh`).
pub fn schemeIsSafe(alloc: std.mem.Allocator, redirect_url: []const u8, original_url: []const u8): bool {
    const pair = parseTwoUrls(alloc, redirect_url, original_url) ?? return false;
    const redir_scheme = pair.a.scheme.kind;
    const orig_scheme = pair.b.scheme.kind;

    if (redir_scheme != .Http && redir_scheme != .Https) return false;
    if (redir_scheme == orig_scheme) return true;
    return orig_scheme == .Http && redir_scheme == .Https;
}

/// Compare two optional `[]const u8` host slices for exact equality.
fn optSliceEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}

/// Compare two optional `u16` ports for exact equality.
fn optPortEql(a: u16?, b: u16?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

/// Return `true` if credentials from `original_url` may be reused on `redirect_url`.
/// Requires the same host and either:
/// - same scheme and same effective port, OR
/// - `http -> https` upgrade with the same explicit port or default `80 -> 443`.
pub fn canReuseCredentials(alloc: std.mem.Allocator, redirect_url: []const u8, original_url: []const u8): bool {
    const pair = parseTwoUrls(alloc, redirect_url, original_url) ?? return false;
    const redir = pair.a;
    const orig = pair.b;

    if (!optSliceEql(redir.getHost(), orig.getHost())) return false;

    if (redir.scheme.kind == orig.scheme.kind) {
        return optPortEql(redir.portOrDefault(), orig.portOrDefault());
    }

    if (orig.scheme.kind == .Http && redir.scheme.kind == .Https) {
        const orig_port = orig.portOrDefault();
        const redir_port = redir.portOrDefault();
        if (optPortEql(orig_port, redir_port)) return true;
        if (op := orig_port) {
            if (rp := redir_port) {
                return op == 80 && rp == 443;
            }
        }
    }

    return false;
}

/// Result of reconciling a redirected URL back to its effective base URL.
pub struct BaseUrlResult {
    pub ok: bool = false;
    pub base_url: []u8 = &.{};
    pub err: TransportError = TransportError {};

    /// Free owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.base_url.len > 0) {
            alloc.free(_.base_url);
            _.base_url = &.{};
        }
        _.err.deinit(alloc);
    }
}

/// Reconcile `redirect_url` with `base_url` and the full request `url` (where `url` starts with `base_url`).
/// Verifies `schemeIsSafe` and that `redirect_url` ends with the same tail suffix as `url`.
pub fn reconcileBaseUrl(
    alloc: std.mem.Allocator,
    redirect_url: []const u8,
    base_url: []const u8,
    url: []const u8,
): BaseUrlResult {
    if (!std.mem.startsWith(u8, url, base_url)) {
        return BaseUrlResult {
            ok: false,
            err: TransportError.http(
                "original url does not start with base_url",
                ErrorClass.None,
                IoErrorKind.Other,
                false,
            ),
        };
    }

    const tail = url[base_url.len..];
    if (!schemeIsSafe(alloc, redirect_url, base_url)) {
        return BaseUrlResult {
            ok: false,
            err: TransportError.http(
                "Redirect url could not be reconciled with original url as the scheme is insecure or they don't share the same suffix",
                ErrorClass.None,
                IoErrorKind.Other,
                false,
            ),
        };
    }

    if (!std.mem.endsWith(u8, redirect_url, tail)) {
        return BaseUrlResult {
            ok: false,
            err: TransportError.http(
                "Redirect url could not be reconciled with original url as the scheme is insecure or they don't share the same suffix",
                ErrorClass.None,
                IoErrorKind.Other,
                false,
            ),
        };
    }

    const new_base = redirect_url[0 .. redirect_url.len - tail.len];
    const copy = alloc.dupe(u8, new_base) catch {
        return BaseUrlResult {
            ok: false,
            err: TransportError.io(.OutOfMemory, "failed to allocate redirected base url"),
        };
    };

    return BaseUrlResult {
        ok: true,
        base_url: copy,
        err: TransportError.ok(),
    };
}

/// Replace the leading `base_url` prefix of `url` with `effective_base_url` when a redirect occurred.
pub fn swapTails(
    alloc: std.mem.Allocator,
    effective_base_url: ([]const u8)?,
    base_url: []const u8,
    url: []const u8,
): ([]u8)? {
    if (eff := effective_base_url) {
        const tail = if (url.len >= base_url.len) url[base_url.len..] else "";
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, eff) catch return null;
        out.appendSlice(alloc, tail) catch return null;
        return out.toOwnedSlice(alloc) catch null;
    }
    return alloc.dupe(u8, url) catch null;
}

/// Append `suffix` to `base`, inserting `'/'` if `base` does not already end with `'/'`.
pub fn appendUrl(alloc: std.mem.Allocator, base: []const u8, suffix: []const u8): ([]u8)? {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, base) catch return null;
    if (base.len == 0 || base[base.len - 1] != '/') {
        out.append(alloc, '/') catch return null;
    }
    out.appendSlice(alloc, suffix) catch return null;
    return out.toOwnedSlice(alloc) catch null;
}

/// Extract all `WWW-Authenticate` header values (case-insensitive header name) from a raw HTTP
/// header block (`\r\n` or `\n` delimited lines) into an `AuthenticationRequired`.
pub fn parseWwwAuthenticateHeaders(alloc: std.mem.Allocator, raw_headers: []const u8): AuthenticationRequired {
    let auth = AuthenticationRequired.init();
    let it = std.mem.splitScalar(u8, raw_headers, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trimRight(u8, raw_line, "\r");
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const name = std.mem.trim(u8, line[0..colon], " \t");
            if (std.ascii.eqlIgnoreCase(name, "www-authenticate")) {
                const value = std.mem.trim(u8, line[colon + 1 ..], " \t");
                if (value.len > 0) {
                    * = auth.addChallenge(alloc, value);
                }
            }
        }
    }
    return auth;
}

/// Return the first header value matching `target_name` (case-insensitive) in a raw header block, or `null`.
pub fn findHeaderValue(raw_headers: []const u8, target_name: []const u8): ([]const u8)? {
    let it = std.mem.splitScalar(u8, raw_headers, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trimRight(u8, raw_line, "\r");
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const name = std.mem.trim(u8, line[0..colon], " \t");
            if (std.ascii.eqlIgnoreCase(name, target_name)) {
                return std.mem.trim(u8, line[colon + 1 ..], " \t");
            }
        }
    }
    return null;
}
