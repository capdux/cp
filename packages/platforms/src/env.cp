// target_env: Target environment / ABI / libc

const std = @import("std");
import { PlatformError } from "./error.cp";

/// target_env: Target environment / ABI / libc
pub enum Env {
    /// ``: None
    None,
    /// `gnu`: The GNU C Library (glibc)
    Gnu,
    /// `macabi`
    Macabi,
    /// `mlibc`
    Mlibc,
    /// `msvc`: Microsoft Visual C(++)
    Msvc,
    /// `musl`: Clean, efficient, standards-conformant libc implementation.
    Musl,
    /// `newlib`
    Newlib,
    /// `nto70`
    Nto70,
    /// `nto71`
    Nto71,
    /// `nto71_iosock`
    Nto71Iosock,
    /// `ohos`
    OhOS,
    /// `p1`
    P1,
    /// `p2`
    P2,
    /// `p3`
    P3,
    /// `relibc`
    Relibc,
    /// `sgx`: Intel Software Guard Extensions (SGX) Enclave
    Sgx,
    /// `sim`
    Sim,
    /// `uclibc`: C library for developing embedded Linux systems
    UClibc,
    /// `v5`
    V5,

    /// String representing this `Env` matching Rust cfg value.
    pub fn asStr(): []const u8 {
        switch (_) {
            Env.None => return "",
            Env.Gnu => return "gnu",
            Env.Macabi => return "macabi",
            Env.Mlibc => return "mlibc",
            Env.Msvc => return "msvc",
            Env.Musl => return "musl",
            Env.Newlib => return "newlib",
            Env.Nto70 => return "nto70",
            Env.Nto71 => return "nto71",
            Env.Nto71Iosock => return "nto71_iosock",
            Env.OhOS => return "ohos",
            Env.P1 => return "p1",
            Env.P2 => return "p2",
            Env.P3 => return "p3",
            Env.Relibc => return "relibc",
            Env.Sgx => return "sgx",
            Env.Sim => return "sim",
            Env.UClibc => return "uclibc",
            Env.V5 => return "v5",
        }
    }

    /// Parse a `Env` from its Rust cfg string.
    pub static fn fromStr(raw: []const u8): PlatformError!Env {
        if (std.mem.eql(u8, raw, "")) { return Env.None; }
        if (std.mem.eql(u8, raw, "gnu")) { return Env.Gnu; }
        if (std.mem.eql(u8, raw, "macabi")) { return Env.Macabi; }
        if (std.mem.eql(u8, raw, "mlibc")) { return Env.Mlibc; }
        if (std.mem.eql(u8, raw, "msvc")) { return Env.Msvc; }
        if (std.mem.eql(u8, raw, "musl")) { return Env.Musl; }
        if (std.mem.eql(u8, raw, "newlib")) { return Env.Newlib; }
        if (std.mem.eql(u8, raw, "nto70")) { return Env.Nto70; }
        if (std.mem.eql(u8, raw, "nto71")) { return Env.Nto71; }
        if (std.mem.eql(u8, raw, "nto71_iosock")) { return Env.Nto71Iosock; }
        if (std.mem.eql(u8, raw, "ohos")) { return Env.OhOS; }
        if (std.mem.eql(u8, raw, "p1")) { return Env.P1; }
        if (std.mem.eql(u8, raw, "p2")) { return Env.P2; }
        if (std.mem.eql(u8, raw, "p3")) { return Env.P3; }
        if (std.mem.eql(u8, raw, "relibc")) { return Env.Relibc; }
        if (std.mem.eql(u8, raw, "sgx")) { return Env.Sgx; }
        if (std.mem.eql(u8, raw, "sim")) { return Env.Sim; }
        if (std.mem.eql(u8, raw, "uclibc")) { return Env.UClibc; }
        if (std.mem.eql(u8, raw, "v5")) { return Env.V5; }
        return PlatformError.InvalidValue;
    }
}
