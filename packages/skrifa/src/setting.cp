// Representation of variation axis and OpenType feature settings.
//
// Ported from `skrifa::setting` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Tag } from "../../font-types/src/index.cp";

// ============================================================================
// Setting<T>
// ============================================================================

/// Setting defined by a selector tag and an associated value.
///
/// Used to represent variation axis settings (`Setting(f32)` / `VariationSetting`)
/// as well as OpenType feature settings (`Setting(u16)` / `FeatureSetting`).
pub fn Setting(comptime T: type): type {
    return struct {
        const Self = @This();

        /// Tag that specifies the target setting (e.g. `wght`, `wdth`, `liga`).
        selector: Tag,
        /// The desired value for the setting.
        value: T,

        /// Creates a new setting from a `Tag` and value.
        pub static fn new(selector: Tag, value: T): Self {
            return Self {
                .selector = selector,
                .value = value,
            };
        }

        /// Creates a new setting from a 4-byte ASCII tag and value.
        pub static fn fromBytes(tagBytes: [4]u8, value: T): Self {
            return Self {
                .selector = Tag.new(tagBytes),
                .value = value,
            };
        }

        /// Creates a new setting from a string tag slice (up to 4 bytes, space-padded).
        pub static fn fromStr(tagStr: []const u8, value: T): Self {
            let bytes: [4]u8 = .{ ' ', ' ', ' ', ' ' };
            const n = @min(tagStr.len, 4);
            let i: usize = 0;
            while (i < n) : (i += 1) {
                bytes[i] = tagStr[i];
            }
            return Self {
                .selector = Tag.new(bytes),
                .value = value,
            };
        }

        /// Returns true if both selector and value match.
        pub fn eql(other: Self): bool {
            return _.selector.eql(other.selector) and _.value == other.value;
        }
    };
}

// ============================================================================
// Concrete Setting Aliases
// ============================================================================

/// Type for specifying a variation axis setting in user space (e.g. `wght = 700.0`).
pub const VariationSetting = Setting(f32);

/// Type for specifying an OpenType layout feature setting (e.g. `liga = 1`).
pub const FeatureSetting = Setting(u16);

/// Helper to create a `VariationSetting` from a 4-byte tag literal and float value.
pub fn variationSetting(tagBytes: [4]u8, value: f32): VariationSetting {
    return VariationSetting.fromBytes(tagBytes, value);
}

/// Helper to create a `FeatureSetting` from a 4-byte tag literal and u16 value.
pub fn featureSetting(tagBytes: [4]u8, value: u16): FeatureSetting {
    return FeatureSetting.fromBytes(tagBytes, value);
}
