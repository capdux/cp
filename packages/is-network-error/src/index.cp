// Source: npm/is-network-error@1.3.2 (https://github.com/sindresorhus/is-network-error, MIT) | Upstream LOC: 73 -> CP LOC: 96 (131.5%)

const std = @import("std");

/// Known standard `TypeError` messages emitted by fetch implementations on network failures.
pub const NETWORK_ERROR_MESSAGES: [8][]const u8 = [
    "network error", // Chrome
    "NetworkError when attempting to fetch resource.", // Firefox
    "The Internet connection appears to be offline.", // Safari 16
    "Network request failed", // `cross-fetch`
    "fetch failed", // Undici (Node.js)
    "terminated", // Undici (Node.js)
    " A network error occurred.", // Bun (WebKit)
    "Network connection lost", // Cloudflare Workers (fetch)
];

/// Error metadata matching JS `Error` properties inspected by `is-network-error@1.3.2`.
pub struct ErrorInfo {
    pub is_error: bool = true,
    pub name: []const u8 = "TypeError",
    pub message: []const u8 = "",
    pub stack: ([]const u8)? = null,
    pub sentry_captured: bool = false,

    pub static fn typeError(msg: []const u8, stack: ([]const u8)?): ErrorInfo {
        return ErrorInfo {
            is_error: true,
            name: "TypeError",
            message: msg,
            stack: stack,
            sentry_captured: false,
        };
    }
}

/// Returns `true` if `err` represents a fetch network error (1:1 port of `isNetworkError(error)`).
pub fn isNetworkError(err: ErrorInfo): bool {
    if (!err.is_error) return false;
    if (!std.mem.eql(u8, err.name, "TypeError")) return false;

    const msg = err.message;

    // Safari 17+ has generic message "Load failed" (or "Load failed (host)") with no stack (or Sentry-captured).
    if (std.mem.eql(u8, msg, "Load failed") ||
        (std.mem.startsWith(u8, msg, "Load failed (") && std.mem.endsWith(u8, msg, ")")))
    {
        return err.stack == null || err.sentry_captured;
    }

    // Deno network errors start with specific text.
    if (std.mem.startsWith(u8, msg, "error sending request for url")) {
        return true;
    }

    // Chrome: exact "Failed to fetch" or with hostname: "Failed to fetch (example.com)".
    if (std.mem.eql(u8, msg, "Failed to fetch") ||
        (std.mem.startsWith(u8, msg, "Failed to fetch (") && std.mem.endsWith(u8, msg, ")")))
    {
        return true;
    }

    // Standard network error messages.
    let i: usize = 0;
    while (i < NETWORK_ERROR_MESSAGES.len) {
        if (std.mem.eql(u8, NETWORK_ERROR_MESSAGES[i], msg)) {
            return true;
        }
        i += 1;
    }
    return false;
}
