// Auto-ported Rust platform definitions (173 targets).

import { Arch } from "./arch.cp";
import { Endian } from "./endian.cp";
import { Env } from "./env.cp";
import { Os } from "./os.cp";
import { PointerWidth } from "./pointer_width.cp";
import { Tier } from "./tier.cp";
import { Platform } from "./platform.cp";

/// 16-bit MSP430 microcontrollers
pub const MSP430_NONE_ELF: Platform = Platform {
    target_triple: "msp430-none-elf",
    target_arch: Arch.Msp430,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U16,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// --emit=asm generates PTX code that [runs on NVIDIA GPUs](https://github.com/japaric-archived/nvptx#targets)
pub const NVPTX64_NVIDIA_CUDA: Platform = Platform {
    target_triple: "nvptx64-nvidia-cuda",
    target_arch: Arch.Nvptx64,
    target_os: Os.Cuda,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// PowerPC FreeBSD
pub const POWERPC_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "powerpc-unknown-freebsd",
    target_arch: Arch.PowerPc,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC HelenOS
pub const POWERPC_UNKNOWN_HELENOS: Platform = Platform {
    target_triple: "powerpc-unknown-helenos",
    target_arch: Arch.PowerPc,
    target_os: Os.HelenOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC Linux (kernel 3.2+, glibc 2.17)
pub const POWERPC_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "powerpc-unknown-linux-gnu",
    target_arch: Arch.PowerPc,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// PowerPC SPE Linux
pub const POWERPC_UNKNOWN_LINUX_GNUSPE: Platform = Platform {
    target_triple: "powerpc-unknown-linux-gnuspe",
    target_arch: Arch.PowerPc,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC Linux with musl 1.2.5
pub const POWERPC_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "powerpc-unknown-linux-musl",
    target_arch: Arch.PowerPc,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC SPE Linux with musl 1.2.5
pub const POWERPC_UNKNOWN_LINUX_MUSLSPE: Platform = Platform {
    target_triple: "powerpc-unknown-linux-muslspe",
    target_arch: Arch.PowerPc,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// NetBSD 32-bit powerpc systems
pub const POWERPC_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "powerpc-unknown-netbsd",
    target_arch: Arch.PowerPc,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

pub const POWERPC_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "powerpc-unknown-openbsd",
    target_arch: Arch.PowerPc,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

pub const POWERPC_WRS_VXWORKS: Platform = Platform {
    target_triple: "powerpc-wrs-vxworks",
    target_arch: Arch.PowerPc,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

pub const POWERPC_WRS_VXWORKS_SPE: Platform = Platform {
    target_triple: "powerpc-wrs-vxworks-spe",
    target_arch: Arch.PowerPc,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// 64-bit AIX (7.2 and newer)
pub const POWERPC64_IBM_AIX: Platform = Platform {
    target_triple: "powerpc64-ibm-aix",
    target_arch: Arch.PowerPc64,
    target_os: Os.Aix,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC64 (BE) OpenEmbedded/Yocto Linux (GNU)
pub const POWERPC64_OE_LINUX_GNU: Platform = Platform {
    target_triple: "powerpc64-oe-linux-gnu",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC64 (BE) Sony PlayStation 3 (PS3)
pub const POWERPC64_SONY_PS3: Platform = Platform {
    target_triple: "powerpc64-sony-ps3",
    target_arch: Arch.PowerPc64,
    target_os: Os.Ps3,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PPC64 FreeBSD (ELFv2)
pub const POWERPC64_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "powerpc64-unknown-freebsd",
    target_arch: Arch.PowerPc64,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PPC64 Linux (kernel 3.2+, glibc 2.17)
pub const POWERPC64_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "powerpc64-unknown-linux-gnu",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// PPC64 Linux (ELFv2 ABI, kernel 3.2, glibc 2.17)
pub const POWERPC64_UNKNOWN_LINUX_GNUELFV2: Platform = Platform {
    target_triple: "powerpc64-unknown-linux-gnuelfv2",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PPC64 Linux (kernel 4.19+, musl 1.2.5)
pub const POWERPC64_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "powerpc64-unknown-linux-musl",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// OpenBSD/powerpc64
pub const POWERPC64_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "powerpc64-unknown-openbsd",
    target_arch: Arch.PowerPc64,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

pub const POWERPC64_WRS_VXWORKS: Platform = Platform {
    target_triple: "powerpc64-wrs-vxworks",
    target_arch: Arch.PowerPc64,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// PowerPC64 (LE) OpenEmbedded/Yocto Linux (GNU)
pub const POWERPC64LE_OE_LINUX_GNU: Platform = Platform {
    target_triple: "powerpc64le-oe-linux-gnu",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// PPC64LE FreeBSD
pub const POWERPC64LE_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "powerpc64le-unknown-freebsd",
    target_arch: Arch.PowerPc64,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// PPC64LE Linux (kernel 3.10+, glibc 2.17)
pub const POWERPC64LE_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "powerpc64le-unknown-linux-gnu",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// PPC64LE Linux (kernel 4.19+, musl 1.2.5)
pub const POWERPC64LE_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "powerpc64le-unknown-linux-musl",
    target_arch: Arch.PowerPc64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

pub const RISCV32_WRS_VXWORKS: Platform = Platform {
    target_triple: "riscv32-wrs-vxworks",
    target_arch: Arch.Riscv32,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32E ISA)
pub const RISCV32E_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32e-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32EM ISA)
pub const RISCV32EM_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32em-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32EMC ISA)
pub const RISCV32EMC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32emc-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Linux (kernel 5.4, glibc 2.33)
pub const RISCV32GC_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "riscv32gc-unknown-linux-gnu",
    target_arch: Arch.Riscv32,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Linux (kernel 5.4, musl 1.2.5)
pub const RISCV32GC_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "riscv32gc-unknown-linux-musl",
    target_arch: Arch.Riscv32,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32I ISA)
pub const RISCV32I_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32i-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC Zero's zero-knowledge Virtual Machine (RV32IM ISA)
pub const RISCV32IM_RISC0_ZKVM_ELF: Platform = Platform {
    target_triple: "riscv32im-risc0-zkvm-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.Zkvm,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32IM ISA)
pub const RISCV32IM_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32im-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare RISC-V (RV32IMA ISA)
pub const RISCV32IMA_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32ima-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V ESP-IDF
pub const RISCV32IMAC_ESP_ESPIDF: Platform = Platform {
    target_triple: "riscv32imac-esp-espidf",
    target_arch: Arch.Riscv32,
    target_os: Os.Espidf,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32IMAC ISA)
pub const RISCV32IMAC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32imac-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V 32bit with NuttX
pub const RISCV32IMAC_UNKNOWN_NUTTX_ELF: Platform = Platform {
    target_triple: "riscv32imac-unknown-nuttx-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Xous (RV32IMAC ISA)
pub const RISCV32IMAC_UNKNOWN_XOUS_ELF: Platform = Platform {
    target_triple: "riscv32imac-unknown-xous-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.Xous,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V ESP-IDF
pub const RISCV32IMAFC_ESP_ESPIDF: Platform = Platform {
    target_triple: "riscv32imafc-esp-espidf",
    target_arch: Arch.Riscv32,
    target_os: Os.Espidf,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32IMAFC ISA)
pub const RISCV32IMAFC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32imafc-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V 32bit with NuttX
pub const RISCV32IMAFC_UNKNOWN_NUTTX_ELF: Platform = Platform {
    target_triple: "riscv32imafc-unknown-nuttx-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V ESP-IDF
pub const RISCV32IMC_ESP_ESPIDF: Platform = Platform {
    target_triple: "riscv32imc-esp-espidf",
    target_arch: Arch.Riscv32,
    target_os: Os.Espidf,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32IMC ISA)
pub const RISCV32IMC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32imc-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V 32bit with NuttX
pub const RISCV32IMC_UNKNOWN_NUTTX_ELF: Platform = Platform {
    target_triple: "riscv32imc-unknown-nuttx-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV32IMFC ISA, hardware single-float, no atomics)
pub const RISCV32IMFC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv32imfc-unknown-none-elf",
    target_arch: Arch.Riscv32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V 64-bit Android
pub const RISCV64_LINUX_ANDROID: Platform = Platform {
    target_triple: "riscv64-linux-android",
    target_arch: Arch.Riscv64,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V OpenEmbedded/Yocto Linux (GNU)
pub const RISCV64_OE_LINUX_GNU: Platform = Platform {
    target_triple: "riscv64-oe-linux-gnu",
    target_arch: Arch.Riscv64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const RISCV64_WRS_VXWORKS: Platform = Platform {
    target_triple: "riscv64-wrs-vxworks",
    target_arch: Arch.Riscv64,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Linux (kernel 6.8.0+, glibc 2.39)
pub const RISCV64A23_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "riscv64a23-unknown-linux-gnu",
    target_arch: Arch.Riscv64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V FreeBSD
pub const RISCV64GC_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "riscv64gc-unknown-freebsd",
    target_arch: Arch.Riscv64,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Fuchsia
pub const RISCV64GC_UNKNOWN_FUCHSIA: Platform = Platform {
    target_triple: "riscv64gc-unknown-fuchsia",
    target_arch: Arch.Riscv64,
    target_os: Os.Fuchsia,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Hermit
pub const RISCV64GC_UNKNOWN_HERMIT: Platform = Platform {
    target_triple: "riscv64gc-unknown-hermit",
    target_arch: Arch.Riscv64,
    target_os: Os.Hermit,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V Linux (kernel 4.20+, glibc 2.29)
pub const RISCV64GC_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "riscv64gc-unknown-linux-gnu",
    target_arch: Arch.Riscv64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V Linux (kernel 4.20+, musl 1.2.5)
pub const RISCV64GC_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "riscv64gc-unknown-linux-musl",
    target_arch: Arch.Riscv64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V Managarm
pub const RISCV64GC_UNKNOWN_MANAGARM_MLIBC: Platform = Platform {
    target_triple: "riscv64gc-unknown-managarm-mlibc",
    target_arch: Arch.Riscv64,
    target_os: Os.Managarm,
    target_env: Env.Mlibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V NetBSD
pub const RISCV64GC_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "riscv64gc-unknown-netbsd",
    target_arch: Arch.Riscv64,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV64IMAFDC ISA)
pub const RISCV64GC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv64gc-unknown-none-elf",
    target_arch: Arch.Riscv64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V 64bit with NuttX
pub const RISCV64GC_UNKNOWN_NUTTX_ELF: Platform = Platform {
    target_triple: "riscv64gc-unknown-nuttx-elf",
    target_arch: Arch.Riscv64,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// OpenBSD/riscv64
pub const RISCV64GC_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "riscv64gc-unknown-openbsd",
    target_arch: Arch.Riscv64,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// RISC-V 64bit Redox OS
pub const RISCV64GC_UNKNOWN_REDOX: Platform = Platform {
    target_triple: "riscv64gc-unknown-redox",
    target_arch: Arch.Riscv64,
    target_os: Os.Redox,
    target_env: Env.Relibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV64IM ISA)
pub const RISCV64IM_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv64im-unknown-none-elf",
    target_arch: Arch.Riscv64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare RISC-V (RV64IMAC ISA)
pub const RISCV64IMAC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "riscv64imac-unknown-none-elf",
    target_arch: Arch.Riscv64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// RISC-V 64bit with NuttX
pub const RISCV64IMAC_UNKNOWN_NUTTX_ELF: Platform = Platform {
    target_triple: "riscv64imac-unknown-nuttx-elf",
    target_arch: Arch.Riscv64,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// S390x Linux (kernel 3.2+, glibc 2.17)
pub const S390X_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "s390x-unknown-linux-gnu",
    target_arch: Arch.S390X,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// S390x Linux (kernel 3.2, musl 1.2.5)
pub const S390X_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "s390x-unknown-linux-musl",
    target_arch: Arch.S390X,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare S390x (softfloat ABI)
pub const S390X_UNKNOWN_NONE_SOFTFLOAT: Platform = Platform {
    target_triple: "s390x-unknown-none-softfloat",
    target_arch: Arch.S390X,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// 32-bit SPARC Linux
pub const SPARC_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "sparc-unknown-linux-gnu",
    target_arch: Arch.Sparc,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// Bare 32-bit SPARC V7+
pub const SPARC_UNKNOWN_NONE_ELF: Platform = Platform {
    target_triple: "sparc-unknown-none-elf",
    target_arch: Arch.Sparc,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// sparc64 HelenOS
pub const SPARC64_UNKNOWN_HELENOS: Platform = Platform {
    target_triple: "sparc64-unknown-helenos",
    target_arch: Arch.Sparc64,
    target_os: Os.HelenOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// SPARC Linux (kernel 4.4+, glibc 2.23)
pub const SPARC64_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "sparc64-unknown-linux-gnu",
    target_arch: Arch.Sparc64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// NetBSD/sparc64
pub const SPARC64_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "sparc64-unknown-netbsd",
    target_arch: Arch.Sparc64,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// OpenBSD/sparc64
pub const SPARC64_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "sparc64-unknown-openbsd",
    target_arch: Arch.Sparc64,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Three,
};

/// SPARC V9 Solaris 11.4
pub const SPARCV9_SUN_SOLARIS: Platform = Platform {
    target_triple: "sparcv9-sun-solaris",
    target_arch: Arch.Sparc64,
    target_os: Os.Solaris,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Big,
    tier: Tier.Two,
};

/// Thumb-mode Bare Armv4T
pub const THUMBV4T_NONE_EABI: Platform = Platform {
    target_triple: "thumbv4t-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Thumb-mode Bare Armv5TE
pub const THUMBV5TE_NONE_EABI: Platform = Platform {
    target_triple: "thumbv5te-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Thumb-mode Bare Armv6
pub const THUMBV6_NONE_EABI: Platform = Platform {
    target_triple: "thumbv6-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv6-M
pub const THUMBV6M_NONE_EABI: Platform = Platform {
    target_triple: "thumbv6m-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv6M with NuttX
pub const THUMBV6M_NUTTX_EABI: Platform = Platform {
    target_triple: "thumbv6m-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Thumb-mode Bare Armv7-A
pub const THUMBV7A_NONE_EABI: Platform = Platform {
    target_triple: "thumbv7a-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Thumb-mode Bare Armv7-A, hardfloat
pub const THUMBV7A_NONE_EABIHF: Platform = Platform {
    target_triple: "thumbv7a-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv7-A with NuttX
pub const THUMBV7A_NUTTX_EABI: Platform = Platform {
    target_triple: "thumbv7a-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARMv7-A with NuttX, hardfloat
pub const THUMBV7A_NUTTX_EABIHF: Platform = Platform {
    target_triple: "thumbv7a-nuttx-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const THUMBV7A_PC_WINDOWS_MSVC: Platform = Platform {
    target_triple: "thumbv7a-pc-windows-msvc",
    target_arch: Arch.Arm,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const THUMBV7A_UWP_WINDOWS_MSVC: Platform = Platform {
    target_triple: "thumbv7a-uwp-windows-msvc",
    target_arch: Arch.Arm,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Armv7-A Cortex-A9 VEX V5 Brain, VEXos
pub const THUMBV7A_VEX_V5: Platform = Platform {
    target_triple: "thumbv7a-vex-v5",
    target_arch: Arch.Arm,
    target_os: Os.VexOS,
    target_env: Env.V5,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv7E-M
pub const THUMBV7EM_NONE_EABI: Platform = Platform {
    target_triple: "thumbv7em-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare Armv7E-M, hardfloat
pub const THUMBV7EM_NONE_EABIHF: Platform = Platform {
    target_triple: "thumbv7em-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv7EM with NuttX
pub const THUMBV7EM_NUTTX_EABI: Platform = Platform {
    target_triple: "thumbv7em-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARMv7EM with NuttX, hardfloat
pub const THUMBV7EM_NUTTX_EABIHF: Platform = Platform {
    target_triple: "thumbv7em-nuttx-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv7-M
pub const THUMBV7M_NONE_EABI: Platform = Platform {
    target_triple: "thumbv7m-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv7M with NuttX
pub const THUMBV7M_NUTTX_EABI: Platform = Platform {
    target_triple: "thumbv7m-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Thumb2-mode Armv7-A Android with NEON
pub const THUMBV7NEON_LINUX_ANDROIDEABI: Platform = Platform {
    target_triple: "thumbv7neon-linux-androideabi",
    target_arch: Arch.Arm,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Thumb2-mode Armv7-A Linux with NEON (kernel 4.4+, glibc 2.23)
pub const THUMBV7NEON_UNKNOWN_LINUX_GNUEABIHF: Platform = Platform {
    target_triple: "thumbv7neon-unknown-linux-gnueabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Thumb2-mode Armv7-A Linux with NEON, musl 1.2.5
pub const THUMBV7NEON_UNKNOWN_LINUX_MUSLEABIHF: Platform = Platform {
    target_triple: "thumbv7neon-unknown-linux-musleabihf",
    target_arch: Arch.Arm,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Thumb-mode Bare Armv7-R
pub const THUMBV7R_NONE_EABI: Platform = Platform {
    target_triple: "thumbv7r-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Thumb-mode Bare Armv7-R, hardfloat
pub const THUMBV7R_NONE_EABIHF: Platform = Platform {
    target_triple: "thumbv7r-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare Armv8-M Baseline
pub const THUMBV8M_BASE_NONE_EABI: Platform = Platform {
    target_triple: "thumbv8m.base-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv8M Baseline with NuttX
pub const THUMBV8M_BASE_NUTTX_EABI: Platform = Platform {
    target_triple: "thumbv8m.base-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Bare Armv8-M Mainline
pub const THUMBV8M_MAIN_NONE_EABI: Platform = Platform {
    target_triple: "thumbv8m.main-none-eabi",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Bare Armv8-M Mainline, hardfloat
pub const THUMBV8M_MAIN_NONE_EABIHF: Platform = Platform {
    target_triple: "thumbv8m.main-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// ARMv8M Mainline with NuttX
pub const THUMBV8M_MAIN_NUTTX_EABI: Platform = Platform {
    target_triple: "thumbv8m.main-nuttx-eabi",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// ARMv8M Mainline with NuttX, hardfloat
pub const THUMBV8M_MAIN_NUTTX_EABIHF: Platform = Platform {
    target_triple: "thumbv8m.main-nuttx-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.Nuttx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Thumb-mode Bare Armv8-R, hardfloat
pub const THUMBV8R_NONE_EABIHF: Platform = Platform {
    target_triple: "thumbv8r-none-eabihf",
    target_arch: Arch.Arm,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly bare components
pub const WASM32_NONE_COMPONENT: Platform = Platform {
    target_triple: "wasm32-none-component",
    target_arch: Arch.Wasm32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// WebAssembly via Emscripten
pub const WASM32_UNKNOWN_EMSCRIPTEN: Platform = Platform {
    target_triple: "wasm32-unknown-emscripten",
    target_arch: Arch.Wasm32,
    target_os: Os.Emscripten,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly
pub const WASM32_UNKNOWN_UNKNOWN: Platform = Platform {
    target_triple: "wasm32-unknown-unknown",
    target_arch: Arch.Wasm32,
    target_os: Os.Unknown,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly with [WALI](https://github.com/arjunr2/WALI)
pub const WASM32_WALI_LINUX_MUSL: Platform = Platform {
    target_triple: "wasm32-wali-linux-musl",
    target_arch: Arch.Wasm32,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// WebAssembly with WASIp1
pub const WASM32_WASIP1: Platform = Platform {
    target_triple: "wasm32-wasip1",
    target_arch: Arch.Wasm32,
    target_os: Os.Wasi,
    target_env: Env.P1,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly with WASI Preview 1 and threads
pub const WASM32_WASIP1_THREADS: Platform = Platform {
    target_triple: "wasm32-wasip1-threads",
    target_arch: Arch.Wasm32,
    target_os: Os.Wasi,
    target_env: Env.P1,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly with WASIp2
pub const WASM32_WASIP2: Platform = Platform {
    target_triple: "wasm32-wasip2",
    target_arch: Arch.Wasm32,
    target_os: Os.Wasi,
    target_env: Env.P2,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly with WASIp3
pub const WASM32_WASIP3: Platform = Platform {
    target_triple: "wasm32-wasip3",
    target_arch: Arch.Wasm32,
    target_os: Os.Wasi,
    target_env: Env.P3,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// WebAssembly limited to 1.0 features and no imports
pub const WASM32V1_NONE: Platform = Platform {
    target_triple: "wasm32v1-none",
    target_arch: Arch.Wasm32,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

pub const WASM64_UNKNOWN_EMSCRIPTEN: Platform = Platform {
    target_triple: "wasm64-unknown-emscripten",
    target_arch: Arch.Wasm64,
    target_os: Os.Emscripten,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// WebAssembly
pub const WASM64_UNKNOWN_UNKNOWN: Platform = Platform {
    target_triple: "wasm64-unknown-unknown",
    target_arch: Arch.Wasm64,
    target_os: Os.Unknown,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit macOS (10.12+, Sierra+)
pub const X86_64_APPLE_DARWIN: Platform = Platform {
    target_triple: "x86_64-apple-darwin",
    target_arch: Arch.X86_64,
    target_os: Os.MacOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit x86 iOS
pub const X86_64_APPLE_IOS: Platform = Platform {
    target_triple: "x86_64-apple-ios",
    target_arch: Arch.X86_64,
    target_os: Os.iOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Mac Catalyst on x86_64
pub const X86_64_APPLE_IOS_MACABI: Platform = Platform {
    target_triple: "x86_64-apple-ios-macabi",
    target_arch: Arch.X86_64,
    target_os: Os.iOS,
    target_env: Env.Macabi,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// x86 64-bit tvOS
pub const X86_64_APPLE_TVOS: Platform = Platform {
    target_triple: "x86_64-apple-tvos",
    target_arch: Arch.X86_64,
    target_os: Os.TvOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86 64-bit Apple WatchOS simulator
pub const X86_64_APPLE_WATCHOS_SIM: Platform = Platform {
    target_triple: "x86_64-apple-watchos-sim",
    target_arch: Arch.X86_64,
    target_os: Os.WatchOS,
    target_env: Env.Sim,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// [Fortanix ABI](https://edp.fortanix.com/) for 64-bit Intel SGX
pub const X86_64_FORTANIX_UNKNOWN_SGX: Platform = Platform {
    target_triple: "x86_64-fortanix-unknown-sgx",
    target_arch: Arch.X86_64,
    target_os: Os.Unknown,
    target_env: Env.Sgx,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit x86 Android
pub const X86_64_LINUX_ANDROID: Platform = Platform {
    target_triple: "x86_64-linux-android",
    target_arch: Arch.X86_64,
    target_os: Os.Android,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// x86_64 LynxOS-178
pub const X86_64_LYNX_LYNXOS178: Platform = Platform {
    target_triple: "x86_64-lynx-lynxos178",
    target_arch: Arch.X86_64,
    target_os: Os.Lynxos178,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86 64-bit OpenEmbedded/Yocto Linux (GNU)
pub const X86_64_OE_LINUX_GNU: Platform = Platform {
    target_triple: "x86_64-oe-linux-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit x86 Cygwin
pub const X86_64_PC_CYGWIN: Platform = Platform {
    target_triple: "x86_64-pc-cygwin",
    target_arch: Arch.X86_64,
    target_os: Os.Cygwin,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86 64-bit QNX SDP 7.1 with default network stack (io-pkt)
pub const X86_64_PC_NTO_QNX710: Platform = Platform {
    target_triple: "x86_64-pc-nto-qnx710",
    target_arch: Arch.X86_64,
    target_os: Os.Nto,
    target_env: Env.Nto71,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86 64-bit QNX SDP 7.1 with new network stack (io-sock)
pub const X86_64_PC_NTO_QNX710_IOSOCK: Platform = Platform {
    target_triple: "x86_64-pc-nto-qnx710_iosock",
    target_arch: Arch.X86_64,
    target_os: Os.Nto,
    target_env: Env.Nto71Iosock,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86 64-bit QNX SDP 8.0+
pub const X86_64_PC_QNX: Platform = Platform {
    target_triple: "x86_64-pc-qnx",
    target_arch: Arch.X86_64,
    target_os: Os.Qnx,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit x86 Solaris 11.4
pub const X86_64_PC_SOLARIS: Platform = Platform {
    target_triple: "x86_64-pc-solaris",
    target_arch: Arch.X86_64,
    target_os: Os.Solaris,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit MinGW (Windows 10+, Windows Server 2016+)
pub const X86_64_PC_WINDOWS_GNU: Platform = Platform {
    target_triple: "x86_64-pc-windows-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// 64-bit x86 MinGW (Windows 10+), LLVM ABI
pub const X86_64_PC_WINDOWS_GNULLVM: Platform = Platform {
    target_triple: "x86_64-pc-windows-gnullvm",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit MSVC (Windows 10+, Windows Server 2016+)
pub const X86_64_PC_WINDOWS_MSVC: Platform = Platform {
    target_triple: "x86_64-pc-windows-msvc",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// 64-bit Unikraft with musl 1.2.5
pub const X86_64_UNIKRAFT_LINUX_MUSL: Platform = Platform {
    target_triple: "x86_64-unikraft-linux-musl",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit DragonFlyBSD
pub const X86_64_UNKNOWN_DRAGONFLY: Platform = Platform {
    target_triple: "x86_64-unknown-dragonfly",
    target_arch: Arch.X86_64,
    target_os: Os.Dragonfly,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit x86 FreeBSD
pub const X86_64_UNKNOWN_FREEBSD: Platform = Platform {
    target_triple: "x86_64-unknown-freebsd",
    target_arch: Arch.X86_64,
    target_os: Os.FreeBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit x86 Fuchsia
pub const X86_64_UNKNOWN_FUCHSIA: Platform = Platform {
    target_triple: "x86_64-unknown-fuchsia",
    target_arch: Arch.X86_64,
    target_os: Os.Fuchsia,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit Haiku
pub const X86_64_UNKNOWN_HAIKU: Platform = Platform {
    target_triple: "x86_64-unknown-haiku",
    target_arch: Arch.X86_64,
    target_os: Os.Haiku,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86_64 (amd64) HelenOS
pub const X86_64_UNKNOWN_HELENOS: Platform = Platform {
    target_triple: "x86_64-unknown-helenos",
    target_arch: Arch.X86_64,
    target_os: Os.HelenOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86_64 Hermit
pub const X86_64_UNKNOWN_HERMIT: Platform = Platform {
    target_triple: "x86_64-unknown-hermit",
    target_arch: Arch.X86_64,
    target_os: Os.Hermit,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit GNU/Hurd
pub const X86_64_UNKNOWN_HURD_GNU: Platform = Platform {
    target_triple: "x86_64-unknown-hurd-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Hurd,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86_64 (amd64) Hyperlight
pub const X86_64_UNKNOWN_HYPERLIGHT: Platform = Platform {
    target_triple: "x86_64-unknown-hyperlight",
    target_arch: Arch.X86_64,
    target_os: Os.Hyperlight,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// illumos
pub const X86_64_UNKNOWN_ILLUMOS: Platform = Platform {
    target_triple: "x86_64-unknown-illumos",
    target_arch: Arch.X86_64,
    target_os: Os.IllumOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// x86_64 L4Re with uclibc
pub const X86_64_UNKNOWN_L4RE_UCLIBC: Platform = Platform {
    target_triple: "x86_64-unknown-l4re-uclibc",
    target_arch: Arch.X86_64,
    target_os: Os.L4re,
    target_env: Env.UClibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit Linux (kernel 3.2+, glibc 2.17+)
pub const X86_64_UNKNOWN_LINUX_GNU: Platform = Platform {
    target_triple: "x86_64-unknown-linux-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.One,
};

/// 64-bit Linux (kernel 3.2+, glibc 2.17+) with ASAN enabled by default
pub const X86_64_UNKNOWN_LINUX_GNUASAN: Platform = Platform {
    target_triple: "x86_64-unknown-linux-gnuasan",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit Linux (kernel 3.2+, glibc 2.17+) with MSAN enabled by default
pub const X86_64_UNKNOWN_LINUX_GNUMSAN: Platform = Platform {
    target_triple: "x86_64-unknown-linux-gnumsan",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit Linux (kernel 3.2+, glibc 2.17+) with TSAN enabled by default
pub const X86_64_UNKNOWN_LINUX_GNUTSAN: Platform = Platform {
    target_triple: "x86_64-unknown-linux-gnutsan",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit Linux (x32 ABI) (kernel 4.15+, glibc 2.27)
pub const X86_64_UNKNOWN_LINUX_GNUX32: Platform = Platform {
    target_triple: "x86_64-unknown-linux-gnux32",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit Linux with musl 1.2.5
pub const X86_64_UNKNOWN_LINUX_MUSL: Platform = Platform {
    target_triple: "x86_64-unknown-linux-musl",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Musl,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit Linux with no libc
pub const X86_64_UNKNOWN_LINUX_NONE: Platform = Platform {
    target_triple: "x86_64-unknown-linux-none",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86_64 OpenHarmony
pub const X86_64_UNKNOWN_LINUX_OHOS: Platform = Platform {
    target_triple: "x86_64-unknown-linux-ohos",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.OhOS,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// x86_64 Managarm
pub const X86_64_UNKNOWN_MANAGARM_MLIBC: Platform = Platform {
    target_triple: "x86_64-unknown-managarm-mlibc",
    target_arch: Arch.X86_64,
    target_os: Os.Managarm,
    target_env: Env.Mlibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// x86_64 Motor OS
pub const X86_64_UNKNOWN_MOTOR: Platform = Platform {
    target_triple: "x86_64-unknown-motor",
    target_arch: Arch.X86_64,
    target_os: Os.Motor,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// NetBSD/amd64
pub const X86_64_UNKNOWN_NETBSD: Platform = Platform {
    target_triple: "x86_64-unknown-netbsd",
    target_arch: Arch.X86_64,
    target_os: Os.NetBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// Freestanding/bare-metal x86_64, softfloat
pub const X86_64_UNKNOWN_NONE: Platform = Platform {
    target_triple: "x86_64-unknown-none",
    target_arch: Arch.X86_64,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

/// 64-bit OpenBSD
pub const X86_64_UNKNOWN_OPENBSD: Platform = Platform {
    target_triple: "x86_64-unknown-openbsd",
    target_arch: Arch.X86_64,
    target_os: Os.OpenBSD,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Redox OS
pub const X86_64_UNKNOWN_REDOX: Platform = Platform {
    target_triple: "x86_64-unknown-redox",
    target_arch: Arch.X86_64,
    target_os: Os.Redox,
    target_env: Env.Relibc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

pub const X86_64_UNKNOWN_SERENITY: Platform = Platform {
    target_triple: "x86_64-unknown-serenity",
    target_arch: Arch.X86_64,
    target_os: Os.Serenity,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const X86_64_UNKNOWN_TRUSTY: Platform = Platform {
    target_triple: "x86_64-unknown-trusty",
    target_arch: Arch.X86_64,
    target_os: Os.Trusty,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit UEFI
pub const X86_64_UNKNOWN_UEFI: Platform = Platform {
    target_triple: "x86_64-unknown-uefi",
    target_arch: Arch.X86_64,
    target_os: Os.Uefi,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Two,
};

pub const X86_64_UWP_WINDOWS_GNU: Platform = Platform {
    target_triple: "x86_64-uwp-windows-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const X86_64_UWP_WINDOWS_MSVC: Platform = Platform {
    target_triple: "x86_64-uwp-windows-msvc",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit Vega OS (glibc 2.35)
pub const X86_64_VEGA_LINUX_GNU: Platform = Platform {
    target_triple: "x86_64-vega-linux-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Linux,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit Windows 7 support
pub const X86_64_WIN7_WINDOWS_GNU: Platform = Platform {
    target_triple: "x86_64-win7-windows-gnu",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// 64-bit Windows 7 support
pub const X86_64_WIN7_WINDOWS_MSVC: Platform = Platform {
    target_triple: "x86_64-win7-windows-msvc",
    target_arch: Arch.X86_64,
    target_os: Os.Windows,
    target_env: Env.Msvc,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

pub const X86_64_WRS_VXWORKS: Platform = Platform {
    target_triple: "x86_64-wrs-vxworks",
    target_arch: Arch.X86_64,
    target_os: Os.VxWorks,
    target_env: Env.Gnu,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// macOS with late-gen Intel (at least Haswell)
pub const X86_64H_APPLE_DARWIN: Platform = Platform {
    target_triple: "x86_64h-apple-darwin",
    target_arch: Arch.X86_64,
    target_os: Os.MacOS,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U64,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Xtensa ESP32
pub const XTENSA_ESP32_ESPIDF: Platform = Platform {
    target_triple: "xtensa-esp32-espidf",
    target_arch: Arch.Xtensa,
    target_os: Os.Espidf,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Xtensa ESP32
pub const XTENSA_ESP32_NONE_ELF: Platform = Platform {
    target_triple: "xtensa-esp32-none-elf",
    target_arch: Arch.Xtensa,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Xtensa ESP32-S2
pub const XTENSA_ESP32S2_ESPIDF: Platform = Platform {
    target_triple: "xtensa-esp32s2-espidf",
    target_arch: Arch.Xtensa,
    target_os: Os.Espidf,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Xtensa ESP32-S2
pub const XTENSA_ESP32S2_NONE_ELF: Platform = Platform {
    target_triple: "xtensa-esp32s2-none-elf",
    target_arch: Arch.Xtensa,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Xtensa ESP32-S3
pub const XTENSA_ESP32S3_ESPIDF: Platform = Platform {
    target_triple: "xtensa-esp32s3-espidf",
    target_arch: Arch.Xtensa,
    target_os: Os.Espidf,
    target_env: Env.Newlib,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};

/// Xtensa ESP32-S3
pub const XTENSA_ESP32S3_NONE_ELF: Platform = Platform {
    target_triple: "xtensa-esp32s3-none-elf",
    target_arch: Arch.Xtensa,
    target_os: Os.None,
    target_env: Env.None,
    target_pointer_width: PointerWidth.U32,
    target_endian: Endian.Little,
    tier: Tier.Three,
};
