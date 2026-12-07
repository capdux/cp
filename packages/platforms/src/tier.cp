// Rust platform support tier (Tier 1, Tier 2, Tier 3)

const std = @import("std");
import { PlatformError } from "./error.cp";

/// Rust platform support tier (Tier 1, Tier 2, Tier 3)
pub enum Tier {
    /// Tier 1 platforms can be thought of as “guaranteed to work”.
    /// Specifically they will each satisfy the following requirements:
    ///
    /// * Official binary releases are provided for the platform.
    /// * Automated testing is set up to run tests for the platform.
    /// * Landing changes to the rust-lang/rust repository’s master branch
    ///   is gated on tests passing.
    /// * Documentation for how to use and how to build the platform is available.
    One,
    /// Tier 2 platforms can be thought of as “guaranteed to build”. Automated
    /// tests are not run so it’s not guaranteed to produce a working build,
    /// but platforms often work to quite a good degree and patches are always
    /// welcome!
    ///
    /// Specifically, these platforms are required to have each of the following:
    ///
    /// * Official binary releases are provided for the platform.
    /// * Automated building is set up, but may not be running tests.
    /// * Landing changes to the rust-lang/rust repository’s master branch is
    ///   gated on platforms building. For some platforms only the standard
    ///   library is compiled, but for others rustc and cargo are too.
    Two,
    /// Tier 3 platforms are those which the Rust codebase has support for, but
    /// which are not built or tested automatically, and may not work.
    /// Official builds are not available.
    Three,

    /// String representing this `Tier` matching Rust cfg value.
    pub fn asStr(): []const u8 {
        switch (_) {
            Tier.One => return "tier1",
            Tier.Two => return "tier2",
            Tier.Three => return "tier3",
        }
    }

    /// Parse a `Tier` from its Rust cfg string.
    pub static fn fromStr(raw: []const u8): PlatformError!Tier {
        if (std.mem.eql(u8, raw, "tier1")) { return Tier.One; }
        if (std.mem.eql(u8, raw, "tier2")) { return Tier.Two; }
        if (std.mem.eql(u8, raw, "tier3")) { return Tier.Three; }
        return PlatformError.InvalidValue;
    }

    /// Get a number identifying this tier (`1`, `2`, or `3`).
    pub fn toUsize(): usize {
        switch (_) {
            Tier.One => return 1,
            Tier.Two => return 2,
            Tier.Three => return 3,
        }
    }

    /// Construct a `Tier` from its numeric level (`1`, `2`, or `3`).
    pub static fn fromUsize(num: usize): PlatformError!Tier {
        if (num == 1) { return Tier.One; }
        if (num == 2) { return Tier.Two; }
        if (num == 3) { return Tier.Three; }
        return PlatformError.InvalidValue;
    }
}
