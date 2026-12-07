// Core `Platform` descriptor struct.

const std = @import("std");
import { Arch } from "./arch.cp";
import { Endian } from "./endian.cp";
import { Env } from "./env.cp";
import { Os } from "./os.cp";
import { PointerWidth } from "./pointer_width.cp";
import { Tier } from "./tier.cp";

/// Rust platform supported by mainline rustc.
pub struct Platform {
    /// Target triple string uniquely identifying the platform (e.g. `x86_64-unknown-linux-gnu`).
    pub target_triple: []const u8,
    /// Target architecture (`cfg(target_arch)`).
    pub target_arch: Arch,
    /// Target operating system (`cfg(target_os)`).
    pub target_os: Os,
    /// Target environment (`cfg(target_env)`).
    pub target_env: Env,
    /// Target pointer width in bits (`cfg(target_pointer_width)`).
    pub target_pointer_width: PointerWidth,
    /// Target endianness (`cfg(target_endian)`).
    pub target_endian: Endian,
    /// Support tier (`Tier.One`, `Tier.Two`, or `Tier.Three`).
    pub tier: Tier,

    /// Returns `true` if two `Platform` values represent the same target.
    pub fn eql(other: Platform): bool {
        return std.mem.eql(u8, _.target_triple, other.target_triple)
            && _.target_arch == other.target_arch
            && _.target_os == other.target_os
            && _.target_env == other.target_env
            && _.target_pointer_width == other.target_pointer_width
            && _.target_endian == other.target_endian
            && _.tier == other.tier;
    }
}
