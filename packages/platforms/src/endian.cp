// target_endian: Endianness of the target

const std = @import("std");
import { PlatformError } from "./error.cp";

/// target_endian: Endianness of the target
pub enum Endian {
    /// `big`
    Big,
    /// `little`
    Little,

    /// String representing this `Endian` matching Rust cfg value.
    pub fn asStr(): []const u8 {
        switch (_) {
            Endian.Big => return "big",
            Endian.Little => return "little",
        }
    }

    /// Parse a `Endian` from its Rust cfg string.
    pub static fn fromStr(raw: []const u8): PlatformError!Endian {
        if (std.mem.eql(u8, raw, "big")) { return Endian.Big; }
        if (std.mem.eql(u8, raw, "little")) { return Endian.Little; }
        return PlatformError.InvalidValue;
    }
}
