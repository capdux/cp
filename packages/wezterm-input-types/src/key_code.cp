// Logical KeyCode representation, parsing, formatting, PhysKeyCode mapping, and normalization.
// Mirrors crates.io/wezterm-input-types KeyCode and layout helper functions.
const std = @import("std");
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { PhysKeyCode } from "./phys_key.cp";
import { Modifiers } from "./modifiers.cp";

pub enum KeyCodeKind: u8 {
    Char,
    Composed,
    RawCode,
    Physical,
    Numpad,
    Function,
    Hyper,
    Super,
    Meta,
    Cancel,
    Clear,
    Shift,
    LeftShift,
    RightShift,
    Control,
    LeftControl,
    RightControl,
    Alt,
    LeftAlt,
    RightAlt,
    Pause,
    CapsLock,
    VoidSymbol,
    PageUp,
    PageDown,
    End,
    Home,
    LeftArrow,
    RightArrow,
    UpArrow,
    DownArrow,
    Select,
    Print,
    Execute,
    PrintScreen,
    Insert,
    Help,
    LeftWindows,
    RightWindows,
    Applications,
    Sleep,
    Multiply,
    Add,
    Separator,
    Subtract,
    Decimal,
    Divide,
    NumLock,
    ScrollLock,
    Copy,
    Cut,
    Paste,
    BrowserBack,
    BrowserForward,
    BrowserRefresh,
    BrowserStop,
    BrowserSearch,
    BrowserFavorites,
    BrowserHome,
    VolumeMute,
    VolumeDown,
    VolumeUp,
    MediaNextTrack,
    MediaPrevTrack,
    MediaStop,
    MediaPlayPause,
    ApplicationLeftArrow,
    ApplicationRightArrow,
    ApplicationUpArrow,
    ApplicationDownArrow,
    KeyPadHome,
    KeyPadEnd,
    KeyPadPageUp,
    KeyPadPageDown,
    KeyPadBegin,
}

pub struct NormalizedKey {
    key: KeyCode,
    modifiers: Modifiers,
}

/// Logical key code pressed by the user.
pub struct KeyCode {
    kind: KeyCodeKind,
    char_val: u32,
    composed_val: []const u8,
    raw_val: u32,
    phys_val: PhysKeyCode,
    num_val: u8,

    pub static fn named(kind: KeyCodeKind): KeyCode {
        return KeyCode {
            kind: kind,
            char_val: 0,
            composed_val: "",
            raw_val: 0,
            phys_val: PhysKeyCode.A,
            num_val: 0,
        };
    }

    pub static fn fromChar(c: u32): KeyCode {
        let k = KeyCode.named(KeyCodeKind.Char);
        k.char_val = c;
        return k;
    }

    pub static fn fromRawCode(raw: u32): KeyCode {
        let k = KeyCode.named(KeyCodeKind.RawCode);
        k.raw_val = raw;
        return k;
    }

    pub static fn fromPhysical(p: PhysKeyCode): KeyCode {
        let k = KeyCode.named(KeyCodeKind.Physical);
        k.phys_val = p;
        return k;
    }

    pub static fn fromNumpad(n: u8): KeyCode {
        let k = KeyCode.named(KeyCodeKind.Numpad);
        k.num_val = n;
        return k;
    }

    pub static fn fromFunction(n: u8): KeyCode {
        let k = KeyCode.named(KeyCodeKind.Function);
        k.num_val = n;
        return k;
    }

    /// Prefer a single Char when `s` is a single Unicode scalar; otherwise Composed.
    pub static fn composed(s: []const u8): KeyCode {
        if (s.len > 0) {
            const first = decodeCodepoint(s, 0);
            if (first.valid && first.len == s.len) {
                return KeyCode.fromChar(first.codepoint);
            }
        }
        let k = KeyCode.named(KeyCodeKind.Composed);
        k.composed_val = s;
        return k;
    }

    pub fn eql(other: KeyCode): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            KeyCodeKind.Char => _.char_val == other.char_val,
            KeyCodeKind.Composed => std.mem.eql(u8, _.composed_val, other.composed_val),
            KeyCodeKind.RawCode => _.raw_val == other.raw_val,
            KeyCodeKind.Physical => _.phys_val == other.phys_val,
            KeyCodeKind.Numpad, KeyCodeKind.Function => _.num_val == other.num_val,
            else => true,
        };
    }

    pub fn isModifier(): bool {
        return switch (_.kind) {
            KeyCodeKind.Hyper,
            KeyCodeKind.CapsLock,
            KeyCodeKind.Super,
            KeyCodeKind.Meta,
            KeyCodeKind.Shift,
            KeyCodeKind.LeftShift,
            KeyCodeKind.RightShift,
            KeyCodeKind.Control,
            KeyCodeKind.LeftControl,
            KeyCodeKind.RightControl,
            KeyCodeKind.Alt,
            KeyCodeKind.LeftAlt,
            KeyCodeKind.RightAlt,
            KeyCodeKind.LeftWindows,
            KeyCodeKind.RightWindows => true,
            else => false,
        };
    }

    pub fn normalizeShift(modifiers: Modifiers): NormalizedKey {
        return normalizeShiftKey(_, modifiers);
    }

    pub fn toPhys(): PhysKeyCode? {
        return switch (_.kind) {
            KeyCodeKind.Char => switch (_.char_val) {
                'a', 'A' => PhysKeyCode.A,
                'b', 'B' => PhysKeyCode.B,
                'c', 'C' => PhysKeyCode.C,
                'd', 'D' => PhysKeyCode.D,
                'e', 'E' => PhysKeyCode.E,
                'f', 'F' => PhysKeyCode.F,
                'g', 'G' => PhysKeyCode.G,
                'h', 'H' => PhysKeyCode.H,
                'i', 'I' => PhysKeyCode.I,
                'j', 'J' => PhysKeyCode.J,
                'k', 'K' => PhysKeyCode.K,
                'l', 'L' => PhysKeyCode.L,
                'm', 'M' => PhysKeyCode.M,
                'n', 'N' => PhysKeyCode.N,
                'o', 'O' => PhysKeyCode.O,
                'p', 'P' => PhysKeyCode.P,
                'q', 'Q' => PhysKeyCode.Q,
                'r', 'R' => PhysKeyCode.R,
                's', 'S' => PhysKeyCode.S,
                't', 'T' => PhysKeyCode.T,
                'u', 'U' => PhysKeyCode.U,
                'v', 'V' => PhysKeyCode.V,
                'w', 'W' => PhysKeyCode.W,
                'x', 'X' => PhysKeyCode.X,
                'y', 'Y' => PhysKeyCode.Y,
                'z', 'Z' => PhysKeyCode.Z,
                '0' => PhysKeyCode.K0,
                '1' => PhysKeyCode.K1,
                '2' => PhysKeyCode.K2,
                '3' => PhysKeyCode.K3,
                '4' => PhysKeyCode.K4,
                '5' => PhysKeyCode.K5,
                '6' => PhysKeyCode.K6,
                '7' => PhysKeyCode.K7,
                '8' => PhysKeyCode.K8,
                '9' => PhysKeyCode.K9,
                '\\' => PhysKeyCode.Backslash,
                ',' => PhysKeyCode.Comma,
                0x08 => PhysKeyCode.Backspace,
                0x7f => PhysKeyCode.Delete,
                '=' => PhysKeyCode.Equal,
                0x1b => PhysKeyCode.Escape,
                '`' => PhysKeyCode.Grave,
                '\r' => PhysKeyCode.Return,
                '[' => PhysKeyCode.LeftBracket,
                ']' => PhysKeyCode.RightBracket,
                '-' => PhysKeyCode.Minus,
                '.' => PhysKeyCode.Period,
                '\'' => PhysKeyCode.Quote,
                ';' => PhysKeyCode.Semicolon,
                '/' => PhysKeyCode.Slash,
                ' ' => PhysKeyCode.Space,
                '\t' => PhysKeyCode.Tab,
                else => null,
            },
            KeyCodeKind.Numpad => switch (_.num_val) {
                0 => PhysKeyCode.Keypad0,
                1 => PhysKeyCode.Keypad1,
                2 => PhysKeyCode.Keypad2,
                3 => PhysKeyCode.Keypad3,
                4 => PhysKeyCode.Keypad4,
                5 => PhysKeyCode.Keypad5,
                6 => PhysKeyCode.Keypad6,
                7 => PhysKeyCode.Keypad7,
                8 => PhysKeyCode.Keypad8,
                9 => PhysKeyCode.Keypad9,
                else => null,
            },
            KeyCodeKind.Function => switch (_.num_val) {
                1 => PhysKeyCode.F1,
                2 => PhysKeyCode.F2,
                3 => PhysKeyCode.F3,
                4 => PhysKeyCode.F4,
                5 => PhysKeyCode.F5,
                6 => PhysKeyCode.F6,
                7 => PhysKeyCode.F7,
                8 => PhysKeyCode.F8,
                9 => PhysKeyCode.F9,
                10 => PhysKeyCode.F10,
                11 => PhysKeyCode.F11,
                12 => PhysKeyCode.F12,
                13 => PhysKeyCode.F13,
                14 => PhysKeyCode.F14,
                15 => PhysKeyCode.F15,
                16 => PhysKeyCode.F16,
                17 => PhysKeyCode.F17,
                18 => PhysKeyCode.F18,
                19 => PhysKeyCode.F19,
                20 => PhysKeyCode.F20,
                else => null,
            },
            KeyCodeKind.Physical => _.phys_val,
            KeyCodeKind.Shift, KeyCodeKind.LeftShift => PhysKeyCode.LeftShift,
            KeyCodeKind.RightShift => PhysKeyCode.RightShift,
            KeyCodeKind.Alt, KeyCodeKind.LeftAlt => PhysKeyCode.LeftAlt,
            KeyCodeKind.RightAlt => PhysKeyCode.RightAlt,
            KeyCodeKind.LeftWindows => PhysKeyCode.LeftWindows,
            KeyCodeKind.RightWindows => PhysKeyCode.RightWindows,
            KeyCodeKind.Control, KeyCodeKind.LeftControl => PhysKeyCode.LeftControl,
            KeyCodeKind.RightControl => PhysKeyCode.RightControl,
            KeyCodeKind.CapsLock => PhysKeyCode.CapsLock,
            KeyCodeKind.PageUp => PhysKeyCode.PageUp,
            KeyCodeKind.PageDown => PhysKeyCode.PageDown,
            KeyCodeKind.Home => PhysKeyCode.Home,
            KeyCodeKind.End => PhysKeyCode.End,
            KeyCodeKind.LeftArrow => PhysKeyCode.LeftArrow,
            KeyCodeKind.RightArrow => PhysKeyCode.RightArrow,
            KeyCodeKind.UpArrow => PhysKeyCode.UpArrow,
            KeyCodeKind.DownArrow => PhysKeyCode.DownArrow,
            KeyCodeKind.Insert => PhysKeyCode.Insert,
            KeyCodeKind.Help => PhysKeyCode.Help,
            KeyCodeKind.Multiply => PhysKeyCode.KeypadMultiply,
            KeyCodeKind.Clear => PhysKeyCode.KeypadClear,
            KeyCodeKind.Decimal => PhysKeyCode.KeypadDecimal,
            KeyCodeKind.Divide => PhysKeyCode.KeypadDivide,
            KeyCodeKind.Add => PhysKeyCode.KeypadAdd,
            KeyCodeKind.Subtract => PhysKeyCode.KeypadSubtract,
            KeyCodeKind.NumLock => PhysKeyCode.NumLock,
            KeyCodeKind.VolumeUp => PhysKeyCode.VolumeUp,
            KeyCodeKind.VolumeDown => PhysKeyCode.VolumeDown,
            KeyCodeKind.VolumeMute => PhysKeyCode.VolumeMute,
            else => null,
        };
    }

    pub static fn fromStr(s: []const u8): !KeyCode {
        if (std.mem.eql(u8, s, "Hyper")) return KeyCode.named(KeyCodeKind.Hyper);
        if (std.mem.eql(u8, s, "Super")) return KeyCode.named(KeyCodeKind.Super);
        if (std.mem.eql(u8, s, "Meta")) return KeyCode.named(KeyCodeKind.Meta);
        if (std.mem.eql(u8, s, "Cancel")) return KeyCode.named(KeyCodeKind.Cancel);
        if (std.mem.eql(u8, s, "Clear")) return KeyCode.named(KeyCodeKind.Clear);
        if (std.mem.eql(u8, s, "Shift")) return KeyCode.named(KeyCodeKind.Shift);
        if (std.mem.eql(u8, s, "LeftShift")) return KeyCode.named(KeyCodeKind.LeftShift);
        if (std.mem.eql(u8, s, "RightShift")) return KeyCode.named(KeyCodeKind.RightShift);
        if (std.mem.eql(u8, s, "Control")) return KeyCode.named(KeyCodeKind.Control);
        if (std.mem.eql(u8, s, "LeftControl")) return KeyCode.named(KeyCodeKind.LeftControl);
        if (std.mem.eql(u8, s, "RightControl")) return KeyCode.named(KeyCodeKind.RightControl);
        if (std.mem.eql(u8, s, "Alt")) return KeyCode.named(KeyCodeKind.Alt);
        if (std.mem.eql(u8, s, "LeftAlt")) return KeyCode.named(KeyCodeKind.LeftAlt);
        if (std.mem.eql(u8, s, "RightAlt")) return KeyCode.named(KeyCodeKind.RightAlt);
        if (std.mem.eql(u8, s, "Pause")) return KeyCode.named(KeyCodeKind.Pause);
        if (std.mem.eql(u8, s, "CapsLock")) return KeyCode.named(KeyCodeKind.CapsLock);
        if (std.mem.eql(u8, s, "VoidSymbol")) return KeyCode.named(KeyCodeKind.VoidSymbol);
        if (std.mem.eql(u8, s, "PageUp")) return KeyCode.named(KeyCodeKind.PageUp);
        if (std.mem.eql(u8, s, "PageDown")) return KeyCode.named(KeyCodeKind.PageDown);
        if (std.mem.eql(u8, s, "End")) return KeyCode.named(KeyCodeKind.End);
        if (std.mem.eql(u8, s, "Home")) return KeyCode.named(KeyCodeKind.Home);
        if (std.mem.eql(u8, s, "LeftArrow")) return KeyCode.named(KeyCodeKind.LeftArrow);
        if (std.mem.eql(u8, s, "RightArrow")) return KeyCode.named(KeyCodeKind.RightArrow);
        if (std.mem.eql(u8, s, "UpArrow")) return KeyCode.named(KeyCodeKind.UpArrow);
        if (std.mem.eql(u8, s, "DownArrow")) return KeyCode.named(KeyCodeKind.DownArrow);
        if (std.mem.eql(u8, s, "Select")) return KeyCode.named(KeyCodeKind.Select);
        if (std.mem.eql(u8, s, "Print")) return KeyCode.named(KeyCodeKind.Print);
        if (std.mem.eql(u8, s, "Execute")) return KeyCode.named(KeyCodeKind.Execute);
        if (std.mem.eql(u8, s, "PrintScreen")) return KeyCode.named(KeyCodeKind.PrintScreen);
        if (std.mem.eql(u8, s, "Insert")) return KeyCode.named(KeyCodeKind.Insert);
        if (std.mem.eql(u8, s, "Help")) return KeyCode.named(KeyCodeKind.Help);
        if (std.mem.eql(u8, s, "LeftWindows")) return KeyCode.named(KeyCodeKind.LeftWindows);
        if (std.mem.eql(u8, s, "RightWindows")) return KeyCode.named(KeyCodeKind.RightWindows);
        if (std.mem.eql(u8, s, "Applications")) return KeyCode.named(KeyCodeKind.Applications);
        if (std.mem.eql(u8, s, "Sleep")) return KeyCode.named(KeyCodeKind.Sleep);
        if (std.mem.eql(u8, s, "Multiply")) return KeyCode.named(KeyCodeKind.Multiply);
        if (std.mem.eql(u8, s, "Add")) return KeyCode.named(KeyCodeKind.Add);
        if (std.mem.eql(u8, s, "Separator")) return KeyCode.named(KeyCodeKind.Separator);
        if (std.mem.eql(u8, s, "Subtract")) return KeyCode.named(KeyCodeKind.Subtract);
        if (std.mem.eql(u8, s, "Decimal")) return KeyCode.named(KeyCodeKind.Decimal);
        if (std.mem.eql(u8, s, "Divide")) return KeyCode.named(KeyCodeKind.Divide);
        if (std.mem.eql(u8, s, "NumLock")) return KeyCode.named(KeyCodeKind.NumLock);
        if (std.mem.eql(u8, s, "ScrollLock")) return KeyCode.named(KeyCodeKind.ScrollLock);
        if (std.mem.eql(u8, s, "Copy")) return KeyCode.named(KeyCodeKind.Copy);
        if (std.mem.eql(u8, s, "Cut")) return KeyCode.named(KeyCodeKind.Cut);
        if (std.mem.eql(u8, s, "Paste")) return KeyCode.named(KeyCodeKind.Paste);
        if (std.mem.eql(u8, s, "BrowserBack")) return KeyCode.named(KeyCodeKind.BrowserBack);
        if (std.mem.eql(u8, s, "BrowserForward")) return KeyCode.named(KeyCodeKind.BrowserForward);
        if (std.mem.eql(u8, s, "BrowserRefresh")) return KeyCode.named(KeyCodeKind.BrowserRefresh);
        if (std.mem.eql(u8, s, "BrowserStop")) return KeyCode.named(KeyCodeKind.BrowserStop);
        if (std.mem.eql(u8, s, "BrowserSearch")) return KeyCode.named(KeyCodeKind.BrowserSearch);
        if (std.mem.eql(u8, s, "BrowserFavorites")) return KeyCode.named(KeyCodeKind.BrowserFavorites);
        if (std.mem.eql(u8, s, "BrowserHome")) return KeyCode.named(KeyCodeKind.BrowserHome);
        if (std.mem.eql(u8, s, "VolumeMute")) return KeyCode.named(KeyCodeKind.VolumeMute);
        if (std.mem.eql(u8, s, "VolumeDown")) return KeyCode.named(KeyCodeKind.VolumeDown);
        if (std.mem.eql(u8, s, "VolumeUp")) return KeyCode.named(KeyCodeKind.VolumeUp);
        if (std.mem.eql(u8, s, "MediaNextTrack")) return KeyCode.named(KeyCodeKind.MediaNextTrack);
        if (std.mem.eql(u8, s, "MediaPrevTrack")) return KeyCode.named(KeyCodeKind.MediaPrevTrack);
        if (std.mem.eql(u8, s, "MediaStop")) return KeyCode.named(KeyCodeKind.MediaStop);
        if (std.mem.eql(u8, s, "MediaPlayPause")) return KeyCode.named(KeyCodeKind.MediaPlayPause);
        if (std.mem.eql(u8, s, "ApplicationLeftArrow")) return KeyCode.named(KeyCodeKind.ApplicationLeftArrow);
        if (std.mem.eql(u8, s, "ApplicationRightArrow")) return KeyCode.named(KeyCodeKind.ApplicationRightArrow);
        if (std.mem.eql(u8, s, "ApplicationUpArrow")) return KeyCode.named(KeyCodeKind.ApplicationUpArrow);
        if (std.mem.eql(u8, s, "ApplicationDownArrow")) return KeyCode.named(KeyCodeKind.ApplicationDownArrow);

        if (std.mem.eql(u8, s, "Backspace")) return KeyCode.fromChar(0x08);
        if (std.mem.eql(u8, s, "Tab")) return KeyCode.fromChar('\t');
        if (std.mem.eql(u8, s, "Return") || std.mem.eql(u8, s, "Enter")) return KeyCode.fromChar('\r');
        if (std.mem.eql(u8, s, "Escape")) return KeyCode.fromChar(0x1b);
        if (std.mem.eql(u8, s, "Delete")) return KeyCode.fromChar(0x7f);

        if (std.mem.startsWith(u8, s, "Numpad")) {
            const rest = s[6..];
            const n = std.fmt.parseInt(u8, rest, 10) catch return error.InvalidKeyCode;
            if (n > 9) return error.InvalidKeyCode;
            return KeyCode.fromNumpad(n);
        }

        if (s.len > 1 && s[0] == 'F') {
            const rest = s[1..];
            const n = std.fmt.parseInt(u8, rest, 10) catch return error.InvalidKeyCode;
            if (n == 0 || n > 24) return error.InvalidKeyCode;
            return KeyCode.fromFunction(n);
        }

        if (s.len > 0) {
            const decoded = decodeCodepoint(s, 0);
            if (decoded.valid && decoded.len == s.len) {
                return KeyCode.fromChar(decoded.codepoint);
            }
        }
        return error.InvalidKeyCode;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            KeyCodeKind.RawCode => try std.fmt.allocPrint(alloc, "raw:{d}", .{_.raw_val}),
            KeyCodeKind.Char => blk: {
                let buf: [4]u8 = undefined;
                const n = encodeCodepoint(_.char_val, &buf);
                break :blk try std.fmt.allocPrint(alloc, "mapped:{s}", .{buf[0..n]});
            },
            KeyCodeKind.Physical => try unsafe { alloc.dupe(u8, _.phys_val.toStr()) },
            KeyCodeKind.Composed => try unsafe { alloc.dupe(u8, _.composed_val) },
            KeyCodeKind.Numpad => try std.fmt.allocPrint(alloc, "Numpad{d}", .{_.num_val}),
            KeyCodeKind.Function => try std.fmt.allocPrint(alloc, "F{d}", .{_.num_val}),
            else => try unsafe { alloc.dupe(u8, @tagName(_.kind)) },
        };
    }
}

/// Convert a PhysKeyCode into its default US-layout logical KeyCode.
pub fn physToKeyCode(phys: PhysKeyCode): KeyCode {
    return switch (phys) {
        PhysKeyCode.LeftShift => KeyCode.named(KeyCodeKind.LeftShift),
        PhysKeyCode.LeftControl => KeyCode.named(KeyCodeKind.LeftControl),
        PhysKeyCode.LeftWindows => KeyCode.named(KeyCodeKind.LeftWindows),
        PhysKeyCode.LeftAlt => KeyCode.named(KeyCodeKind.LeftAlt),
        PhysKeyCode.RightShift => KeyCode.named(KeyCodeKind.RightShift),
        PhysKeyCode.RightControl => KeyCode.named(KeyCodeKind.RightControl),
        PhysKeyCode.RightWindows => KeyCode.named(KeyCodeKind.RightWindows),
        PhysKeyCode.RightAlt => KeyCode.named(KeyCodeKind.RightAlt),
        PhysKeyCode.LeftArrow => KeyCode.named(KeyCodeKind.LeftArrow),
        PhysKeyCode.RightArrow => KeyCode.named(KeyCodeKind.RightArrow),
        PhysKeyCode.UpArrow => KeyCode.named(KeyCodeKind.UpArrow),
        PhysKeyCode.DownArrow => KeyCode.named(KeyCodeKind.DownArrow),
        PhysKeyCode.CapsLock => KeyCode.named(KeyCodeKind.CapsLock),
        PhysKeyCode.F1 => KeyCode.fromFunction(1),
        PhysKeyCode.F2 => KeyCode.fromFunction(2),
        PhysKeyCode.F3 => KeyCode.fromFunction(3),
        PhysKeyCode.F4 => KeyCode.fromFunction(4),
        PhysKeyCode.F5 => KeyCode.fromFunction(5),
        PhysKeyCode.F6 => KeyCode.fromFunction(6),
        PhysKeyCode.F7 => KeyCode.fromFunction(7),
        PhysKeyCode.F8 => KeyCode.fromFunction(8),
        PhysKeyCode.F9 => KeyCode.fromFunction(9),
        PhysKeyCode.F10 => KeyCode.fromFunction(10),
        PhysKeyCode.F11 => KeyCode.fromFunction(11),
        PhysKeyCode.F12 => KeyCode.fromFunction(12),
        PhysKeyCode.F13 => KeyCode.fromFunction(13),
        PhysKeyCode.F14 => KeyCode.fromFunction(14),
        PhysKeyCode.F15 => KeyCode.fromFunction(15),
        PhysKeyCode.F16 => KeyCode.fromFunction(16),
        PhysKeyCode.F17 => KeyCode.fromFunction(17),
        PhysKeyCode.F18 => KeyCode.fromFunction(18),
        PhysKeyCode.F19 => KeyCode.fromFunction(19),
        PhysKeyCode.F20 => KeyCode.fromFunction(20),
        PhysKeyCode.F21 => KeyCode.fromFunction(21),
        PhysKeyCode.F22 => KeyCode.fromFunction(22),
        PhysKeyCode.F23 => KeyCode.fromFunction(23),
        PhysKeyCode.F24 => KeyCode.fromFunction(24),
        PhysKeyCode.Keypad0 => KeyCode.fromNumpad(0),
        PhysKeyCode.Keypad1 => KeyCode.fromNumpad(1),
        PhysKeyCode.Keypad2 => KeyCode.fromNumpad(2),
        PhysKeyCode.Keypad3 => KeyCode.fromNumpad(3),
        PhysKeyCode.Keypad4 => KeyCode.fromNumpad(4),
        PhysKeyCode.Keypad5 => KeyCode.fromNumpad(5),
        PhysKeyCode.Keypad6 => KeyCode.fromNumpad(6),
        PhysKeyCode.Keypad7 => KeyCode.fromNumpad(7),
        PhysKeyCode.Keypad8 => KeyCode.fromNumpad(8),
        PhysKeyCode.Keypad9 => KeyCode.fromNumpad(9),
        PhysKeyCode.KeypadClear => KeyCode.named(KeyCodeKind.Clear),
        PhysKeyCode.KeypadMultiply => KeyCode.named(KeyCodeKind.Multiply),
        PhysKeyCode.KeypadDecimal => KeyCode.named(KeyCodeKind.Decimal),
        PhysKeyCode.KeypadDivide => KeyCode.named(KeyCodeKind.Divide),
        PhysKeyCode.KeypadAdd => KeyCode.named(KeyCodeKind.Add),
        PhysKeyCode.KeypadSubtract => KeyCode.named(KeyCodeKind.Subtract),
        PhysKeyCode.A => KeyCode.fromChar('a'),
        PhysKeyCode.B => KeyCode.fromChar('b'),
        PhysKeyCode.C => KeyCode.fromChar('c'),
        PhysKeyCode.D => KeyCode.fromChar('d'),
        PhysKeyCode.E => KeyCode.fromChar('e'),
        PhysKeyCode.F => KeyCode.fromChar('f'),
        PhysKeyCode.G => KeyCode.fromChar('g'),
        PhysKeyCode.H => KeyCode.fromChar('h'),
        PhysKeyCode.I => KeyCode.fromChar('i'),
        PhysKeyCode.J => KeyCode.fromChar('j'),
        PhysKeyCode.K => KeyCode.fromChar('k'),
        PhysKeyCode.L => KeyCode.fromChar('l'),
        PhysKeyCode.M => KeyCode.fromChar('m'),
        PhysKeyCode.N => KeyCode.fromChar('n'),
        PhysKeyCode.O => KeyCode.fromChar('o'),
        PhysKeyCode.P => KeyCode.fromChar('p'),
        PhysKeyCode.Q => KeyCode.fromChar('q'),
        PhysKeyCode.R => KeyCode.fromChar('r'),
        PhysKeyCode.S => KeyCode.fromChar('s'),
        PhysKeyCode.T => KeyCode.fromChar('t'),
        PhysKeyCode.U => KeyCode.fromChar('u'),
        PhysKeyCode.V => KeyCode.fromChar('v'),
        PhysKeyCode.W => KeyCode.fromChar('w'),
        PhysKeyCode.X => KeyCode.fromChar('x'),
        PhysKeyCode.Y => KeyCode.fromChar('y'),
        PhysKeyCode.Z => KeyCode.fromChar('z'),
        PhysKeyCode.Backslash => KeyCode.fromChar('\\'),
        PhysKeyCode.Comma => KeyCode.fromChar(','),
        PhysKeyCode.Backspace => KeyCode.fromChar(0x08),
        PhysKeyCode.KeypadDelete, PhysKeyCode.Delete => KeyCode.fromChar(0x7f),
        PhysKeyCode.End => KeyCode.named(KeyCodeKind.End),
        PhysKeyCode.Home => KeyCode.named(KeyCodeKind.Home),
        PhysKeyCode.KeypadEquals, PhysKeyCode.Equal => KeyCode.fromChar('='),
        PhysKeyCode.Escape => KeyCode.fromChar(0x1b),
        PhysKeyCode.Function => KeyCode.fromPhysical(phys),
        PhysKeyCode.Grave => KeyCode.fromChar('`'),
        PhysKeyCode.Help => KeyCode.named(KeyCodeKind.Help),
        PhysKeyCode.Insert => KeyCode.named(KeyCodeKind.Insert),
        PhysKeyCode.K0 => KeyCode.fromChar('0'),
        PhysKeyCode.K1 => KeyCode.fromChar('1'),
        PhysKeyCode.K2 => KeyCode.fromChar('2'),
        PhysKeyCode.K3 => KeyCode.fromChar('3'),
        PhysKeyCode.K4 => KeyCode.fromChar('4'),
        PhysKeyCode.K5 => KeyCode.fromChar('5'),
        PhysKeyCode.K6 => KeyCode.fromChar('6'),
        PhysKeyCode.K7 => KeyCode.fromChar('7'),
        PhysKeyCode.K8 => KeyCode.fromChar('8'),
        PhysKeyCode.K9 => KeyCode.fromChar('9'),
        PhysKeyCode.Return, PhysKeyCode.KeypadEnter => KeyCode.fromChar('\r'),
        PhysKeyCode.LeftBracket => KeyCode.fromChar('['),
        PhysKeyCode.RightBracket => KeyCode.fromChar(']'),
        PhysKeyCode.Minus => KeyCode.fromChar('-'),
        PhysKeyCode.VolumeMute => KeyCode.named(KeyCodeKind.VolumeMute),
        PhysKeyCode.VolumeUp => KeyCode.named(KeyCodeKind.VolumeUp),
        PhysKeyCode.VolumeDown => KeyCode.named(KeyCodeKind.VolumeDown),
        PhysKeyCode.NumLock => KeyCode.named(KeyCodeKind.NumLock),
        PhysKeyCode.PageUp => KeyCode.named(KeyCodeKind.PageUp),
        PhysKeyCode.PageDown => KeyCode.named(KeyCodeKind.PageDown),
        PhysKeyCode.Period => KeyCode.fromChar('.'),
        PhysKeyCode.Quote => KeyCode.fromChar('\''),
        PhysKeyCode.Semicolon => KeyCode.fromChar(';'),
        PhysKeyCode.Slash => KeyCode.fromChar('/'),
        PhysKeyCode.Space => KeyCode.fromChar(' '),
        PhysKeyCode.Tab => KeyCode.fromChar('\t'),
    };
}

/// Normalize SHIFT+lowercase ASCII into uppercase without SHIFT.
pub fn normalizeShiftKey(key: KeyCode, modifiers: Modifiers): NormalizedKey {
    if (modifiers.contains(Modifiers.SHIFT) && key.kind == KeyCodeKind.Char) {
        const c = key.char_val;
        if (c >= 'A' && c <= 'Z') {
            return NormalizedKey { key: key, modifiers: modifiers.without(Modifiers.SHIFT) };
        }
        if (c >= 'a' && c <= 'z') {
            return NormalizedKey { key: KeyCode.fromChar(c - 32), modifiers: modifiers.without(Modifiers.SHIFT) };
        }
    }
    return NormalizedKey { key: key, modifiers: modifiers };
}

/// Decode ASCII control character (< 0x20) back to its lowercase base character.
pub fn isAsciiControl(c: u32): u32? {
    if (c < 0x20) {
        const de_ctrl: u8 = @as(u8, @intCast(c)) | 0x40;
        if (de_ctrl >= 'A' && de_ctrl <= 'Z') return u32(de_ctrl + 32);
        return u32(de_ctrl);
    }
    return null;
}

/// If CTRL is held and key is an ASCII control code, decode back to lowercase base char.
pub fn normalizeCtrlKey(key: KeyCode, modifiers: Modifiers): NormalizedKey {
    if (modifiers.contains(Modifiers.CTRL) && key.kind == KeyCodeKind.Char) {
        if (base := isAsciiControl(key.char_val)) {
            return NormalizedKey { key: KeyCode.fromChar(base), modifiers: modifiers };
        }
    }
    return NormalizedKey { key: key, modifiers: modifiers };
}

/// Unshift a character assuming US ANSI layout (used by Kitty keyboard protocol).
pub fn usLayoutUnshift(c: u32): u32 {
    return switch (c) {
        '!' => '1',
        '@' => '2',
        '#' => '3',
        '$' => '4',
        '%' => '5',
        '^' => '6',
        '&' => '7',
        '*' => '8',
        '(' => '9',
        ')' => '0',
        '_' => '-',
        '+' => '=',
        '~' => '`',
        '{' => '[',
        '}' => ']',
        '|' => '\\',
        ':' => ';',
        '"' => '\'',
        '<' => ',',
        '>' => '.',
        '?' => '/',
        else => if (c >= 'A' && c <= 'Z') c + 32 else c,
    };
}

/// Map a character to its Ctrl control-code equivalent (legacy X11/xterm mapping).
pub fn ctrlMapping(c: u32): u32? {
    return switch (c) {
        '@', '`', ' ', '2' => 0x00,
        'A', 'a' => 0x01,
        'B', 'b' => 0x02,
        'C', 'c' => 0x03,
        'D', 'd' => 0x04,
        'E', 'e' => 0x05,
        'F', 'f' => 0x06,
        'G', 'g' => 0x07,
        'H', 'h' => 0x08,
        'I', 'i' => 0x09,
        'J', 'j' => 0x0a,
        'K', 'k' => 0x0b,
        'L', 'l' => 0x0c,
        'M', 'm' => 0x0d,
        'N', 'n' => 0x0e,
        'O', 'o' => 0x0f,
        'P', 'p' => 0x10,
        'Q', 'q' => 0x11,
        'R', 'r' => 0x12,
        'S', 's' => 0x13,
        'T', 't' => 0x14,
        'U', 'u' => 0x15,
        'V', 'v' => 0x16,
        'W', 'w' => 0x17,
        'X', 'x' => 0x18,
        'Y', 'y' => 0x19,
        'Z', 'z' => 0x1a,
        '[', '3', '{' => 0x1b,
        '\\', '4', '|' => 0x1c,
        ']', '5', '}' => 0x1d,
        '^', '6', '~' => 0x1e,
        '_', '7', '/' => 0x1f,
        '8', '?' => 0x7f,
        else => null,
    };
}
