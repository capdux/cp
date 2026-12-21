// RFC 3986 Section 3.1 URI Scheme component (mirroring uriparse/src/scheme.rs).
const std = @import("std");
import { isSchemeChar } from "./utility.cp";
import {
    SchemeStatus,
    REGISTERED_SCHEMES,
    lookupRegisteredScheme,
    defaultPortForScheme,
} from "./scheme_table.cp";

pub error SchemeError {
    Empty,
    StartsWithNonAlphabetic,
    InvalidCharacter,
    OutOfMemory,
}

/// Result of parsing a scheme prefix from a URI string.
pub struct ParsedScheme {
    pub scheme: Scheme,
    pub rest: []const u8,
}

/// An RFC 3986 URI Scheme (`ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )`).
/// Tracks whether the scheme is in the IANA registry (304 schemes) and whether it is normalized (lowercase).
pub struct Scheme {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub registry_index: usize?,
    pub normalized: bool,

    /// Strictly parses an RFC 3986 scheme string (without trailing `:`).
    pub static fn parse(value: []const u8): SchemeError!Scheme {
        if (value.len == 0) return SchemeError.Empty;
        const first = value[0];
        if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'))) {
            return SchemeError.StartsWithNonAlphabetic;
        }
        let norm = !(first >= 'A' && first <= 'Z');
        for (i of 1..value.len) {
            const b = value[i];
            if (!isSchemeChar(b)) return SchemeError.InvalidCharacter;
            if (b >= 'A' && b <= 'Z') norm = false;
        }
        const reg_idx = lookupRegisteredScheme(value);
        return Scheme {
            raw: value,
            owned: null,
            alloc: null,
            registry_index: reg_idx,
            normalized: norm,
        };
    }

    /// Parses a leading `<scheme>:` prefix from `input`, returning both the `Scheme` and the remaining slice.
    pub static fn parsePrefix(input: []const u8): SchemeError!ParsedScheme {
        if (input.len == 0) return SchemeError.Empty;
        const first = input[0];
        if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'))) {
            return SchemeError.StartsWithNonAlphabetic;
        }
        let norm = !(first >= 'A' && first <= 'Z');
        let i: usize = 1;
        while (i < input.len) {
            const b = input[i];
            if (b == ':') {
                const slice = input[0..i];
                const reg_idx = lookupRegisteredScheme(slice);
                return ParsedScheme {
                    scheme: Scheme {
                        raw: slice,
                        owned: null,
                        alloc: null,
                        registry_index: reg_idx,
                        normalized: norm,
                    },
                    rest: input[i + 1 ..],
                };
            }
            if (!isSchemeChar(b)) return SchemeError.InvalidCharacter;
            if (b >= 'A' && b <= 'Z') norm = false;
            i += 1;
        }
        return SchemeError.InvalidCharacter;
    }

    /// Common well-known scheme constructors.
    pub static fn http(): Scheme { return Scheme.parse("http") catch unreachable; }
    pub static fn https(): Scheme { return Scheme.parse("https") catch unreachable; }
    pub static fn ws(): Scheme { return Scheme.parse("ws") catch unreachable; }
    pub static fn wss(): Scheme { return Scheme.parse("wss") catch unreachable; }
    pub static fn ftp(): Scheme { return Scheme.parse("ftp") catch unreachable; }
    pub static fn file(): Scheme { return Scheme.parse("file") catch unreachable; }
    pub static fn data(): Scheme { return Scheme.parse("data") catch unreachable; }
    pub static fn mailto(): Scheme { return Scheme.parse("mailto") catch unreachable; }
    pub static fn urn(): Scheme { return Scheme.parse("urn") catch unreachable; }
    pub static fn ssh(): Scheme { return Scheme.parse("ssh") catch unreachable; }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) {
                a.free(buf);
            }
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Scheme {
        const dup = try unsafe { alloc.dupe(u8, _.raw) };
        return Scheme {
            raw: dup,
            owned: dup,
            alloc: alloc,
            registry_index: _.registry_index,
            normalized: _.normalized,
        };
    }

    /// Returns the scheme string (exact parsed case, or lowercase after `normalize`).
    pub fn asStr(): []const u8 {
        return _.raw;
    }

    /// Returns the canonical lowercase IANA name if registered, otherwise `_.raw`.
    pub fn canonicalStr(): []const u8 {
        if (idx := _.registry_index) {
            return REGISTERED_SCHEMES[idx].name;
        }
        return _.raw;
    }

    /// Returns the IANA registration status (`Permanent`, `Provisional`, `Historical`, or `Unregistered`).
    pub fn status(): SchemeStatus {
        if (idx := _.registry_index) {
            return REGISTERED_SCHEMES[idx].status;
        }
        return .Unregistered;
    }

    pub fn isRegistered(): bool {
        return _.registry_index != null;
    }

    pub fn isNormalized(): bool {
        return _.normalized;
    }

    /// Returns the well-known default port for this scheme, if any (e.g. 80 for http, 443 for https).
    pub fn defaultPort(): u16? {
        return defaultPortForScheme(_.raw);
    }

    /// Normalizes the scheme to lowercase (RFC 3986 Section 6.2.2.1).
    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.normalized) return;
        if (idx := _.registry_index) {
            if (buf := _.owned) {
                if (a := _.alloc) a.free(buf);
                _.owned = null;
            }
            _.raw = REGISTERED_SCHEMES[idx].name;
            _.normalized = true;
            return;
        }
        let lower = try unsafe { alloc.alloc(u8, _.raw.len) };
        for (i of 0.._.raw.len) {
            lower[i] = std.ascii.toLower(_.raw[i]);
        }
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
        }
        _.raw = lower;
        _.owned = lower;
        _.alloc = alloc;
        _.normalized = true;
    }

    /// RFC 3986 case-insensitive scheme equality.
    pub fn eql(other: Scheme): bool {
        if (_.registry_index != null && other.registry_index != null) {
            return _.registry_index.? == other.registry_index.?;
        }
        return std.ascii.eqlIgnoreCase(_.raw, other.raw);
    }

    pub fn eqlStr(s: []const u8): bool {
        return std.ascii.eqlIgnoreCase(_.raw, s);
    }

    pub fn hashVal(): u64 {
        let h: u64 = 14695981039346656037;
        for (i of 0.._.raw.len) {
            h = (h ^ @as(u64, std.ascii.toLower(_.raw[i]))) *% 1099511628211;
        }
        return h;
    }
}
