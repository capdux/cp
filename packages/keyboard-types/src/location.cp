// keyboard-types/src/location.cp — W3C UI Events KeyboardEvent.location enum.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/location.rs.

const std = @import("std");

/// The location attribute contains an indication of the logical location of the key on the device.
pub enum Location: u32 {
    /// Standard key location (`DOM_KEY_LOCATION_STANDARD = 0x00`).
    Standard = 0x00,
    /// Left-hand variant of a duplicated key (`DOM_KEY_LOCATION_LEFT = 0x01`).
    Left = 0x01,
    /// Right-hand variant of a duplicated key (`DOM_KEY_LOCATION_RIGHT = 0x02`).
    Right = 0x02,
    /// Key located on the numeric keypad (`DOM_KEY_LOCATION_NUMPAD = 0x03`).
    Numpad = 0x03,

    pub static fn default(): Location {
        return Location.Standard;
    }

    pub static fn fromU32(raw: u32): Location? {
        return switch (raw) {
            0 => Location.Standard,
            1 => Location.Left,
            2 => Location.Right,
            3 => Location.Numpad,
            else => null,
        };
    }

    pub fn toU32(): u32 {
        return @intFromEnum(_);
    }

    pub fn isStandard(): bool { return _ == Location.Standard; }
    pub fn isLeft(): bool { return _ == Location.Left; }
    pub fn isRight(): bool { return _ == Location.Right; }
    pub fn isNumpad(): bool { return _ == Location.Numpad; }

    pub fn toStr(): []const u8 {
        return switch (_) {
            .Standard => "Standard",
            .Left => "Left",
            .Right => "Right",
            .Numpad => "Numpad",
        };
    }

    pub static fn fromStr(s: []const u8): Location? {
        if (std.ascii.eqlIgnoreCase(s, "standard")) return Location.Standard;
        if (std.ascii.eqlIgnoreCase(s, "left")) return Location.Left;
        if (std.ascii.eqlIgnoreCase(s, "right")) return Location.Right;
        if (std.ascii.eqlIgnoreCase(s, "numpad")) return Location.Numpad;
        return null;
    }
}
