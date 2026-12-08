// Source: crates.io/cpubits@0.1.1 (https://github.com/RustCrypto/utils, MIT OR Apache-2.0) | Upstream LOC: 398 -> CP LOC: 422 (106.0%)
// Compile-time and runtime optimal CPU word-size detection (16, 32, or 64 bits) with
// architecture heuristics (ARMv7 and wasm32 promotion to 64-bit) and cfg-if style selection.

const builtin = @import("builtin");
const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";

/// Supported CPU word sizes matching Rust's `target_pointer_width` and `cpubits` overrides.
pub enum CpuBits: u32 {
    bits16 = 16,
    bits32 = 32,
    bits64 = 64,

    /// Convert to raw bit count (`16`, `32`, or `64`).
    pub fn asU32(): u32 {
        return @intFromEnum(_);
    }

    /// Return the word size in bytes (`2`, `4`, or `8`).
    pub fn asBytes(): usize {
        return @as(usize, @intFromEnum(_)) / 8;
    }

    /// Return the canonical string representation (`"16"`, `"32"`, or `"64"`).
    pub fn asStr(): []const u8 {
        return switch (_) {
            .bits16 => "16",
            .bits32 => "32",
            .bits64 => "64",
        };
    }

    /// Parse a bit-width specification string (e.g. `"16"`, `"32"`, `"64"`).
    pub static fn fromStr(s: []const u8): CpuBits? {
        const trimmed = trim(s);
        if (std.mem.eql(u8, trimmed, "16")) return CpuBits.bits16;
        if (std.mem.eql(u8, trimmed, "32")) return CpuBits.bits32;
        if (std.mem.eql(u8, trimmed, "64")) return CpuBits.bits64;
        return null;
    }

    /// Parse a numeric bit-width value (`16`, `32`, or `64`).
    pub static fn fromU32(bits: u32): CpuBits? {
        return switch (bits) {
            16 => CpuBits.bits16,
            32 => CpuBits.bits32,
            64 => CpuBits.bits64,
            else => null,
        };
    }

    /// Returns true if this word size is 16-bit.
    pub fn is16(): bool {
        return _ == CpuBits.bits16;
    }

    /// Returns true if this word size is 32-bit.
    pub fn is32(): bool {
        return _ == CpuBits.bits32;
    }

    /// Returns true if this word size is 64-bit.
    pub fn is64(): bool {
        return _ == CpuBits.bits64;
    }

    /// Group 16-bit and 32-bit targets into 32-bit while preserving 64-bit.
    /// Mirrors `cpubits! { 16 | 32 => { ... } 64 => { ... } }`.
    pub fn clampMin32(): CpuBits {
        return switch (_) {
            .bits16, .bits32 => CpuBits.bits32,
            .bits64 => CpuBits.bits64,
        };
    }

    /// Group 32-bit and 64-bit targets into 32-bit while preserving 16-bit.
    /// Mirrors `cpubits! { 16 => { ... } 32 | 64 => { ... } }`.
    pub fn clampMax32(): CpuBits {
        return switch (_) {
            .bits16 => CpuBits.bits16,
            .bits32, .bits64 => CpuBits.bits32,
        };
    }
}

/// Architecture classification relevant to `cpubits` heuristic promotion rules.
pub enum TargetArch {
    x86,
    x86_64,
    arm,
    aarch64,
    wasm32,
    wasm64,
    riscv32,
    riscv64,
    mips,
    mips64,
    powerpc,
    powerpc64,
    avr,
    msp430,
    other,

    /// Parse an architecture identifier string (case-insensitive).
    pub static fn fromStr(raw: []const u8): TargetArch {
        const s = trim(raw);
        if (eqIgnoreCase(s, "x86") or eqIgnoreCase(s, "i686") or eqIgnoreCase(s, "i386")) return TargetArch.x86;
        if (eqIgnoreCase(s, "x86_64") or eqIgnoreCase(s, "amd64")) return TargetArch.x86_64;
        if (eqIgnoreCase(s, "arm") or eqIgnoreCase(s, "armv7") or eqIgnoreCase(s, "armeb")) return TargetArch.arm;
        if (eqIgnoreCase(s, "aarch64") or eqIgnoreCase(s, "arm64")) return TargetArch.aarch64;
        if (eqIgnoreCase(s, "wasm32")) return TargetArch.wasm32;
        if (eqIgnoreCase(s, "wasm64")) return TargetArch.wasm64;
        if (eqIgnoreCase(s, "riscv32")) return TargetArch.riscv32;
        if (eqIgnoreCase(s, "riscv64")) return TargetArch.riscv64;
        if (eqIgnoreCase(s, "mips") or eqIgnoreCase(s, "mipsel")) return TargetArch.mips;
        if (eqIgnoreCase(s, "mips64") or eqIgnoreCase(s, "mips64el")) return TargetArch.mips64;
        if (eqIgnoreCase(s, "powerpc") or eqIgnoreCase(s, "ppc")) return TargetArch.powerpc;
        if (eqIgnoreCase(s, "powerpc64") or eqIgnoreCase(s, "ppc64")) return TargetArch.powerpc64;
        if (eqIgnoreCase(s, "avr")) return TargetArch.avr;
        if (eqIgnoreCase(s, "msp430")) return TargetArch.msp430;
        return TargetArch.other;
    }

    /// Return the canonical Rust-style `target_arch` name.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .x86 => "x86",
            .x86_64 => "x86_64",
            .arm => "arm",
            .aarch64 => "aarch64",
            .wasm32 => "wasm32",
            .wasm64 => "wasm64",
            .riscv32 => "riscv32",
            .riscv64 => "riscv64",
            .mips => "mips",
            .mips64 => "mips64",
            .powerpc => "powerpc",
            .powerpc64 => "powerpc64",
            .avr => "avr",
            .msp430 => "msp430",
            .other => "other",
        };
    }

    /// Return the host/compile-time target architecture.
    pub static fn current(): TargetArch {
        return switch (builtin.cpu.arch) {
            .x86 => TargetArch.x86,
            .x86_64 => TargetArch.x86_64,
            .arm, .armeb, .thumb, .thumbeb => TargetArch.arm,
            .aarch64, .aarch64_be => TargetArch.aarch64,
            .wasm32 => TargetArch.wasm32,
            .wasm64 => TargetArch.wasm64,
            .riscv32 => TargetArch.riscv32,
            .riscv64 => TargetArch.riscv64,
            .mips, .mipsel => TargetArch.mips,
            .mips64, .mips64el => TargetArch.mips64,
            .powerpc => TargetArch.powerpc,
            .powerpc64, .powerpc64le => TargetArch.powerpc64,
            .avr => TargetArch.avr,
            .msp430 => TargetArch.msp430,
            else => TargetArch.other,
        };
    }
}

/// Errors returned when evaluating an unsupported target pointer width or override.
pub const CpuBitsError = error {
    UnsupportedPointerWidth,
    InvalidOverride,
};

/// Explicit compile-time or runtime override corresponding to `--cfg cpubits="16|32|64"`.
pub struct TargetOverride {
    pub bits: CpuBits?,

    /// No override configured (use heuristic detection).
    pub static fn none(): TargetOverride {
        return TargetOverride { bits: null };
    }

    /// Force a specific word size override.
    pub static fn force(bits: CpuBits): TargetOverride {
        return TargetOverride { bits: bits };
    }

    /// Parse an override string such as `"16"`, `"32"`, `"64"`, or `"cpubits=64"`.
    pub static fn parse(spec: []const u8): CpuBitsError!TargetOverride {
        const trimmed = trim(spec);
        if (trimmed.len == 0) {
            return TargetOverride.none();
        }
        let val = trimmed;
        if (std.mem.startsWith(u8, trimmed, "cpubits=")) {
            val = trim(trimmed[8..]);
        }
        // Strip optional surrounding quotes (e.g. `cpubits="64"`).
        if (val.len >= 2 and val[0] == '"' and val[val.len - 1] == '"') {
            val = val[1..(val.len - 1)];
        }
        if (parsed := CpuBits.fromStr(val)) {
            return TargetOverride.force(parsed);
        }
        return CpuBitsError.InvalidOverride;
    }
}

/// Descriptor of a compilation target used to evaluate `cpubits` detection heuristics.
pub struct TargetProfile {
    pub pointer_width: u32,
    pub arch: TargetArch,
    pub has_arm_v7: bool,
    pub override_cfg: TargetOverride,

    /// Construct a target profile from explicit parameters.
    pub static fn init(pointer_width: u32, arch: TargetArch, has_arm_v7: bool): TargetProfile {
        return TargetProfile {
            pointer_width: pointer_width,
            arch: arch,
            has_arm_v7: has_arm_v7,
            override_cfg: TargetOverride.none(),
        };
    }

    /// Return a copy of this profile with an explicit `cpubits` override applied.
    pub fn withOverride(bits: CpuBits): TargetProfile {
        return TargetProfile {
            pointer_width: _.pointer_width,
            arch: _.arch,
            has_arm_v7: _.has_arm_v7,
            override_cfg: TargetOverride.force(bits),
        };
    }

    /// Build the target profile for the current compilation target.
    pub static fn current(): TargetProfile {
        return TargetProfile {
            pointer_width: @bitSizeOf(usize),
            arch: TargetArch.current(),
            has_arm_v7: comptimeHasArmV7(),
            override_cfg: TargetOverride.none(),
        };
    }

    /// Check whether this target triggers the `enable_64_bit` heuristic promotion rule:
    /// - `armv7`: `all(target_arch = "arm", target_feature = "v7")`
    /// - `wasm32`: `target_arch = "wasm32"`
    pub fn enables64BitPromotion(): bool {
        if (_.arch == TargetArch.wasm32) return true;
        if (_.arch == TargetArch.arm and _.has_arm_v7) return true;
        return false;
    }

    /// Evaluate the `cpubits` selection rules in exact upstream priority order:
    /// 1. Explicit `cpubits = "16" | "32" | "64"` override
    /// 2. `target_pointer_width = "16"` -> 16-bit
    /// 3. `target_pointer_width = "32"` and NOT `enable_64_bit` -> 32-bit
    /// 4. `target_pointer_width = "64"` or `enable_64_bit` -> 64-bit
    /// 5. Otherwise `UnsupportedPointerWidth`
    pub fn detect(): CpuBitsError!CpuBits {
        if (forced := _.override_cfg.bits) {
            return forced;
        }
        if (_.pointer_width == 16) {
            return CpuBits.bits16;
        }
        const promoted = _.enables64BitPromotion();
        if (_.pointer_width == 32 and !promoted) {
            return CpuBits.bits32;
        }
        if (_.pointer_width == 64 or promoted) {
            return CpuBits.bits64;
        }
        return CpuBitsError.UnsupportedPointerWidth;
    }
}

/// Compile-time check for ARMv7 feature on 32-bit ARM targets.
fn comptimeHasArmV7(): bool {
    if (builtin.cpu.arch == .arm or builtin.cpu.arch == .armeb or builtin.cpu.arch == .thumb or builtin.cpu.arch == .thumbeb) {
        return std.Target.arm.featureSetHas(builtin.cpu.features, .v7a) or
            std.Target.arm.featureSetHas(builtin.cpu.features, .v7r) or
            std.Target.arm.featureSetHas(builtin.cpu.features, .v7m);
    }
    return false;
}

/// Compile-time check for whether the current target promotes 32-bit to 64-bit.
pub fn comptimeEnable64Bit(): bool {
    if (builtin.cpu.arch == .wasm32) return true;
    return comptimeHasArmV7();
}

/// Compute the optimal `CpuBits` for the current compilation target at comptime.
pub fn detectCurrentBits(): CpuBits {
    const ptr_bits: u32 = @bitSizeOf(usize);
    if (ptr_bits == 16) return CpuBits.bits16;
    const promoted = comptimeEnable64Bit();
    if (ptr_bits == 32 and !promoted) return CpuBits.bits32;
    if (ptr_bits == 64 or promoted) return CpuBits.bits64;
    @compileError("unsupported target pointer width");
}

/// Constant representing the detection result from `cpubits` on the current target (`16`, `32`, or `64`).
pub const CPUBITS: u32 = detectCurrentBits().asU32();

/// Enum constant representing the detected `CpuBits` on the current target.
pub const CURRENT_CPU_BITS: CpuBits = detectCurrentBits();

/// Optimal unsigned integer word type for the current target (`u16`, `u32`, or `u64`).
pub const Word = switch (CPUBITS) {
    16 => u16,
    32 => u32,
    64 => u64,
    else => @compileError("unsupported target pointer width"),
};

/// Optimal signed integer word type for the current target (`i16`, `i32`, or `i64`).
pub const SignedWord = switch (CPUBITS) {
    16 => i16,
    32 => i32,
    64 => i64,
    else => @compileError("unsupported target pointer width"),
};

/// Double-width unsigned integer type for widening multiplication (`u32`, `u64`, or `u128`).
pub const DoubleWord = switch (CPUBITS) {
    16 => u32,
    32 => u64,
    64 => u128,
    else => @compileError("unsupported target pointer width"),
};

/// Size of `Word` in bytes on the current target (`2`, `4`, or `8`).
pub const WORD_BYTES: usize = @sizeOf(Word);

/// Size of `Word` in bits on the current target (`16`, `32`, or `64`).
pub const WORD_BITS: u32 = @bitSizeOf(Word);

/// Returns true if the current target selected 16-bit word size.
pub fn is16Bit(): bool {
    return CPUBITS == 16;
}

/// Returns true if the current target selected 32-bit word size.
pub fn is32Bit(): bool {
    return CPUBITS == 32;
}

/// Returns true if the current target selected 64-bit word size.
pub fn is64Bit(): bool {
    return CPUBITS == 64;
}

/// Select a value based on a `CpuBits` enum across all three word sizes.
/// Mirrors `cpubits! { 16 => { a } 32 => { b } 64 => { c } }`.
pub fn select3(comptime T: type, bits: CpuBits, v16: T, v32: T, v64: T): T {
    return switch (bits) {
        .bits16 => v16,
        .bits32 => v32,
        .bits64 => v64,
    };
}

/// Select a value on the current compilation target across all three word sizes.
pub fn selectCurrent(comptime T: type, v16: T, v32: T, v64: T): T {
    return select3(T, CURRENT_CPU_BITS, v16, v32, v64);
}

/// Select between `16 | 32` and `64` bit variants for a given `CpuBits`.
/// Mirrors `cpubits! { 16 | 32 => { v32 } 64 => { v64 } }`.
pub fn select16Or32Vs64(comptime T: type, bits: CpuBits, v16_or_32: T, v64: T): T {
    return switch (bits) {
        .bits16, .bits32 => v16_or_32,
        .bits64 => v64,
    };
}

/// Select between `16` and `32 | 64` bit variants for a given `CpuBits`.
/// Mirrors `cpubits! { 16 => { v16 } 32 | 64 => { v32_or_64 } }`.
pub fn select16Vs32Or64(comptime T: type, bits: CpuBits, v16: T, v32_or_64: T): T {
    return switch (bits) {
        .bits16 => v16,
        .bits32, .bits64 => v32_or_64,
    };
}

/// Select only when the target matches `target_bits`, otherwise return `null`.
/// Mirrors single-arm `cpubits! { 64 => { ... } }`.
pub fn selectOnly(comptime T: type, bits: CpuBits, target_bits: CpuBits, value: T): T? {
    if (bits == target_bits) {
        return value;
    }
    return null;
}

/// A single predicate-value branch for `cfgIfSelect`, mirroring the vendored `cfg_if!` macro.
pub fn CfgBranch(comptime T: type): type {
    return struct {
        pub predicate: bool,
        pub value: T,
    };
}

/// Evaluate an ordered slice of `CfgBranch(T)` in first-match-wins `if / else if / else` order.
/// Mirrors the vendored `cfg_if!` macro semantics where each subsequent branch implicitly
/// negates all preceding predicates.
pub fn cfgIfSelect(comptime T: type, branches: []const CfgBranch(T), fallback: T): T {
    for (i of 0..branches.len) {
        if (branches[i].predicate) {
            return branches[i].value;
        }
    }
    return fallback;
}

/// Evaluate `cpubits` selection directly from a `TargetProfile` using `cfgIfSelect` semantics.
pub fn selectForProfile(comptime T: type, profile: TargetProfile, v16: T, v32: T, v64: T): CpuBitsError!T {
    const bits = try profile.detect();
    return select3(T, bits, v16, v32, v64);
}
