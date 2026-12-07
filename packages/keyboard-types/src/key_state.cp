// keyboard-types/src/key_state.cp — Key press / release state enum.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/key_state.rs.

const std = @import("std");

/// Describes the state a key is in (`Down` or `Up`).
pub enum KeyState: u8 {
    /// Key is pressed down.
    Down = 0,
    /// Key is released.
    Up = 1,

    pub static fn default(): KeyState {
        return KeyState.Down;
    }

    /// Return `true` if the key is pressed (`KeyState.Down`).
    pub fn isDown(): bool {
        return _ == KeyState.Down;
    }

    /// Return `true` if the key is released (`KeyState.Up`).
    pub fn isUp(): bool {
        return _ == KeyState.Up;
    }

    /// Return W3C DOM event type name (`"keydown"` or `"keyup"`).
    pub fn domEventName(): []const u8 {
        return switch (_) {
            .Down => "keydown",
            .Up => "keyup",
        };
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            .Down => "Down",
            .Up => "Up",
        };
    }

    pub static fn fromStr(s: []const u8): KeyState? {
        if (std.ascii.eqlIgnoreCase(s, "down") || std.ascii.eqlIgnoreCase(s, "keydown")) return KeyState.Down;
        if (std.ascii.eqlIgnoreCase(s, "up") || std.ascii.eqlIgnoreCase(s, "keyup")) return KeyState.Up;
        return null;
    }
}
