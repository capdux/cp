// target_pointer_width: Pointer width in bits

const std = @import("std");
import { PlatformError } from "./error.cp";

/// target_pointer_width: Pointer width in bits
pub enum PointerWidth {
    /// `16`
    U16,
    /// `32`
    U32,
    /// `64`
    U64,

    /// String representing this `PointerWidth` matching Rust cfg value.
    pub fn asStr(): []const u8 {
        switch (_) {
            PointerWidth.U16 => return "16",
            PointerWidth.U32 => return "32",
            PointerWidth.U64 => return "64",
        }
    }

    /// Parse a `PointerWidth` from its Rust cfg string.
    pub static fn fromStr(raw: []const u8): PlatformError!PointerWidth {
        if (std.mem.eql(u8, raw, "16")) { return PointerWidth.U16; }
        if (std.mem.eql(u8, raw, "32")) { return PointerWidth.U32; }
        if (std.mem.eql(u8, raw, "64")) { return PointerWidth.U64; }
        return PlatformError.InvalidValue;
    }

    /// Convert `PointerWidth` to its bit width (`16`, `32`, or `64`).
    pub fn toU8(): u8 {
        switch (_) {
            PointerWidth.U16 => return 16,
            PointerWidth.U32 => return 32,
            PointerWidth.U64 => return 64,
        }
    }

    /// Construct a `PointerWidth` from a bit width (`16`, `32`, or `64`).
    pub static fn fromU8(bits: u8): PlatformError!PointerWidth {
        if (bits == 64) { return PointerWidth.U64; }
        if (bits == 32) { return PointerWidth.U32; }
        if (bits == 16) { return PointerWidth.U16; }
        return PlatformError.InvalidValue;
    }
}
