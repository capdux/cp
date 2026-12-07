// target_os: Target operating system

const std = @import("std");
import { PlatformError } from "./error.cp";

/// target_os: Target operating system
pub enum Os {
    /// `aix`
    Aix,
    /// `amdhsa`
    Amdhsa,
    /// `android`: Google's Android mobile operating system
    Android,
    /// `cuda`: CUDA parallel computing platform
    Cuda,
    /// `cygwin`
    Cygwin,
    /// `dragonfly`: DragonflyBSD
    Dragonfly,
    /// `emscripten`: The emscripten JavaScript transpiler
    Emscripten,
    /// `espidf`
    Espidf,
    /// `freebsd`: The FreeBSD operating system
    FreeBSD,
    /// `fuchsia`: Google's next-gen Rust OS
    Fuchsia,
    /// `haiku`: Haiku, an open source BeOS clone
    Haiku,
    /// `helenos`
    HelenOS,
    /// `hermit`: HermitCore is a novel unikernel operating system targeting a scalable and predictable runtime behavior for HPC and cloud environments
    Hermit,
    /// `horizon`
    Horizon,
    /// `hurd`
    Hurd,
    /// `hyperlight`
    Hyperlight,
    /// `illumos`: illumos is a partly free and open-source Unix operating system based on OpenSolaris
    IllumOS,
    /// `ios`: Apple's iOS mobile operating system
    iOS,
    /// `l4re`
    L4re,
    /// `linux`: Linux
    Linux,
    /// `lynxos178`
    Lynxos178,
    /// `macos`: Apple's Mac OS X
    MacOS,
    /// `managarm`
    Managarm,
    /// `motor`
    Motor,
    /// `netbsd`: The NetBSD operating system
    NetBSD,
    /// `none`
    None,
    /// `nto`
    Nto,
    /// `nuttx`
    Nuttx,
    /// `openbsd`: The OpenBSD operating system
    OpenBSD,
    /// `ps3`
    Ps3,
    /// `psp`
    Psp,
    /// `psx`
    Psx,
    /// `qnx`
    Qnx,
    /// `qtee`
    Qtee,
    /// `qurt`
    Qurt,
    /// `redox`: Redox, a Unix-like OS written in Rust
    Redox,
    /// `rtems`
    Rtems,
    /// `serenity`
    Serenity,
    /// `solaris`: Oracle's (formerly Sun) Solaris operating system
    Solaris,
    /// `solid_asp3`
    SolidAsp3,
    /// `teeos`
    TeeOS,
    /// `trusty`
    Trusty,
    /// `tvos`
    TvOS,
    /// `uefi`
    Uefi,
    /// `unknown`
    Unknown,
    /// `vexos`
    VexOS,
    /// `visionos`
    VisionOS,
    /// `vita`
    Vita,
    /// `vxworks`: VxWorks is a deterministic, priority-based preemptive RTOS with low latency and minimal jitter
    VxWorks,
    /// `wasi`: The WebAssembly System Interface
    Wasi,
    /// `watchos`
    WatchOS,
    /// `windows`: Microsoft's Windows operating system
    Windows,
    /// `xous`
    Xous,
    /// `zkvm`
    Zkvm,

    /// String representing this `Os` matching Rust cfg value.
    pub fn asStr(): []const u8 {
        switch (_) {
            Os.Aix => return "aix",
            Os.Amdhsa => return "amdhsa",
            Os.Android => return "android",
            Os.Cuda => return "cuda",
            Os.Cygwin => return "cygwin",
            Os.Dragonfly => return "dragonfly",
            Os.Emscripten => return "emscripten",
            Os.Espidf => return "espidf",
            Os.FreeBSD => return "freebsd",
            Os.Fuchsia => return "fuchsia",
            Os.Haiku => return "haiku",
            Os.HelenOS => return "helenos",
            Os.Hermit => return "hermit",
            Os.Horizon => return "horizon",
            Os.Hurd => return "hurd",
            Os.Hyperlight => return "hyperlight",
            Os.IllumOS => return "illumos",
            Os.iOS => return "ios",
            Os.L4re => return "l4re",
            Os.Linux => return "linux",
            Os.Lynxos178 => return "lynxos178",
            Os.MacOS => return "macos",
            Os.Managarm => return "managarm",
            Os.Motor => return "motor",
            Os.NetBSD => return "netbsd",
            Os.None => return "none",
            Os.Nto => return "nto",
            Os.Nuttx => return "nuttx",
            Os.OpenBSD => return "openbsd",
            Os.Ps3 => return "ps3",
            Os.Psp => return "psp",
            Os.Psx => return "psx",
            Os.Qnx => return "qnx",
            Os.Qtee => return "qtee",
            Os.Qurt => return "qurt",
            Os.Redox => return "redox",
            Os.Rtems => return "rtems",
            Os.Serenity => return "serenity",
            Os.Solaris => return "solaris",
            Os.SolidAsp3 => return "solid_asp3",
            Os.TeeOS => return "teeos",
            Os.Trusty => return "trusty",
            Os.TvOS => return "tvos",
            Os.Uefi => return "uefi",
            Os.Unknown => return "unknown",
            Os.VexOS => return "vexos",
            Os.VisionOS => return "visionos",
            Os.Vita => return "vita",
            Os.VxWorks => return "vxworks",
            Os.Wasi => return "wasi",
            Os.WatchOS => return "watchos",
            Os.Windows => return "windows",
            Os.Xous => return "xous",
            Os.Zkvm => return "zkvm",
        }
    }

    /// Parse a `Os` from its Rust cfg string.
    pub static fn fromStr(raw: []const u8): PlatformError!Os {
        if (std.mem.eql(u8, raw, "aix")) { return Os.Aix; }
        if (std.mem.eql(u8, raw, "amdhsa")) { return Os.Amdhsa; }
        if (std.mem.eql(u8, raw, "android")) { return Os.Android; }
        if (std.mem.eql(u8, raw, "cuda")) { return Os.Cuda; }
        if (std.mem.eql(u8, raw, "cygwin")) { return Os.Cygwin; }
        if (std.mem.eql(u8, raw, "dragonfly")) { return Os.Dragonfly; }
        if (std.mem.eql(u8, raw, "emscripten")) { return Os.Emscripten; }
        if (std.mem.eql(u8, raw, "espidf")) { return Os.Espidf; }
        if (std.mem.eql(u8, raw, "freebsd")) { return Os.FreeBSD; }
        if (std.mem.eql(u8, raw, "fuchsia")) { return Os.Fuchsia; }
        if (std.mem.eql(u8, raw, "haiku")) { return Os.Haiku; }
        if (std.mem.eql(u8, raw, "helenos")) { return Os.HelenOS; }
        if (std.mem.eql(u8, raw, "hermit")) { return Os.Hermit; }
        if (std.mem.eql(u8, raw, "horizon")) { return Os.Horizon; }
        if (std.mem.eql(u8, raw, "hurd")) { return Os.Hurd; }
        if (std.mem.eql(u8, raw, "hyperlight")) { return Os.Hyperlight; }
        if (std.mem.eql(u8, raw, "illumos")) { return Os.IllumOS; }
        if (std.mem.eql(u8, raw, "ios")) { return Os.iOS; }
        if (std.mem.eql(u8, raw, "l4re")) { return Os.L4re; }
        if (std.mem.eql(u8, raw, "linux")) { return Os.Linux; }
        if (std.mem.eql(u8, raw, "lynxos178")) { return Os.Lynxos178; }
        if (std.mem.eql(u8, raw, "macos")) { return Os.MacOS; }
        if (std.mem.eql(u8, raw, "managarm")) { return Os.Managarm; }
        if (std.mem.eql(u8, raw, "motor")) { return Os.Motor; }
        if (std.mem.eql(u8, raw, "netbsd")) { return Os.NetBSD; }
        if (std.mem.eql(u8, raw, "none")) { return Os.None; }
        if (std.mem.eql(u8, raw, "nto")) { return Os.Nto; }
        if (std.mem.eql(u8, raw, "nuttx")) { return Os.Nuttx; }
        if (std.mem.eql(u8, raw, "openbsd")) { return Os.OpenBSD; }
        if (std.mem.eql(u8, raw, "ps3")) { return Os.Ps3; }
        if (std.mem.eql(u8, raw, "psp")) { return Os.Psp; }
        if (std.mem.eql(u8, raw, "psx")) { return Os.Psx; }
        if (std.mem.eql(u8, raw, "qnx")) { return Os.Qnx; }
        if (std.mem.eql(u8, raw, "qtee")) { return Os.Qtee; }
        if (std.mem.eql(u8, raw, "qurt")) { return Os.Qurt; }
        if (std.mem.eql(u8, raw, "redox")) { return Os.Redox; }
        if (std.mem.eql(u8, raw, "rtems")) { return Os.Rtems; }
        if (std.mem.eql(u8, raw, "serenity")) { return Os.Serenity; }
        if (std.mem.eql(u8, raw, "solaris")) { return Os.Solaris; }
        if (std.mem.eql(u8, raw, "solid_asp3")) { return Os.SolidAsp3; }
        if (std.mem.eql(u8, raw, "teeos")) { return Os.TeeOS; }
        if (std.mem.eql(u8, raw, "trusty")) { return Os.Trusty; }
        if (std.mem.eql(u8, raw, "tvos")) { return Os.TvOS; }
        if (std.mem.eql(u8, raw, "uefi")) { return Os.Uefi; }
        if (std.mem.eql(u8, raw, "unknown")) { return Os.Unknown; }
        if (std.mem.eql(u8, raw, "vexos")) { return Os.VexOS; }
        if (std.mem.eql(u8, raw, "visionos")) { return Os.VisionOS; }
        if (std.mem.eql(u8, raw, "vita")) { return Os.Vita; }
        if (std.mem.eql(u8, raw, "vxworks")) { return Os.VxWorks; }
        if (std.mem.eql(u8, raw, "wasi")) { return Os.Wasi; }
        if (std.mem.eql(u8, raw, "watchos")) { return Os.WatchOS; }
        if (std.mem.eql(u8, raw, "windows")) { return Os.Windows; }
        if (std.mem.eql(u8, raw, "xous")) { return Os.Xous; }
        if (std.mem.eql(u8, raw, "zkvm")) { return Os.Zkvm; }
        return PlatformError.InvalidValue;
    }
}
