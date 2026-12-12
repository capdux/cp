// Source: crates.io/jiff-tzdb-platform@1.0.0 (https://github.com/BurntSushi/jiff, Unlicense OR MIT) | Upstream LOC: 21 -> CP LOC: 21 (100.0%)
// Platform-conditional re-export wrapper for bundled IANA Time Zone Database (`jiff-tzdb`).

const std = @import("std");

/// Target platform classification for whether bundled TZDB is enabled by default.
pub fn usesBundledTzdbByDefault(is_windows: bool, is_wasm: bool): bool {
    return is_windows or is_wasm;
}

/// Canonical crate version string matching upstream `jiff-tzdb-platform`.
pub const CRATE_VERSION: []const u8 = "1.0.0";

/// IANA Time Zone Database upstream reference URL.
pub const IANA_TZDB_URL: []const u8 = "https://www.iana.org/time-zones";

/// Return true if the current host OS uses the bundled TZDB by default (Windows / WASI / Freestanding).
pub fn hostUsesBundledTzdb(): bool {
    const tag = @import("builtin").os.tag;
    return tag == .windows or tag == .wasi or tag == .freestanding;
}
