// Auto-ported Rust platform definitions (173 targets).

import { Arch } from "./arch.cp";
import { Endian } from "./endian.cp";
import { Env } from "./env.cp";
import { Os } from "./os.cp";
import { PointerWidth } from "./pointer_width.cp";
import { Tier } from "./tier.cp";
import { Platform } from "./platform.cp";

/// ARM64 macOS (11.0+, Big Sur+)
pub const AARCH64_APPLE_DARWIN: Platform = Platform {
    target_triple: "aarch64-apple-darwin",
    target_arch: Arch.AArch64,
    target_os: Os.MacOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// ARM64 iOS
pub const AARCH64_APPLE_IOS: Platform = Platform {
    target_triple: "aarch64-apple-ios",
    target_arch: Arch.AArch64,
    target_os: Os.iOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Mac Catalyst on ARM64
pub const AARCH64_APPLE_IOS_MACABI: Platform = Platform {
    target_triple: "aarch64-apple-ios-macabi",
    target_arch: Arch.AArch64,
    target_os: Os.iOS,
    target_env: Env.Macabi,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Apple iOS Simulator on ARM64
pub const AARCH64_APPLE_IOS_SIM: Platform = Platform {
    target_triple: "aarch64-apple-ios-sim",
    target_arch: Arch.AArch64,
    target_os: Os.iOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 tvOS
pub const AARCH64_APPLE_TVOS: Platform = Platform {
    target_triple: "aarch64-apple-tvos",
    target_arch: Arch.AArch64,
    target_os: Os.TvOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 tvOS Simulator
pub const AARCH64_APPLE_TVOS_SIM: Platform = Platform {
    target_triple: "aarch64-apple-tvos-sim",
    target_arch: Arch.AArch64,
    target_os: Os.TvOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Apple visionOS
pub const AARCH64_APPLE_VISIONOS: Platform = Platform {
    target_triple: "aarch64-apple-visionos",
    target_arch: Arch.AArch64,
    target_os: Os.VisionOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Apple visionOS Simulator
pub const AARCH64_APPLE_VISIONOS_SIM: Platform = Platform {
    target_triple: "aarch64-apple-visionos-sim",
    target_arch: Arch.AArch64,
    target_os: Os.VisionOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Apple WatchOS
pub const AARCH64_APPLE_WATCHOS: Platform = Platform {
    target_triple: "aarch64-apple-watchos",
    target_arch: Arch.AArch64,
    target_os: Os.WatchOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Apple WatchOS Simulator
pub const AARCH64_APPLE_WATCHOS_SIM: Platform = Platform {
    target_triple: "aarch64-apple-watchos-sim",
    target_arch: Arch.AArch64,
    target_os: Os.WatchOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 SOLID with TOPPERS/ASP3
pub const AARCH64_KMC_SOLID_ASP3: Platform = Platform {
    target_triple: "aarch64-kmc-solid_asp3",
    target_arch: Arch.AArch64,
    target_os: Os.SolidAsp3,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Android
pub const AARCH64_LINUX_ANDROID: Platform = Platform {
    target_triple: "aarch64-linux-android",
    target_arch: Arch.AArch64,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Nintendo Switch, Horizon
pub const AARCH64_NINTENDO_SWITCH_FREESTANDING: Platform = Platform {
    target_triple: "aarch64-nintendo-switch-freestanding",
    target_arch: Arch.AArch64,
    target_os: Os.Horizon,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 OpenEmbedded/Yocto Linux (GNU)
pub const AARCH64_OE_LINUX_GNU: Platform = Platform {
    target_triple: "aarch64-oe-linux-gnu",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 MinGW (Windows 10+), LLVM ABI
pub const AARCH64_PC_WINDOWS_GNULLVM: Platform = Platform {
    target_triple: "aarch64-pc-windows-gnullvm",
    target_arch: Arch.AArch64,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Windows MSVC
pub const AARCH64_PC_WINDOWS_MSVC: Platform = Platform {
    target_triple: "aarch64-pc-windows-msvc",
    target_arch: Arch.AArch64,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// ARM64 FreeBSD
pub const AARCH64_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "aarch64-unknown-freebsd",
    target_arch: Arch.AArch64,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 Fuchsia
pub const AARCH64_UNKNOWN_FUCHSIA: Platform = Platform {
    target_triple: "aarch64-unknown-fuchsia",
    target_arch: Arch.AArch64,
    target_os: Os.Fuchsia,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 HelenOS
pub const AARCH64_UNKNOWN_HELENOS: Platform = Platform {
    target_triple: "aarch64-unknown-helenos",
    target_arch: Arch.AArch64,
    target_os: Os.HelenOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Hermit
pub const AARCH64_UNKNOWN_HERMIT: Platform = Platform {
    target_triple: "aarch64-unknown-hermit",
    target_arch: Arch.AArch64,
    target_os: Os.Hermit,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Hyperlight
pub const AARCH64_UNKNOWN_HYPERLIGHT: Platform = Platform {
    target_triple: "aarch64-unknown-hyperlight",
    target_arch: Arch.AArch64,
    target_os: Os.Hyperlight,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 illumos
pub const AARCH64_UNKNOWN_ILLUMOS: Platform = Platform {
    target_triple: "aarch64-unknown-illumos",
    target_arch: Arch.AArch64,
    target_os: Os.IllumOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 L4Re with uclibc
pub const AARCH64_UNKNOWN_L4RE_UCLIBC: Platform = Platform {
    target_triple: "aarch64-unknown-l4re-uclibc",
    target_arch: Arch.AArch64,
    target_os: Os.L4re,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Linux (kernel 4.1+, glibc 2.17+)
pub const AARCH64_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "aarch64-unknown-linux-gnu",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// ARM64 Linux (ILP32 ABI)
pub const AARCH64_UNKNOWN_LINUX_GNU_ILP32: Platform = Platform {
    target_triple: "aarch64-unknown-linux-gnu_ilp32",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Linux with musl 1.2.5
pub const AARCH64_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "aarch64-unknown-linux-musl",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 OpenHarmony
pub const AARCH64_UNKNOWN_LINUX_OHOS: Platform = Platform {
    target_triple: "aarch64-unknown-linux-ohos",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.OhOS,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 PAC ELF ABI
pub const AARCH64_UNKNOWN_LINUX_PAUTHTEST: Platform = Platform {
    target_triple: "aarch64-unknown-linux-pauthtest",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Managarm
pub const AARCH64_UNKNOWN_MANAGARM_MLIBC: Platform = Platform {
    target_triple: "aarch64-unknown-managarm-mlibc",
    target_arch: Arch.AArch64,
    target_os: Os.Managarm,
    target_env: Env.Mlibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 NetBSD
pub const AARCH64_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "aarch64-unknown-netbsd",
    target_arch: Arch.AArch64,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare ARM64, hardfloat
pub const AARCH64_UNKNOWN_NONE: Platform = Platform {
    target_triple: "aarch64-unknown-none",
    target_arch: Arch.AArch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare ARM64, softfloat
pub const AARCH64_UNKNOWN_NONE_SOFTFLOAT: Platform = Platform {
    target_triple: "aarch64-unknown-none-softfloat",
    target_arch: Arch.AArch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARM64 QNX SDP 7.0
pub const AARCH64_UNKNOWN_NTO_QNX700: Platform = Platform {
    target_triple: "aarch64-unknown-nto-qnx700",
    target_arch: Arch.AArch64,
    target_os: Os.Nto,
    target_env: Env.Nto70,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 QNX SDP 7.1 with default network stack (io-pkt)
pub const AARCH64_UNKNOWN_NTO_QNX710: Platform = Platform {
    target_triple: "aarch64-unknown-nto-qnx710",
    target_arch: Arch.AArch64,
    target_os: Os.Nto,
    target_env: Env.Nto71,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 QNX SDP 7.1 with new network stack (io-sock)
pub const AARCH64_UNKNOWN_NTO_QNX710_IOSOCK: Platform = Platform {
    target_triple: "aarch64-unknown-nto-qnx710_iosock",
    target_arch: Arch.AArch64,
    target_os: Os.Nto,
    target_env: Env.Nto71Iosock,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 with NuttX
pub const AARCH64_UNKNOWN_NUTTX: Platform = Platform {
    target_triple: "aarch64-unknown-nuttx",
    target_arch: Arch.AArch64,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 OpenBSD
pub const AARCH64_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "aarch64-unknown-openbsd",
    target_arch: Arch.AArch64,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 QNX SDP 8.0+
pub const AARCH64_UNKNOWN_QNX: Platform = Platform {
    target_triple: "aarch64-unknown-qnx",
    target_arch: Arch.AArch64,
    target_os: Os.Qnx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 QTEE
pub const AARCH64_UNKNOWN_QTEE: Platform = Platform {
    target_triple: "aarch64-unknown-qtee",
    target_arch: Arch.AArch64,
    target_os: Os.Qtee,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Redox OS
pub const AARCH64_UNKNOWN_REDOX: Platform = Platform {
    target_triple: "aarch64-unknown-redox",
    target_arch: Arch.AArch64,
    target_os: Os.Redox,
    target_env: Env.Relibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const AARCH64_UNKNOWN_SERENITY: Platform = Platform {
    target_triple: "aarch64-unknown-serenity",
    target_arch: Arch.AArch64,
    target_os: Os.Serenity,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 TEEOS
pub const AARCH64_UNKNOWN_TEEOS: Platform = Platform {
    target_triple: "aarch64-unknown-teeos",
    target_arch: Arch.AArch64,
    target_os: Os.TeeOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const AARCH64_UNKNOWN_TRUSTY: Platform = Platform {
    target_triple: "aarch64-unknown-trusty",
    target_arch: Arch.AArch64,
    target_os: Os.Trusty,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 UEFI
pub const AARCH64_UNKNOWN_UEFI: Platform = Platform {
    target_triple: "aarch64-unknown-uefi",
    target_arch: Arch.AArch64,
    target_os: Os.Uefi,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

pub const AARCH64_UWP_WINDOWS_MSVC: Platform = Platform {
    target_triple: "aarch64-uwp-windows-msvc",
    target_arch: Arch.AArch64,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Vega OS (glibc 2.35)
pub const AARCH64_VEGA_LINUX_GNU: Platform = Platform {
    target_triple: "aarch64-vega-linux-gnu",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 VxWorks OS
pub const AARCH64_WRS_VXWORKS: Platform = Platform {
    target_triple: "aarch64-wrs-vxworks",
    target_arch: Arch.AArch64,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64 Hermit (big-endian)
pub const AARCH64_BE_UNKNOWN_HERMIT: Platform = Platform {
    target_triple: "aarch64_be-unknown-hermit",
    target_arch: Arch.AArch64,
    target_os: Os.Hermit,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// ARM64 Linux (big-endian)
pub const AARCH64_BE_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "aarch64_be-unknown-linux-gnu",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// ARM64 Linux (big-endian, ILP32 ABI)
pub const AARCH64_BE_UNKNOWN_LINUX_GNU_ILP32: Platform = Platform {
    target_triple: "aarch64_be-unknown-linux-gnu_ilp32",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// ARM64 Linux (big-endian) with musl-libc 1.2.5
pub const AARCH64_BE_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "aarch64_be-unknown-linux-musl",
    target_arch: Arch.AArch64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// ARM64 NetBSD (big-endian)
pub const AARCH64_BE_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "aarch64_be-unknown-netbsd",
    target_arch: Arch.AArch64,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare big-endian ARM64, softfloat
pub const AARCH64_BE_UNKNOWN_NONE_SOFTFLOAT: Platform = Platform {
    target_triple: "aarch64_be-unknown-none-softfloat",
    target_arch: Arch.AArch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare Armv8-R in AArch64 mode, hardfloat
pub const AARCH64V8R_UNKNOWN_NONE: Platform = Platform {
    target_triple: "aarch64v8r-unknown-none",
    target_arch: Arch.AArch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv8-R in AArch64 mode, softfloat
pub const AARCH64V8R_UNKNOWN_NONE_SOFTFLOAT: Platform = Platform {
    target_triple: "aarch64v8r-unknown-none-softfloat",
    target_arch: Arch.AArch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// `-Ctarget-cpu=gfx...` to specify [the AMD GPU](https://llvm.org/docs/AMDGPUUsage.html#processors) to compile for
pub const AMDGCN_AMD_AMDHSA: Platform = Platform {
    target_triple: "amdgcn-amd-amdhsa",
    target_arch: Arch.Amdgpu,
    target_os: Os.Amdhsa,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv6 Android
pub const ARM_LINUX_ANDROIDEABI: Platform = Platform {
    target_triple: "arm-linux-androideabi",
    target_arch: Arch.Arm,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv6 Linux (kernel 3.2+, glibc 2.17)
pub const ARM_UNKNOWN_LINUX_GNUEABI: Platform = Platform {
    target_triple: "arm-unknown-linux-gnueabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv6 Linux, hardfloat (kernel 3.2+, glibc 2.17)
pub const ARM_UNKNOWN_LINUX_GNUEABIHF: Platform = Platform {
    target_triple: "arm-unknown-linux-gnueabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv6 Linux with musl 1.2.5
pub const ARM_UNKNOWN_LINUX_MUSLEABI: Platform = Platform {
    target_triple: "arm-unknown-linux-musleabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv6 Linux with musl 1.2.5, hardfloat
pub const ARM_UNKNOWN_LINUX_MUSLEABIHF: Platform = Platform {
    target_triple: "arm-unknown-linux-musleabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Arm Apple WatchOS 64-bit with 32-bit pointers
pub const ARM64_32_APPLE_WATCHOS: Platform = Platform {
    target_triple: "arm64_32-apple-watchos",
    target_arch: Arch.AArch64,
    target_os: Os.WatchOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64e Apple Darwin
pub const ARM64E_APPLE_DARWIN: Platform = Platform {
    target_triple: "arm64e-apple-darwin",
    target_arch: Arch.AArch64,
    target_os: Os.MacOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64e Apple iOS
pub const ARM64E_APPLE_IOS: Platform = Platform {
    target_triple: "arm64e-apple-ios",
    target_arch: Arch.AArch64,
    target_os: Os.iOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64e Apple tvOS
pub const ARM64E_APPLE_TVOS: Platform = Platform {
    target_triple: "arm64e-apple-tvos",
    target_arch: Arch.AArch64,
    target_os: Os.TvOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM64EC MinGW (Windows 11+)
pub const ARM64EC_PC_WINDOWS_GNULLVM: Platform = Platform {
    target_triple: "arm64ec-pc-windows-gnullvm",
    target_arch: Arch.Arm64ec,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Arm64EC Windows MSVC
pub const ARM64EC_PC_WINDOWS_MSVC: Platform = Platform {
    target_triple: "arm64ec-pc-windows-msvc",
    target_arch: Arch.Arm64ec,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Arm BE8 the default Arm big-endian architecture since [Armv6](https://developer.arm.com/documentation/101754/0616/armlink-Reference/armlink-Command-line-Options/--be8?lang=en).
pub const ARMEB_UNKNOWN_LINUX_GNUEABI: Platform = Platform {
    target_triple: "armeb-unknown-linux-gnueabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare Armv7-R, Big Endian
pub const ARMEBV7R_NONE_EABI: Platform = Platform {
    target_triple: "armebv7r-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare Armv7-R, Big Endian, hardfloat
pub const ARMEBV7R_NONE_EABIHF: Platform = Platform {
    target_triple: "armebv7r-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare Armv4T
pub const ARMV4T_NONE_EABI: Platform = Platform {
    target_triple: "armv4t-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv4T Linux
pub const ARMV4T_UNKNOWN_LINUX_GNUEABI: Platform = Platform {
    target_triple: "armv4t-unknown-linux-gnueabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv5TE
pub const ARMV5TE_NONE_EABI: Platform = Platform {
    target_triple: "armv5te-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv5TE Linux (kernel 4.4+, glibc 2.23)
pub const ARMV5TE_UNKNOWN_LINUX_GNUEABI: Platform = Platform {
    target_triple: "armv5te-unknown-linux-gnueabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv5TE Linux with musl 1.2.5
pub const ARMV5TE_UNKNOWN_LINUX_MUSLEABI: Platform = Platform {
    target_triple: "armv5te-unknown-linux-musleabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv5TE Linux with uClibc
pub const ARMV5TE_UNKNOWN_LINUX_UCLIBCEABI: Platform = Platform {
    target_triple: "armv5te-unknown-linux-uclibceabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv6
pub const ARMV6_NONE_EABI: Platform = Platform {
    target_triple: "armv6-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv6, hardfloat
pub const ARMV6_NONE_EABIHF: Platform = Platform {
    target_triple: "armv6-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv6 FreeBSD
pub const ARMV6_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "armv6-unknown-freebsd",
    target_arch: Arch.Arm,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv6 NetBSD w/hard-float
pub const ARMV6_UNKNOWN_NETBSD_EABIHF: Platform = Platform {
    target_triple: "armv6-unknown-netbsd-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv6k Nintendo 3DS, Horizon (Requires devkitARM toolchain)
pub const ARMV6K_NINTENDO_3DS: Platform = Platform {
    target_triple: "armv6k-nintendo-3ds",
    target_arch: Arch.Arm,
    target_os: Os.Horizon,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Android
pub const ARMV7_LINUX_ANDROIDEABI: Platform = Platform {
    target_triple: "armv7-linux-androideabi",
    target_arch: Arch.Arm,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv7 OpenEmbedded/Yocto Linux (GNU)
pub const ARMV7_OE_LINUX_GNUEABIHF: Platform = Platform {
    target_triple: "armv7-oe-linux-gnueabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RTEMS OS for ARM BSPs
pub const ARMV7_RTEMS_EABIHF: Platform = Platform {
    target_triple: "armv7-rtems-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.Rtems,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Cortex-A9 Sony PlayStation Vita (requires VITASDK toolchain)
pub const ARMV7_SONY_VITA_NEWLIBEABIHF: Platform = Platform {
    target_triple: "armv7-sony-vita-newlibeabihf",
    target_arch: Arch.Arm,
    target_os: Os.Vita,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A FreeBSD
pub const ARMV7_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "armv7-unknown-freebsd",
    target_arch: Arch.Arm,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Linux (kernel 4.15+, glibc 2.27)
pub const ARMV7_UNKNOWN_LINUX_GNUEABI: Platform = Platform {
    target_triple: "armv7-unknown-linux-gnueabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv7-A Linux, hardfloat (kernel 3.2+, glibc 2.17)
pub const ARMV7_UNKNOWN_LINUX_GNUEABIHF: Platform = Platform {
    target_triple: "armv7-unknown-linux-gnueabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv7-A Linux with musl 1.2.5
pub const ARMV7_UNKNOWN_LINUX_MUSLEABI: Platform = Platform {
    target_triple: "armv7-unknown-linux-musleabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv7-A Linux with musl 1.2.5, hardfloat
pub const ARMV7_UNKNOWN_LINUX_MUSLEABIHF: Platform = Platform {
    target_triple: "armv7-unknown-linux-musleabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv7-A OpenHarmony
pub const ARMV7_UNKNOWN_LINUX_OHOS: Platform = Platform {
    target_triple: "armv7-unknown-linux-ohos",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.OhOS,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv7-A Linux with uClibc, softfloat
pub const ARMV7_UNKNOWN_LINUX_UCLIBCEABI: Platform = Platform {
    target_triple: "armv7-unknown-linux-uclibceabi",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Linux with uClibc, hardfloat
pub const ARMV7_UNKNOWN_LINUX_UCLIBCEABIHF: Platform = Platform {
    target_triple: "armv7-unknown-linux-uclibceabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A NetBSD w/hard-float
pub const ARMV7_UNKNOWN_NETBSD_EABIHF: Platform = Platform {
    target_triple: "armv7-unknown-netbsd-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const ARMV7_UNKNOWN_TRUSTY: Platform = Platform {
    target_triple: "armv7-unknown-trusty",
    target_arch: Arch.Arm,
    target_os: Os.Trusty,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Vega OS, hardfloat, Cortex-A7 with NEON (glibc 2.35)
pub const ARMV7_VEGA_LINUX_GNUEABIHF: Platform = Platform {
    target_triple: "armv7-vega-linux-gnueabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A for VxWorks
pub const ARMV7_WRS_VXWORKS_EABIHF: Platform = Platform {
    target_triple: "armv7-wrs-vxworks-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM SOLID with TOPPERS/ASP3
pub const ARMV7A_KMC_SOLID_ASP3_EABI: Platform = Platform {
    target_triple: "armv7a-kmc-solid_asp3-eabi",
    target_arch: Arch.Arm,
    target_os: Os.SolidAsp3,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARM SOLID with TOPPERS/ASP3, hardfloat
pub const ARMV7A_KMC_SOLID_ASP3_EABIHF: Platform = Platform {
    target_triple: "armv7a-kmc-solid_asp3-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.SolidAsp3,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv7-A
pub const ARMV7A_NONE_EABI: Platform = Platform {
    target_triple: "armv7a-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare Armv7-A, hardfloat
pub const ARMV7A_NONE_EABIHF: Platform = Platform {
    target_triple: "armv7a-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv7-A with NuttX
pub const ARMV7A_NUTTX_EABI: Platform = Platform {
    target_triple: "armv7a-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARMv7-A with NuttX, hardfloat
pub const ARMV7A_NUTTX_EABIHF: Platform = Platform {
    target_triple: "armv7a-nuttx-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Apple WatchOS
pub const ARMV7K_APPLE_WATCHOS: Platform = Platform {
    target_triple: "armv7k-apple-watchos",
    target_arch: Arch.Arm,
    target_os: Os.WatchOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv7-R
pub const ARMV7R_NONE_EABI: Platform = Platform {
    target_triple: "armv7r-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare Armv7-R, hardfloat
pub const ARMV7R_NONE_EABIHF: Platform = Platform {
    target_triple: "armv7r-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Armv7-A Apple-A6 Apple iOS
pub const ARMV7S_APPLE_IOS: Platform = Platform {
    target_triple: "armv7s-apple-ios",
    target_arch: Arch.Arm,
    target_os: Os.iOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv8-R, hardfloat
pub const ARMV8R_NONE_EABIHF: Platform = Platform {
    target_triple: "armv8r-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// AVR; requires `-Zbuild-std=core` and `-Ctarget-cpu=...`
pub const AVR_NONE: Platform = Platform {
    target_triple: "avr-none",
    target_arch: Arch.Avr,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U16,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// BPF (big endian)
pub const BPFEB_UNKNOWN_NONE: Platform = Platform {
    target_triple: "bpfeb-unknown-none",
    target_arch: Arch.Bpf,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// BPF (little endian)
pub const BPFEL_UNKNOWN_NONE: Platform = Platform {
    target_triple: "bpfel-unknown-none",
    target_arch: Arch.Bpf,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// C-SKY abiv2 Linux (little endian)
pub const CSKY_UNKNOWN_LINUX_GNUABIV2: Platform = Platform {
    target_triple: "csky-unknown-linux-gnuabiv2",
    target_arch: Arch.Csky,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// C-SKY abiv2 Linux, hardfloat (little endian)
pub const CSKY_UNKNOWN_LINUX_GNUABIV2HF: Platform = Platform {
    target_triple: "csky-unknown-linux-gnuabiv2hf",
    target_arch: Arch.Csky,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Hexagon Linux with musl 1.2.5
pub const HEXAGON_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "hexagon-unknown-linux-musl",
    target_arch: Arch.Hexagon,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Hexagon (v60+, HVX)
pub const HEXAGON_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "hexagon-unknown-none-elf",
    target_arch: Arch.Hexagon,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Hexagon QuRT
pub const HEXAGON_UNKNOWN_QURT: Platform = Platform {
    target_triple: "hexagon-unknown-qurt",
    target_arch: Arch.Hexagon,
    target_os: Os.Qurt,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit x86 iOS (Penryn)
pub const I386_APPLE_IOS: Platform = Platform {
    target_triple: "i386-apple-ios",
    target_arch: Arch.X86,
    target_os: Os.iOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit Linux (kernel 3.2+, glibc 2.17, original Pentium)
pub const I586_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "i586-unknown-linux-gnu",
    target_arch: Arch.X86,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 32-bit Linux (musl 1.2.5, original Pentium)
pub const I586_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "i586-unknown-linux-musl",
    target_arch: Arch.X86,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 32-bit x86 (original Pentium)
pub const I586_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "i586-unknown-netbsd",
    target_arch: Arch.X86,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit x86 Redox OS (PentiumPro)
pub const I586_UNKNOWN_REDOX: Platform = Platform {
    target_triple: "i586-unknown-redox",
    target_arch: Arch.X86,
    target_os: Os.Redox,
    target_env: Env.Relibc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit macOS (10.12+, Sierra+, Penryn)
pub const I686_APPLE_DARWIN: Platform = Platform {
    target_triple: "i686-apple-darwin",
    target_arch: Arch.X86,
    target_os: Os.MacOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit x86 Android ([Pentium 4 plus various extensions](https://developer.android.com/ndk/guides/abis.html#x86))
pub const I686_LINUX_ANDROID: Platform = Platform {
    target_triple: "i686-linux-android",
    target_arch: Arch.X86,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 32-bit x86 OpenEmbedded/Yocto Linux (GNU)
pub const I686_OE_LINUX_GNU: Platform = Platform {
    target_triple: "i686-oe-linux-gnu",
    target_arch: Arch.X86,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit x86 QNX SDP 7.0 (Pentium 4)
pub const I686_PC_NTO_QNX700: Platform = Platform {
    target_triple: "i686-pc-nto-qnx700",
    target_arch: Arch.X86,
    target_os: Os.Nto,
    target_env: Env.Nto70,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit MinGW (Windows 10+, Windows Server 2016+, Pentium 4)
pub const I686_PC_WINDOWS_GNU: Platform = Platform {
    target_triple: "i686-pc-windows-gnu",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 32-bit x86 MinGW (Windows 10+, Pentium 4), LLVM ABI
pub const I686_PC_WINDOWS_GNULLVM: Platform = Platform {
    target_triple: "i686-pc-windows-gnullvm",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 32-bit MSVC (Windows 10+, Windows Server 2016+, Pentium 4)
pub const I686_PC_WINDOWS_MSVC: Platform = Platform {
    target_triple: "i686-pc-windows-msvc",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// 32-bit x86 FreeBSD (Pentium 4)
pub const I686_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "i686-unknown-freebsd",
    target_arch: Arch.X86,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 32-bit Haiku (Pentium 4)
pub const I686_UNKNOWN_HAIKU: Platform = Platform {
    target_triple: "i686-unknown-haiku",
    target_arch: Arch.X86,
    target_os: Os.Haiku,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// HelenOS IA-32 (see docs for pending issues)
pub const I686_UNKNOWN_HELENOS: Platform = Platform {
    target_triple: "i686-unknown-helenos",
    target_arch: Arch.X86,
    target_os: Os.HelenOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit GNU/Hurd (Pentium 4)
pub const I686_UNKNOWN_HURD_GNU: Platform = Platform {
    target_triple: "i686-unknown-hurd-gnu",
    target_arch: Arch.X86,
    target_os: Os.Hurd,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit Linux (kernel 3.2+, glibc 2.17+, Pentium 4)
pub const I686_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "i686-unknown-linux-gnu",
    target_arch: Arch.X86,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// 32-bit Linux with musl 1.2.5 (Pentium 4)
pub const I686_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "i686-unknown-linux-musl",
    target_arch: Arch.X86,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// NetBSD/i386 (Pentium 4)
pub const I686_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "i686-unknown-netbsd",
    target_arch: Arch.X86,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit Freestanding/bare-metal, softfloat \[^x86_32-floats-return-ABI\]
pub const I686_UNKNOWN_NONE: Platform = Platform {
    target_triple: "i686-unknown-none",
    target_arch: Arch.X86,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit OpenBSD (Pentium 4)
pub const I686_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "i686-unknown-openbsd",
    target_arch: Arch.X86,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit UEFI (Pentium 4, softfloat)
pub const I686_UNKNOWN_UEFI: Platform = Platform {
    target_triple: "i686-unknown-uefi",
    target_arch: Arch.X86,
    target_os: Os.Uefi,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

pub const I686_UWP_WINDOWS_GNU: Platform = Platform {
    target_triple: "i686-uwp-windows-gnu",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const I686_UWP_WINDOWS_MSVC: Platform = Platform {
    target_triple: "i686-uwp-windows-msvc",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit Windows 7 support
pub const I686_WIN7_WINDOWS_GNU: Platform = Platform {
    target_triple: "i686-win7-windows-gnu",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit Windows 7 support
pub const I686_WIN7_WINDOWS_MSVC: Platform = Platform {
    target_triple: "i686-win7-windows-msvc",
    target_arch: Arch.X86,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const I686_WRS_VXWORKS: Platform = Platform {
    target_triple: "i686-wrs-vxworks",
    target_arch: Arch.X86,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// LoongArch32 Bare-metal (ILP32D ABI)
pub const LOONGARCH32_UNKNOWN_NONE: Platform = Platform {
    target_triple: "loongarch32-unknown-none",
    target_arch: Arch.Loongarch32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// LoongArch32 Bare-metal (ILP32S ABI)
pub const LOONGARCH32_UNKNOWN_NONE_SOFTFLOAT: Platform = Platform {
    target_triple: "loongarch32-unknown-none-softfloat",
    target_arch: Arch.Loongarch32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// LoongArch64 Linux, LP64D ABI (kernel 5.19+, glibc 2.36), LSX required
pub const LOONGARCH64_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "loongarch64-unknown-linux-gnu",
    target_arch: Arch.Loongarch64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// LoongArch64 Linux, LP64D ABI (kernel 5.19+, musl 1.2.5), LSX required
pub const LOONGARCH64_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "loongarch64-unknown-linux-musl",
    target_arch: Arch.Loongarch64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// LoongArch64 OpenHarmony
pub const LOONGARCH64_UNKNOWN_LINUX_OHOS: Platform = Platform {
    target_triple: "loongarch64-unknown-linux-ohos",
    target_arch: Arch.Loongarch64,
    target_os: Os.Linux,
    target_env: Env.OhOS,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// LoongArch64 Bare-metal (LP64D ABI)
pub const LOONGARCH64_UNKNOWN_NONE: Platform = Platform {
    target_triple: "loongarch64-unknown-none",
    target_arch: Arch.Loongarch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// LoongArch64 Bare-metal (LP64S ABI)
pub const LOONGARCH64_UNKNOWN_NONE_SOFTFLOAT: Platform = Platform {
    target_triple: "loongarch64-unknown-none-softfloat",
    target_arch: Arch.Loongarch64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Motorola 680x0 Linux
pub const M68K_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "m68k-unknown-linux-gnu",
    target_arch: Arch.M68k,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Motorola 680x0
pub const M68K_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "m68k-unknown-none-elf",
    target_arch: Arch.M68k,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare MIPS32r2 (BE) softfloat
pub const MIPS_MTI_NONE_ELF: Platform = Platform {
    target_triple: "mips-mti-none-elf",
    target_arch: Arch.Mips,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS Linux (kernel 4.4, glibc 2.23)
pub const MIPS_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "mips-unknown-linux-gnu",
    target_arch: Arch.Mips,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS Linux with musl 1.2.5
pub const MIPS_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "mips-unknown-linux-musl",
    target_arch: Arch.Mips,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS Linux with uClibc
pub const MIPS_UNKNOWN_LINUX_UCLIBC: Platform = Platform {
    target_triple: "mips-unknown-linux-uclibc",
    target_arch: Arch.Mips,
    target_os: Os.Linux,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS64 for OpenWrt Linux musl 1.2.5
pub const MIPS64_OPENWRT_LINUX_MUSL: Platform = Platform {
    target_triple: "mips64-openwrt-linux-musl",
    target_arch: Arch.Mips64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS64 Linux, N64 ABI (kernel 4.4, glibc 2.23)
pub const MIPS64_UNKNOWN_LINUX_GNUABI64: Platform = Platform {
    target_triple: "mips64-unknown-linux-gnuabi64",
    target_arch: Arch.Mips64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS64 Linux, N64 ABI, musl 1.2.5
pub const MIPS64_UNKNOWN_LINUX_MUSLABI64: Platform = Platform {
    target_triple: "mips64-unknown-linux-muslabi64",
    target_arch: Arch.Mips64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// MIPS64 (little endian) Linux, N64 ABI (kernel 4.4, glibc 2.23)
pub const MIPS64EL_UNKNOWN_LINUX_GNUABI64: Platform = Platform {
    target_triple: "mips64el-unknown-linux-gnuabi64",
    target_arch: Arch.Mips64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// MIPS64 (little endian) Linux, N64 ABI, musl 1.2.5
pub const MIPS64EL_UNKNOWN_LINUX_MUSLABI64: Platform = Platform {
    target_triple: "mips64el-unknown-linux-muslabi64",
    target_arch: Arch.Mips64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare MIPS32r2 (LE) softfloat
pub const MIPSEL_MTI_NONE_ELF: Platform = Platform {
    target_triple: "mipsel-mti-none-elf",
    target_arch: Arch.Mips,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// MIPS (LE) Sony PlayStation Portable (PSP)
pub const MIPSEL_SONY_PSP: Platform = Platform {
    target_triple: "mipsel-sony-psp",
    target_arch: Arch.Mips,
    target_os: Os.Psp,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// MIPS (LE) Sony PlayStation 1 (PSX)
pub const MIPSEL_SONY_PSX: Platform = Platform {
    target_triple: "mipsel-sony-psx",
    target_arch: Arch.Mips,
    target_os: Os.Psx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// MIPS (little endian) Linux (kernel 4.4, glibc 2.23)
pub const MIPSEL_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "mipsel-unknown-linux-gnu",
    target_arch: Arch.Mips,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// MIPS (little endian) Linux with musl 1.2.5
pub const MIPSEL_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "mipsel-unknown-linux-musl",
    target_arch: Arch.Mips,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// MIPS (LE) Linux with uClibc
pub const MIPSEL_UNKNOWN_LINUX_UCLIBC: Platform = Platform {
    target_triple: "mipsel-unknown-linux-uclibc",
    target_arch: Arch.Mips,
    target_os: Os.Linux,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit MIPS (LE), requires mips32 cpu support
pub const MIPSEL_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "mipsel-unknown-netbsd",
    target_arch: Arch.Mips,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare MIPS (LE) softfloat
pub const MIPSEL_UNKNOWN_NONE: Platform = Platform {
    target_triple: "mipsel-unknown-none",
    target_arch: Arch.Mips,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 32-bit MIPS Release 6 Big Endian
pub const MIPSISA32R6_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "mipsisa32r6-unknown-linux-gnu",
    target_arch: Arch.Mips32r6,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// 32-bit MIPS Release 6 Little Endian
pub const MIPSISA32R6EL_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "mipsisa32r6el-unknown-linux-gnu",
    target_arch: Arch.Mips32r6,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit MIPS Release 6 Big Endian
pub const MIPSISA64R6_UNKNOWN_LINUX_GNUABI64: Platform = Platform {
    target_triple: "mipsisa64r6-unknown-linux-gnuabi64",
    target_arch: Arch.Mips64r6,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// 64-bit MIPS Release 6 Little Endian
pub const MIPSISA64R6EL_UNKNOWN_LINUX_GNUABI64: Platform = Platform {
    target_triple: "mipsisa64r6el-unknown-linux-gnuabi64",
    target_arch: Arch.Mips64r6,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};
