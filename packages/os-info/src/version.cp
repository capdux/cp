// Operating system version parsing, comparison, and formatting
// 1:1 port of crates.io/os_info@3.15.0 src/version.rs

const std = @import("std");
import { trim } from "cap:ascii";

/// Discriminant for `Version`.
pub enum VersionKind {
    Unknown,
    Semantic,
    Rolling,
    Custom,
}

/// Parsed semantic version triple `(major, minor, patch)`.
pub struct SemVerTriple {
    major: u64,
    minor: u64,
    patch: u64,
}

/// Operating system version matching `os_info::Version`.
pub struct Version {
    kind: VersionKind,
    major: u64 = 0,
    minor: u64 = 0,
    patch: u64 = 0,
    text: ([]const u8)? = null,

    pub static fn unknown(): Version {
        return Version { kind: .Unknown };
    }

    pub static fn semantic(major: u64, minor: u64, patch: u64): Version {
        return Version {
            kind: .Semantic,
            major: major,
            minor: minor,
            patch: patch,
        };
    }

    pub static fn rolling(date: ([]const u8)?): Version {
        return Version {
            kind: .Rolling,
            text: date,
        };
    }

    pub static fn custom(s: []const u8): Version {
        return Version {
            kind: .Custom,
            text: s,
        };
    }

    /// Constructs a `Version` from a string slice (borrows `s` if Custom).
    /// Returns `Unknown` if empty, `Semantic` if parseable as `major[.minor[.patch]]`,
    /// otherwise `Custom`.
    pub static fn fromString(s: []const u8): Version {
        if (s.len == 0) return Version.unknown();
        if (sv := parseVersion(s)) {
            return Version.semantic(sv.major, sv.minor, sv.patch);
        }
        return Version.custom(s);
    }

    /// Allocates an owned copy of `Version` (duplicating `text` when present).
    pub static fn fromStringOwned(alloc: std.mem.Allocator, s: []const u8): !Version {
        if (s.len == 0) return Version.unknown();
        if (sv := parseVersion(s)) {
            return Version.semantic(sv.major, sv.minor, sv.patch);
        }
        return Version.custom(try unsafe { alloc.dupe(u8, s) });
    }

    pub fn isUnknown(): bool {
        return _.kind == .Unknown;
    }

    pub fn isSemantic(): bool {
        return _.kind == .Semantic;
    }

    pub fn isRolling(): bool {
        return _.kind == .Rolling;
    }

    pub fn isCustom(): bool {
        return _.kind == .Custom;
    }

    pub fn eql(other: Version): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Unknown => return true,
            .Semantic => return _.major == other.major && _.minor == other.minor && _.patch == other.patch,
            .Rolling, .Custom => {
                if (a := _.text) {
                    if (b := other.text) return std.mem.eql(u8, a, b);
                    return false;
                }
                return other.text == null;
            },
        }
    }

    /// Lexicographic ordering matching `#[derive(PartialOrd, Ord)]` on `os_info::Version`.
    pub fn compare(other: Version): i8 {
        const ka: u8 = @intFromEnum(_.kind);
        const kb: u8 = @intFromEnum(other.kind);
        if (ka < kb) return -1;
        if (ka > kb) return 1;
        switch (_.kind) {
            .Unknown => return 0,
            .Semantic => {
                if (_.major < other.major) return -1;
                if (_.major > other.major) return 1;
                if (_.minor < other.minor) return -1;
                if (_.minor > other.minor) return 1;
                if (_.patch < other.patch) return -1;
                if (_.patch > other.patch) return 1;
                return 0;
            },
            .Rolling, .Custom => {
                if (a := _.text) {
                    if (b := other.text) {
                        return switch (std.mem.order(u8, a, b)) {
                            .lt => -1,
                            .eq => 0,
                            .gt => 1,
                        };
                    }
                    return 1;
                }
                return if (other.text != null) -1 else 0;
            },
        }
    }

    pub fn formatTo(alloc: std.mem.Allocator): ![]u8 {
        switch (_.kind) {
            .Unknown => return unsafe { alloc.dupe(u8, "Unknown") },
            .Semantic => return std.fmt.allocPrint(alloc, "{d}.{d}.{d}", .{ _.major, _.minor, _.patch }),
            .Rolling => {
                if (d := _.text) {
                    return std.fmt.allocPrint(alloc, "Rolling Release ({s})", .{d});
                }
                return unsafe { alloc.dupe(u8, "Rolling Release") };
            },
            .Custom => {
                if (c := _.text) {
                    return unsafe { alloc.dupe(u8, c) };
                }
                return unsafe { alloc.dupe(u8, "") };
            },
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Version {
        switch (_.kind) {
            .Unknown => return Version.unknown(),
            .Semantic => return Version.semantic(_.major, _.minor, _.patch),
            .Rolling => {
                if (d := _.text) return Version.rolling(try unsafe { alloc.dupe(u8, d) });
                return Version.rolling(null);
            },
            .Custom => {
                if (c := _.text) return Version.custom(try unsafe { alloc.dupe(u8, c) });
                return Version.custom("");
            },
        }
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        if (t := _.text) {
            if (t.len > 0) unsafe { alloc.free(t); }
        }
    }
}

/// Parses a `major[.minor[.patch]][.]` semantic version string, matching `os_info::version::parse_version`.
pub fn parseVersion(s: []const u8): SemVerTriple? {
    const trimmed = trim(s);
    if (trimmed.len == 0) return null;

    // Strip a single trailing '.' to match Rust's `split_terminator('.')`
    const body = if (trimmed[trimmed.len - 1] == '.') trimmed[0 .. trimmed.len - 1] else trimmed;
    if (body.len == 0) return null;

    let it = std.mem.splitScalar(u8, body, '.');
    const p1 = it.next() ?? return null;
    const major = std.fmt.parseInt(u64, p1, 10) catch return null;

    let minor: u64 = 0;
    if (p2 := it.next()) {
        minor = std.fmt.parseInt(u64, p2, 10) catch return null;
    }

    let patch: u64 = 0;
    if (p3 := it.next()) {
        patch = std.fmt.parseInt(u64, p3, 10) catch return null;
    }

    if (it.next() != null) return null;

    return SemVerTriple {
        major: major,
        minor: minor,
        patch: patch,
    };
}
