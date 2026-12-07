// Operating system bitness representation and platform parsers
// 1:1 port of crates.io/os_info@3.15.0 src/bitness.rs

const std = @import("std");
import { trim } from "cap:ascii";

/// Operating system architecture bitness (`os_info::Bitness`).
pub enum Bitness {
    /// Unknown bitness (unable to determine).
    Unknown,
    /// 32-bit.
    X32,
    /// 64-bit.
    X64,

    /// Human-readable display string matching `impl Display for os_info::Bitness`.
    pub fn displayName(): []const u8 {
        return switch (_) {
            .Unknown => "unknown bitness",
            .X32 => "32-bit",
            .X64 => "64-bit",
        };
    }

    /// Returns true if bitness is 64-bit.
    pub fn is64(): bool {
        return _ == .X64;
    }

    /// Returns true if bitness is 32-bit.
    pub fn is32(): bool {
        return _ == .X32;
    }
}

/// Parses `getconf LONG_BIT` output (`"32\n"` or `"64\n"`).
pub fn parseGetconfLongBit(stdout: []const u8): Bitness {
    const t = trim(stdout);
    if (std.mem.eql(u8, t, "32")) return .X32;
    if (std.mem.eql(u8, t, "64")) return .X64;
    return .Unknown;
}

/// Parses NetBSD / OpenBSD `sysctl -n hw.machine_arch` or `hw.machine` output.
pub fn parseSysctlArchBitness(stdout: []const u8): Bitness {
    const t = trim(stdout);
    if (std.mem.eql(u8, t, "amd64") ||
        std.mem.eql(u8, t, "x86_64") ||
        std.mem.eql(u8, t, "aarch64") ||
        std.mem.eql(u8, t, "arm64") ||
        std.mem.eql(u8, t, "sparc64") ||
        std.mem.eql(u8, t, "riscv64") ||
        std.mem.eql(u8, t, "ppc64le") ||
        std.mem.eql(u8, t, "s390x"))
    {
        return .X64;
    }
    if (std.mem.eql(u8, t, "i386") ||
        std.mem.eql(u8, t, "i686") ||
        std.mem.eql(u8, t, "earmv7hf") ||
        std.mem.eql(u8, t, "armv7l") ||
        std.mem.eql(u8, t, "arm"))
    {
        return .X32;
    }
    return .Unknown;
}

/// Parses illumos `isainfo -b` output (`"64\n"` or `"32\n"`).
pub fn parseIsainfoBitness(stdout: []const u8): Bitness {
    const t = trim(stdout);
    if (std.mem.eql(u8, t, "64")) return .X64;
    if (std.mem.eql(u8, t, "32")) return .X32;
    return .Unknown;
}

/// Parses AIX `prtconf -c` output (`"CPU Type: 64-bit\n"` or `"CPU Type: 32-bit\n"`).
pub fn parsePrtconfBitness(stdout: []const u8): Bitness {
    const t = trim(stdout);
    if (std.mem.eql(u8, t, "CPU Type: 64-bit")) return .X64;
    if (std.mem.eql(u8, t, "CPU Type: 32-bit")) return .X32;
    return .Unknown;
}

/// Maps a macOS / generic architecture string (`"arm64"`, `"x86_64"`, `"i386"`, etc.) to `Bitness`.
pub fn bitnessFromArch(arch: []const u8): Bitness {
    return parseSysctlArchBitness(arch);
}

/// Detects the current host operating system bitness.
pub fn getBitness(): Bitness {
    if (@sizeOf(usize) == 8) return .X64;
    if (@sizeOf(usize) == 4) return .X32;
    return .Unknown;
}
