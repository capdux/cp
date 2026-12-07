// Predefined separator policies (crates.io/thousands/src/policies.rs).

import { ASCII_DECIMAL, ASCII_HEXADECIMAL } from "./digits.cp";

const GROUP_THREE: [1]u8 = [3];
const GROUP_FOUR: [1]u8 = [4];
const GROUP_INDIAN: [2]u8 = [3, 2];

/// A policy for inserting separators into numbers.
///
/// The configurable aspects are:
///   - `separator`: The separator string to insert between digit groups.
///   - `groups`: Group sizes from right to left; the last entry repeats for all remaining digits.
///     For example, `&[3]` groups by threes (`12,345,678`), while `&[3, 2]` produces
///     Indian-style grouping (`1,23,45,678`).
///   - `digits`: Unicode codepoints considered digits (non-digits like `-` or `.` are skipped
///     so `-12345.67` only separates `12345`).
pub struct SeparatorPolicy {
    pub separator: []const u8,
    pub groups: []const u8,
    pub digits: []const u32,
}

/// Policy for placing a comma every three decimal digits.
pub const COMMA_SEPARATOR: SeparatorPolicy = SeparatorPolicy {
    separator: ",",
    groups: &GROUP_THREE,
    digits: &ASCII_DECIMAL,
};

/// Policy for placing a space every three decimal digits.
pub const SPACE_SEPARATOR: SeparatorPolicy = SeparatorPolicy {
    separator: " ",
    groups: &GROUP_THREE,
    digits: &ASCII_DECIMAL,
};

/// Policy for placing a period every three decimal digits.
pub const DOT_SEPARATOR: SeparatorPolicy = SeparatorPolicy {
    separator: ".",
    groups: &GROUP_THREE,
    digits: &ASCII_DECIMAL,
};

/// Policy for placing an underscore every three decimal digits.
pub const UNDERSCORE_SEPARATOR: SeparatorPolicy = SeparatorPolicy {
    separator: "_",
    groups: &GROUP_THREE,
    digits: &ASCII_DECIMAL,
};

/// Policy for placing a space every four hexadecimal digits.
pub const HEX_FOUR: SeparatorPolicy = SeparatorPolicy {
    separator: " ",
    groups: &GROUP_FOUR,
    digits: &ASCII_HEXADECIMAL,
};

/// Policy for Indian numbering system (`1,23,45,678`: 3 digits then pairs of 2).
pub const INDIAN_SEPARATOR: SeparatorPolicy = SeparatorPolicy {
    separator: ",",
    groups: &GROUP_INDIAN,
    digits: &ASCII_DECIMAL,
};

/// Convenience namespace exposing all built-in policies.
pub struct Policies {
    pub static fn comma(): SeparatorPolicy {
        return COMMA_SEPARATOR;
    }

    pub static fn space(): SeparatorPolicy {
        return SPACE_SEPARATOR;
    }

    pub static fn dot(): SeparatorPolicy {
        return DOT_SEPARATOR;
    }

    pub static fn underscore(): SeparatorPolicy {
        return UNDERSCORE_SEPARATOR;
    }

    pub static fn hexFour(): SeparatorPolicy {
        return HEX_FOUR;
    }

    pub static fn indian(): SeparatorPolicy {
        return INDIAN_SEPARATOR;
    }
}
