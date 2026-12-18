// Platform requirements: glob-like expressions for matching Rust target triples.

const std = @import("std");
import { PlatformError } from "./error.cp";
import { Platform } from "./platform.cp";
import { ALL } from "./all_platforms.cp";

const WILDCARD: u8 = '*';

/// Iterator over all `Platform` entries matching a `PlatformReq`.
pub struct MatchingPlatformsIter {
    req: PlatformReq,
    platforms: []const Platform,
    idx: usize,

    pub static fn init(req: PlatformReq, platforms: []const Platform): MatchingPlatformsIter {
        return MatchingPlatformsIter {
            req: req,
            platforms: platforms,
            idx: 0,
        };
    }

    pub fn next(*_): Platform? {
        while (_.idx < _.platforms.len) {
            const p = _.platforms[_.idx];
            _.idx += 1;
            if (_.req.matches(p)) {
                return p;
            }
        }
        return null;
    }
}

/// Platform requirements: glob-like expressions for matching Rust platforms
/// as identified by a target triple, e.g. `i686-apple-darwin`, `*-gnu`,
/// `x86_64-*`, `*windows*`, or `*`.
pub struct PlatformReq {
    pattern: []const u8,

    /// Parse and validate a `PlatformReq`.
    /// Must be non-empty and match at least one known Rust platform.
    pub static fn fromStr(req_str: []const u8): PlatformError!PlatformReq {
        if (req_str.len == 0) {
            return PlatformError.InvalidPlatformReq;
        }
        const req = PlatformReq { pattern: req_str };
        let iter = req.matchingPlatforms();
        if (iter.next() == null) {
            return PlatformError.InvalidPlatformReq;
        }
        return req;
    }

    /// Borrow this platform requirement as a string slice.
    pub fn asStr(): []const u8 {
        return _.pattern;
    }

    /// Returns `true` if `other` has the same requirement string.
    pub fn eql(other: PlatformReq): bool {
        return std.mem.eql(u8, _.pattern, other.pattern);
    }

    /// Does this platform requirement match the given `Platform`?
    pub fn matches(platform: Platform): bool {
        const s = _.pattern;
        if (s.len == 0) {
            return false;
        }
        // Universal matcher `*`
        if (s.len == 1 && s[0] == WILDCARD) {
            return true;
        }
        const starts_with_wildcard = s[0] == WILDCARD;
        const ends_with_wildcard = s[s.len - 1] == WILDCARD;

        if (starts_with_wildcard) {
            if (ends_with_wildcard) {
                // Contains expression: `*windows*`
                if (s.len <= 2) {
                    return true;
                }
                return std.mem.indexOf(u8, platform.target_triple, s[1 .. s.len - 1]) != null;
            } else {
                // Suffix expression: `*-gnu`
                return std.mem.endsWith(u8, platform.target_triple, s[1..]);
            }
        } else if (ends_with_wildcard) {
            // Prefix expression: `x86_64-*`
            return std.mem.startsWith(u8, platform.target_triple, s[0 .. s.len - 1]);
        } else {
            // Direct comparison
            return std.mem.eql(u8, s, platform.target_triple);
        }
    }

    /// Returns an iterator over all known platforms matching this requirement.
    pub fn matchingPlatforms(): MatchingPlatformsIter {
        return MatchingPlatformsIter.init(_.*, &ALL);
    }

    /// Returns an iterator over matching platforms from a custom slice.
    pub fn matchingIn(platforms: []const Platform): MatchingPlatformsIter {
        return MatchingPlatformsIter.init(_.*, platforms);
    }
}
