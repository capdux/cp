// Source: crates.io/env_home@0.1.0 (https://github.com/notpeter/env-home, MIT OR Apache-2.0) | Upstream LOC: 62 -> CP LOC: 73 (117.7%)

//! env_home is a general purpose package for determining the current user
//! home directory in a platform independent manner via environment variables.
//!
//! This package is implemented in pure CP and has no external dependencies.
//!
//! It is meant as a lightweight, drop-in replacement for `std::env::home_dir`
//! provided by the Rust Standard Library which was deprecated in Rust 1.29.0.

const std = @import("std");
const builtin = @import("builtin");

/// Platform selector for deterministic testing of Unix, Windows, and other targets.
pub enum Platform {
    Unix,
    Windows,
    Other,

    pub static fn current() -> Platform {
        if (builtin.os.tag == .windows) return Platform.Windows;
        if (builtin.os.tag == .linux or builtin.os.tag == .macos or
            builtin.os.tag == .freebsd or builtin.os.tag == .netbsd or
            builtin.os.tag == .openbsd or builtin.os.tag == .dragonfly or
            builtin.os.tag == .haiku or builtin.os.tag == .illumos)
        {
            return Platform.Unix;
        }
        return Platform.Other;
    }
}

fn readEnvNonEmpty(key: [*:0]const u8) -> ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const val = std.mem.span(raw);
    if (val.len == 0) return null;
    return val;
}

fn nonEmpty(opt: ([]const u8)?) -> ([]const u8)? {
    if (v := opt) {
        if (v.len > 0) return v;
    }
    return null;
}

/// Resolves the home directory for an explicit platform and optional environment values.
///
/// * On Unix, checks `home_val` (`HOME`)
/// * On Windows, checks `userprofile_val` (`USERPROFILE`)
/// * On other platforms, always returns `null`
/// * If unset or empty string `""`, returns `null`
pub fn envHomeDirWith(platform: Platform, home_val: ([]const u8)?, userprofile_val: ([]const u8)?) -> ([]const u8)? {
    return switch (platform) {
        .Unix => nonEmpty(home_val),
        .Windows => nonEmpty(userprofile_val),
        .Other => null,
    };
}

/// Returns the path of the current user's home directory if known.
///
/// * On Unix, checks the `HOME` environment variable
/// * On Windows, checks the `USERPROFILE` environment variable
/// * On other platforms, returns `null`
/// * If the environment variable is unset or empty (`""`), returns `null`
pub fn envHomeDir() -> ([]const u8)? {
    return switch (Platform.current()) {
        .Unix => readEnvNonEmpty("HOME"),
        .Windows => readEnvNonEmpty("USERPROFILE"),
        .Other => null,
    };
}
