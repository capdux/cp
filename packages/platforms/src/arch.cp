// target_arch: Target CPU architecture

const std = @import("std");
import { PlatformError } from "./error.cp";

/// target_arch: Target CPU architecture
pub enum Arch {
    /// `aarch64`: ARMv8 64-bit architecture
    AArch64,
    /// `amdgpu`
    Amdgpu,
    /// `arm`: 32-bit ARM architecture
    Arm,
    /// `arm64ec`
    Arm64ec,
    /// `avr`
    Avr,
    /// `bpf`
    Bpf,
    /// `csky`
    Csky,
    /// `hexagon`
    Hexagon,
    /// `loongarch32`
    Loongarch32,
    /// `loongarch64`
    Loongarch64,
    /// `m68k`
    M68k,
    /// `mips`: 32-bit MIPS CPU architecture
    Mips,
    /// `mips32r6`
    Mips32r6,
    /// `mips64`: 64-bit MIPS CPU architecture
    Mips64,
    /// `mips64r6`
    Mips64r6,
    /// `msp430`: 16-bit MSP430 microcontrollers
    Msp430,
    /// `nvptx64`: 64-bit NVIDIA PTX
    Nvptx64,
    /// `powerpc`: 32-bit POWERPC platform
    PowerPc,
    /// `powerpc64`: 64-bit POWERPC platform
    PowerPc64,
    /// `riscv32`
    Riscv32,
    /// `riscv64`
    Riscv64,
    /// `s390x`: 64-bit IBM z/Architecture
    S390X,
    /// `sparc`: 32-bit SPARC CPU architecture
    Sparc,
    /// `sparc64`: 64-bit SPARC CPU architecture
    Sparc64,
    /// `wasm32`: Web Assembly (32-bit)
    Wasm32,
    /// `wasm64`
    Wasm64,
    /// `x86`: Generic x86 CPU architecture
    X86,
    /// `x86_64`: 'AMD64' CPU architecture
    X86_64,
    /// `xtensa`
    Xtensa,

    /// String representing this `Arch` matching Rust cfg value.
    pub fn asStr(): []const u8 {
        switch (_) {
            Arch.AArch64 => return "aarch64",
            Arch.Amdgpu => return "amdgpu",
            Arch.Arm => return "arm",
            Arch.Arm64ec => return "arm64ec",
            Arch.Avr => return "avr",
            Arch.Bpf => return "bpf",
            Arch.Csky => return "csky",
            Arch.Hexagon => return "hexagon",
            Arch.Loongarch32 => return "loongarch32",
            Arch.Loongarch64 => return "loongarch64",
            Arch.M68k => return "m68k",
            Arch.Mips => return "mips",
            Arch.Mips32r6 => return "mips32r6",
            Arch.Mips64 => return "mips64",
            Arch.Mips64r6 => return "mips64r6",
            Arch.Msp430 => return "msp430",
            Arch.Nvptx64 => return "nvptx64",
            Arch.PowerPc => return "powerpc",
            Arch.PowerPc64 => return "powerpc64",
            Arch.Riscv32 => return "riscv32",
            Arch.Riscv64 => return "riscv64",
            Arch.S390X => return "s390x",
            Arch.Sparc => return "sparc",
            Arch.Sparc64 => return "sparc64",
            Arch.Wasm32 => return "wasm32",
            Arch.Wasm64 => return "wasm64",
            Arch.X86 => return "x86",
            Arch.X86_64 => return "x86_64",
            Arch.Xtensa => return "xtensa",
        }
    }

    /// Parse a `Arch` from its Rust cfg string.
    pub static fn fromStr(raw: []const u8): PlatformError!Arch {
        if (std.mem.eql(u8, raw, "aarch64")) { return Arch.AArch64; }
        if (std.mem.eql(u8, raw, "amdgpu")) { return Arch.Amdgpu; }
        if (std.mem.eql(u8, raw, "arm")) { return Arch.Arm; }
        if (std.mem.eql(u8, raw, "arm64ec")) { return Arch.Arm64ec; }
        if (std.mem.eql(u8, raw, "avr")) { return Arch.Avr; }
        if (std.mem.eql(u8, raw, "bpf")) { return Arch.Bpf; }
        if (std.mem.eql(u8, raw, "csky")) { return Arch.Csky; }
        if (std.mem.eql(u8, raw, "hexagon")) { return Arch.Hexagon; }
        if (std.mem.eql(u8, raw, "loongarch32")) { return Arch.Loongarch32; }
        if (std.mem.eql(u8, raw, "loongarch64")) { return Arch.Loongarch64; }
        if (std.mem.eql(u8, raw, "m68k")) { return Arch.M68k; }
        if (std.mem.eql(u8, raw, "mips")) { return Arch.Mips; }
        if (std.mem.eql(u8, raw, "mips32r6")) { return Arch.Mips32r6; }
        if (std.mem.eql(u8, raw, "mips64")) { return Arch.Mips64; }
        if (std.mem.eql(u8, raw, "mips64r6")) { return Arch.Mips64r6; }
        if (std.mem.eql(u8, raw, "msp430")) { return Arch.Msp430; }
        if (std.mem.eql(u8, raw, "nvptx64")) { return Arch.Nvptx64; }
        if (std.mem.eql(u8, raw, "powerpc")) { return Arch.PowerPc; }
        if (std.mem.eql(u8, raw, "powerpc64")) { return Arch.PowerPc64; }
        if (std.mem.eql(u8, raw, "riscv32")) { return Arch.Riscv32; }
        if (std.mem.eql(u8, raw, "riscv64")) { return Arch.Riscv64; }
        if (std.mem.eql(u8, raw, "s390x")) { return Arch.S390X; }
        if (std.mem.eql(u8, raw, "sparc")) { return Arch.Sparc; }
        if (std.mem.eql(u8, raw, "sparc64")) { return Arch.Sparc64; }
        if (std.mem.eql(u8, raw, "wasm32")) { return Arch.Wasm32; }
        if (std.mem.eql(u8, raw, "wasm64")) { return Arch.Wasm64; }
        if (std.mem.eql(u8, raw, "x86")) { return Arch.X86; }
        if (std.mem.eql(u8, raw, "x86_64")) { return Arch.X86_64; }
        if (std.mem.eql(u8, raw, "xtensa")) { return Arch.Xtensa; }
        return PlatformError.InvalidValue;
    }
}
