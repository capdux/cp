// Error types for ASCII printable validation (crates.io/ascii_utils/src/errors.rs).

const std = @import("std");

/// Error returned when a string contains an ASCII control character or a non-US-ASCII scalar.
pub enum AsciiError {
    ControlChar(usize),
    NonAscii(u32),

    pub fn description(): []const u8 {
        return switch (_) {
            .ControlChar => "contain ASCII control character",
            .NonAscii => "contain non US-ASCII character",
        };
    }

    pub fn eql(other: AsciiError): bool {
        return switch (_) {
            .ControlChar => |p| switch (other) {
                .ControlChar => |q| p == q,
                .NonAscii => false,
            },
            .NonAscii => |c| switch (other) {
                .ControlChar => false,
                .NonAscii => |d| c == d,
            },
        };
    }

    /// Formats the error message using the provided allocator.
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .ControlChar => |pos| try std.fmt.allocPrint(alloc, "{s} at position {d}", .{ _.description(), pos }),
            .NonAscii => |cp| try std.fmt.allocPrint(alloc, "{s} (U+{X:0>4})", .{ _.description(), cp }),
        };
    }
}
