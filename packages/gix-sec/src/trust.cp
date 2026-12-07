// gix-sec/src/trust.cp — Trust level model and path-ownership trust derivation.

import { isPathOwnedByCurrentUser, OwnershipError } from "./identity.cp";

const std = @import("std");

/// A way to specify how 'safe' we feel about a resource, typically about a git repository.
pub enum Trust: u8 {
    /// Caution is warranted when using the resource.
    Reduced = 0,
    /// We have no doubts that this resource means no harm and it can be used at will.
    Full = 1,

    /// Return `true` if this trust level is `Trust.Full`.
    pub fn isFull(): bool {
        return _ == Trust.Full;
    }

    /// Return `true` if this trust level is `Trust.Reduced`.
    pub fn isReduced(): bool {
        return _ == Trust.Reduced;
    }

    /// Compare two trust levels (`Reduced < Full`).
    pub fn cmp(other: Trust): i8 {
        const a = @intFromEnum(_);
        const b = @intFromEnum(other);
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Return the lower (more cautious) of two trust levels.
    pub fn min(other: Trust): Trust {
        return if (@intFromEnum(_) <= @intFromEnum(other)) _ else other;
    }

    /// Return the higher (more permissive) of two trust levels.
    pub fn max(other: Trust): Trust {
        return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other;
    }

    /// Format this trust level as a static string.
    pub fn toStr(): []const u8 {
        return switch (_) {
            .Reduced => "Reduced",
            .Full => "Full",
        };
    }

    /// Parse a trust level from string (case-insensitive for `full` / `reduced`).
    pub static fn fromStr(s: []const u8): Trust? {
        if (std.ascii.eqlIgnoreCase(s, "full")) return Trust.Full;
        if (std.ascii.eqlIgnoreCase(s, "reduced")) return Trust.Reduced;
        return null;
    }

    /// Derive `Full` trust if `path` is owned by the user executing the current process,
    /// or `Reduced` trust otherwise.
    pub static fn fromPathOwnership(path: []const u8): TrustResult {
        const res = isPathOwnedByCurrentUser(path);
        if (!res.ok) {
            return TrustResult.err(res.err_kind);
        }
        return TrustResult.success(if (res.owned) Trust.Full else Trust.Reduced);
    }
}

/// Result of deriving a `Trust` level from path ownership.
pub struct TrustResult {
    ok: bool = false,
    value: Trust = Trust.Reduced,
    err_kind: OwnershipError = OwnershipError.None,

    pub static fn success(val: Trust): TrustResult {
        return TrustResult { ok: true, value: val, err_kind: OwnershipError.None };
    }

    pub static fn err(kind: OwnershipError): TrustResult {
        return TrustResult { ok: false, value: Trust.Reduced, err_kind: kind };
    }

    pub fn unwrapOr(fallback: Trust): Trust {
        return if (_.ok) _.value else fallback;
    }
}

/// Mapping of `Trust` levels to configuration or policy values (one for `Full`, one for `Reduced`).
pub struct TrustMap<T> {
    full: T,
    reduced: T,

    pub static fn init(full_val: T, reduced_val: T): TrustMap<T> {
        return TrustMap<T> { full: full_val, reduced: reduced_val };
    }

    pub fn byTrust(trust: Trust): T {
        return switch (trust) {
            .Full => _.full,
            .Reduced => _.reduced,
        };
    }
}
