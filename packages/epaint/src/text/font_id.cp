// packages/epaint/src/text/font_id.cp — FontFamily and FontId (epaint::text::font_id)
const std = @import("std");
import { canonicalF32Bits } from "../../../emath/src/index.cp";

/// Font style family: Proportional, Monospace, or a user-chosen name.
pub enum FontFamily {
    /// Proportional font where characters have varying widths.
    Proportional,
    /// Fixed-width font where every character has the same advance width.
    Monospace,
    /// User-chosen font family name.
    Name([]const u8),

    pub static fn default(): FontFamily {
        return .Proportional;
    }

    pub static fn named(fam_name: []const u8): FontFamily {
        return FontFamily{ Name: fam_name };
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            .Proportional => return "Proportional",
            .Monospace => return "Monospace",
            .Name n => return n,
        }
    }

    pub fn eq(other: FontFamily): bool {
        switch (_) {
            .Proportional => {
                switch (other) {
                    .Proportional => return true,
                    else => return false,
                }
            },
            .Monospace => {
                switch (other) {
                    .Monospace => return true,
                    else => return false,
                }
            },
            .Name a => {
                switch (other) {
                    .Name b => return std.mem.eql(u8, a, b),
                    else => return false,
                }
            },
        }
    }

    pub fn hash(): u64 {
        switch (_) {
            .Proportional => return 1,
            .Monospace => return 2,
            .Name n => {
                let h: u64 = 14695981039346656037;
                for (b of n) {
                    h ^= u64(b);
                    h *%= 1099511628211;
                }
                return h ^ 0xFF;
            },
        }
    }
}

/// How to select a sized font: point height + font family.
pub struct FontId {
    /// Height in logical points.
    size: f32 = 14.0,
    /// What font family to use.
    family: FontFamily = .Proportional,

    pub static fn default(): FontId {
        return FontId{
            size: 14.0,
            family: .Proportional,
        };
    }

    pub static fn new(size: f32, family: FontFamily): FontId {
        return FontId{
            size: size,
            family: family,
        };
    }

    pub static fn proportional(size: f32): FontId {
        return FontId.new(size, .Proportional);
    }

    pub static fn monospace(size: f32): FontId {
        return FontId.new(size, .Monospace);
    }

    pub fn eq(other: FontId): bool {
        return _.size == other.size && _.family.eq(other.family);
    }

    pub fn hash(): u64 {
        const s_bits: u64 = u64(canonicalF32Bits(_.size));
        return (s_bits *% 0x9E3779B97F4A7C15) ^ _.family.hash();
    }
}
