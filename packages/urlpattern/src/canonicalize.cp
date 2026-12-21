// WHATWG URLPattern Init Processing & Base URL Inheritance.
// Mirrors crates.io/urlpattern@0.6.0 src/canonicalize_and_process.rs.

const std = @import("std");
import { UrlPatternErr } from "./error.cp";
import { UrlPatternInit } from "./constructor_parser.cp";
import {
    ParsedUrl,
    parseUrlString,
    isSpecialScheme,
    isAbsolutePathname,
    processBaseUrlString,
    stripTrailingColon,
    stripLeadingQuestion,
    stripLeadingHash,
    canonicalizeProtocol,
    canonicalizeUsername,
    canonicalizePassword,
    canonicalizeHostname,
    canonicalizePort,
    canonicalizePathname,
    canonicalizeOpaquePathname,
    canonicalizeSearch,
    canonicalizeHash,
} from "./quirks.cp";

pub enum ProcessType: u8 {
    Pattern = 0,
    Url = 1,
}

/// Fully resolved 8-component string set after `processUrlPatternInit`.
pub struct ProcessedInit {
    protocol: ([]u8)? = null;
    username: ([]u8)? = null;
    password: ([]u8)? = null;
    hostname: ([]u8)? = null;
    port: ([]u8)? = null;
    pathname: ([]u8)? = null;
    search: ([]u8)? = null;
    hash: ([]u8)? = null;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := _.protocol) unsafe { allocator.free(v); }
        if (v := _.username) unsafe { allocator.free(v); }
        if (v := _.password) unsafe { allocator.free(v); }
        if (v := _.hostname) unsafe { allocator.free(v); }
        if (v := _.port) unsafe { allocator.free(v); }
        if (v := _.pathname) unsafe { allocator.free(v); }
        if (v := _.search) unsafe { allocator.free(v); }
        if (v := _.hash) unsafe { allocator.free(v); }
    }
}

/// Processes a `UrlPatternInit` dictionary in either `Pattern` mode (constructor)
/// or `Url` mode (`test` / `exec`), applying WHATWG base URL inheritance and canonicalization.
pub fn processUrlPatternInit(
    allocator: std.mem.Allocator,
    init: UrlPatternInit,
    kind: ProcessType,
): ProcessedInit! {
    const is_pattern = (kind == ProcessType.Pattern);
    let result = ProcessedInit {};
    errdefer result.deinit(allocator);

    let has_base = false;
    let base: ParsedUrl = undefined;
    if (b_str := init.base_url) {
        base = try parseUrlString(allocator, b_str, null);
        has_base = true;
    }
    defer if (has_base) base.deinit(allocator);

    // 1. Protocol
    if (p := init.protocol) {
        const stripped = stripTrailingColon(p);
        result.protocol = if (is_pattern) try unsafe { allocator.dupe(u8, stripped) } else try canonicalizeProtocol(allocator, stripped);
    } else if (has_base) {
        result.protocol = try processBaseUrlString(allocator, base.protocol, is_pattern);
    } else if (!is_pattern) {
        result.protocol = try unsafe { allocator.alloc(u8, 0) };
    }

    const inherit_after_protocol = init.protocol == null;

    // 2. Username
    if (u := init.username) {
        result.username = if (is_pattern) try unsafe { allocator.dupe(u8, u) } else try canonicalizeUsername(allocator, u);
    } else if (has_base and inherit_after_protocol and init.hostname == null and init.port == null and init.pathname == null and init.search == null and init.hash == null) {
        result.username = try processBaseUrlString(allocator, base.username, is_pattern);
    } else if (!is_pattern) {
        result.username = try unsafe { allocator.alloc(u8, 0) };
    }

    // 3. Password
    if (pw := init.password) {
        result.password = if (is_pattern) try unsafe { allocator.dupe(u8, pw) } else try canonicalizePassword(allocator, pw);
    } else if (has_base and inherit_after_protocol and init.username == null and init.hostname == null and init.port == null and init.pathname == null and init.search == null and init.hash == null) {
        result.password = try processBaseUrlString(allocator, base.password, is_pattern);
    } else if (!is_pattern) {
        result.password = try unsafe { allocator.alloc(u8, 0) };
    }

    // 4. Hostname
    if (h := init.hostname) {
        result.hostname = if (is_pattern) try unsafe { allocator.dupe(u8, h) } else try canonicalizeHostname(allocator, h);
    } else if (has_base and inherit_after_protocol) {
        result.hostname = try processBaseUrlString(allocator, base.hostname, is_pattern);
    } else if (!is_pattern) {
        result.hostname = try unsafe { allocator.alloc(u8, 0) };
    }

    const inherit_after_host = inherit_after_protocol and init.hostname == null;

    // 5. Port
    if (pt := init.port) {
        result.port = if (is_pattern) try unsafe { allocator.dupe(u8, pt) } else try canonicalizePort(allocator, pt, result.protocol);
    } else if (has_base and inherit_after_host) {
        result.port = try processBaseUrlString(allocator, base.port, is_pattern);
    } else if (!is_pattern) {
        result.port = try unsafe { allocator.alloc(u8, 0) };
    }

    const inherit_after_port = inherit_after_host and init.port == null;
    const is_special = if (pr := result.protocol) isSpecialScheme(pr) else false;

    // 6. Pathname
    if (pn := init.pathname) {
        if (has_base and inherit_after_port and !isAbsolutePathname(pn, is_special)) {
            const base_path = try processBaseUrlString(allocator, base.pathname, is_pattern);
            defer { unsafe { allocator.free(base_path); } }
            const slash = std.mem.lastIndexOfScalar(u8, base_path, '/');
            const dir = if (sp := slash) base_path[0..(sp + 1)] else "/";
            const combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ dir, pn });
            defer { unsafe { allocator.free(combined); } }
            result.pathname = if (is_pattern) try unsafe { allocator.dupe(u8, combined) } else try canonicalizePathname(allocator, combined);
        } else {
            if (is_pattern) {
                result.pathname = try unsafe { allocator.dupe(u8, pn) };
            } else {
                result.pathname = if (is_special) try canonicalizePathname(allocator, pn) else try canonicalizeOpaquePathname(allocator, pn);
            }
        }
    } else if (has_base and inherit_after_port) {
        result.pathname = try processBaseUrlString(allocator, base.pathname, is_pattern);
    } else if (!is_pattern) {
        result.pathname = try unsafe { allocator.alloc(u8, 0) };
    }

    const inherit_after_path = inherit_after_port and init.pathname == null;

    // 7. Search
    if (s := init.search) {
        const stripped = stripLeadingQuestion(s);
        result.search = if (is_pattern) try unsafe { allocator.dupe(u8, stripped) } else try canonicalizeSearch(allocator, stripped);
    } else if (has_base and inherit_after_path) {
        result.search = try processBaseUrlString(allocator, base.search, is_pattern);
    } else if (!is_pattern) {
        result.search = try unsafe { allocator.alloc(u8, 0) };
    }

    const inherit_after_search = inherit_after_path and init.search == null;

    // 8. Hash
    if (hs := init.hash) {
        const stripped = stripLeadingHash(hs);
        result.hash = if (is_pattern) try unsafe { allocator.dupe(u8, stripped) } else try canonicalizeHash(allocator, stripped);
    } else if (has_base and inherit_after_search) {
        result.hash = try processBaseUrlString(allocator, base.hash, is_pattern);
    } else if (!is_pattern) {
        result.hash = try unsafe { allocator.alloc(u8, 0) };
    }

    return result;
}
