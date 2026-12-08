// Physical key codes based on ANSI-standard US keyboard positions.
// Mirrors crates.io/wezterm-input-types PhysKeyCode.
const std = @import("std");

/// Physical key codes identifying keys by their position on an ANSI-standard US keyboard.
pub enum PhysKeyCode: u8 {
    A,
    B,
    Backslash,
    C,
    CapsLock,
    Comma,
    D,
    Backspace,
    DownArrow,
    E,
    End,
    Equal,
    Escape,
    F,
    F1,
    F10,
    F11,
    F12,
    F13,
    F14,
    F15,
    F16,
    F17,
    F18,
    F19,
    F2,
    F20,
    F21,
    F22,
    F23,
    F24,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    Delete,
    Function,
    G,
    Grave,
    H,
    Help,
    Home,
    I,
    Insert,
    J,
    K,
    K0,
    K1,
    K2,
    K3,
    K4,
    K5,
    K6,
    K7,
    K8,
    K9,
    Keypad0,
    Keypad1,
    Keypad2,
    Keypad3,
    Keypad4,
    Keypad5,
    Keypad6,
    Keypad7,
    Keypad8,
    Keypad9,
    KeypadClear,
    KeypadDecimal,
    KeypadDelete,
    KeypadDivide,
    KeypadEnter,
    KeypadEquals,
    KeypadSubtract,
    KeypadMultiply,
    KeypadAdd,
    L,
    LeftAlt,
    LeftArrow,
    LeftBracket,
    LeftControl,
    LeftShift,
    LeftWindows,
    M,
    Minus,
    VolumeMute,
    N,
    NumLock,
    O,
    P,
    PageDown,
    PageUp,
    Period,
    Q,
    Quote,
    R,
    Return,
    RightAlt,
    RightArrow,
    RightBracket,
    RightControl,
    RightShift,
    RightWindows,
    S,
    Semicolon,
    Slash,
    Space,
    T,
    Tab,
    U,
    UpArrow,
    V,
    VolumeDown,
    VolumeUp,
    W,
    X,
    Y,
    Z,

    pub fn isModifier(): bool {
        return switch (_) {
            PhysKeyCode.LeftShift,
            PhysKeyCode.LeftControl,
            PhysKeyCode.LeftWindows,
            PhysKeyCode.LeftAlt,
            PhysKeyCode.RightShift,
            PhysKeyCode.RightControl,
            PhysKeyCode.RightWindows,
            PhysKeyCode.RightAlt => true,
            else => false,
        };
    }

    pub fn isNumpad(): bool {
        return switch (_) {
            PhysKeyCode.Keypad0,
            PhysKeyCode.Keypad1,
            PhysKeyCode.Keypad2,
            PhysKeyCode.Keypad3,
            PhysKeyCode.Keypad4,
            PhysKeyCode.Keypad5,
            PhysKeyCode.Keypad6,
            PhysKeyCode.Keypad7,
            PhysKeyCode.Keypad8,
            PhysKeyCode.Keypad9,
            PhysKeyCode.KeypadDecimal,
            PhysKeyCode.KeypadDelete,
            PhysKeyCode.KeypadDivide,
            PhysKeyCode.KeypadEnter,
            PhysKeyCode.KeypadEquals,
            PhysKeyCode.KeypadSubtract,
            PhysKeyCode.KeypadMultiply,
            PhysKeyCode.KeypadAdd => true,
            else => false,
        };
    }

    pub fn kittyFunctionCode(): u32? {
        return switch (_) {
            PhysKeyCode.Escape => 27,
            PhysKeyCode.Return => 13,
            PhysKeyCode.Tab => 9,
            PhysKeyCode.Backspace => 127,
            PhysKeyCode.CapsLock => 57358,
            PhysKeyCode.NumLock => 57360,
            PhysKeyCode.F13 => 57376,
            PhysKeyCode.F14 => 57377,
            PhysKeyCode.F15 => 57378,
            PhysKeyCode.F16 => 57379,
            PhysKeyCode.F17 => 57380,
            PhysKeyCode.F18 => 57381,
            PhysKeyCode.F19 => 57382,
            PhysKeyCode.F20 => 57383,
            PhysKeyCode.F21 => 57384,
            PhysKeyCode.F22 => 57385,
            PhysKeyCode.F23 => 57386,
            PhysKeyCode.F24 => 57387,
            PhysKeyCode.Keypad0 => 57399,
            PhysKeyCode.Keypad1 => 57400,
            PhysKeyCode.Keypad2 => 57401,
            PhysKeyCode.Keypad3 => 57402,
            PhysKeyCode.Keypad4 => 57403,
            PhysKeyCode.Keypad5 => 57404,
            PhysKeyCode.Keypad6 => 57405,
            PhysKeyCode.Keypad7 => 57406,
            PhysKeyCode.Keypad8 => 57407,
            PhysKeyCode.Keypad9 => 57408,
            PhysKeyCode.KeypadDecimal => 57409,
            PhysKeyCode.KeypadDivide => 57410,
            PhysKeyCode.KeypadMultiply => 57411,
            PhysKeyCode.KeypadSubtract => 57412,
            PhysKeyCode.KeypadAdd => 57413,
            PhysKeyCode.KeypadEnter => 57414,
            PhysKeyCode.KeypadEquals => 57415,
            PhysKeyCode.Insert => 57425,
            PhysKeyCode.VolumeDown => 57436,
            PhysKeyCode.VolumeUp => 57439,
            PhysKeyCode.VolumeMute => 57440,
            PhysKeyCode.LeftShift => 57441,
            PhysKeyCode.LeftControl => 57442,
            PhysKeyCode.LeftAlt => 57443,
            PhysKeyCode.LeftWindows => 57444,
            PhysKeyCode.RightShift => 57447,
            PhysKeyCode.RightControl => 57448,
            PhysKeyCode.RightAlt => 57449,
            PhysKeyCode.RightWindows => 57450,
            else => null,
        };
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            PhysKeyCode.A => "A",
            PhysKeyCode.B => "B",
            PhysKeyCode.Backslash => "Backslash",
            PhysKeyCode.C => "C",
            PhysKeyCode.CapsLock => "CapsLock",
            PhysKeyCode.Comma => "Comma",
            PhysKeyCode.D => "D",
            PhysKeyCode.Backspace => "Backspace",
            PhysKeyCode.DownArrow => "DownArrow",
            PhysKeyCode.E => "E",
            PhysKeyCode.End => "End",
            PhysKeyCode.Equal => "Equal",
            PhysKeyCode.Escape => "Escape",
            PhysKeyCode.F => "F",
            PhysKeyCode.F1 => "F1",
            PhysKeyCode.F10 => "F10",
            PhysKeyCode.F11 => "F11",
            PhysKeyCode.F12 => "F12",
            PhysKeyCode.F13 => "F13",
            PhysKeyCode.F14 => "F14",
            PhysKeyCode.F15 => "F15",
            PhysKeyCode.F16 => "F16",
            PhysKeyCode.F17 => "F17",
            PhysKeyCode.F18 => "F18",
            PhysKeyCode.F19 => "F19",
            PhysKeyCode.F2 => "F2",
            PhysKeyCode.F20 => "F20",
            PhysKeyCode.F21 => "F21",
            PhysKeyCode.F22 => "F22",
            PhysKeyCode.F23 => "F23",
            PhysKeyCode.F24 => "F24",
            PhysKeyCode.F3 => "F3",
            PhysKeyCode.F4 => "F4",
            PhysKeyCode.F5 => "F5",
            PhysKeyCode.F6 => "F6",
            PhysKeyCode.F7 => "F7",
            PhysKeyCode.F8 => "F8",
            PhysKeyCode.F9 => "F9",
            PhysKeyCode.Delete => "Delete",
            PhysKeyCode.Function => "Function",
            PhysKeyCode.G => "G",
            PhysKeyCode.Grave => "Grave",
            PhysKeyCode.H => "H",
            PhysKeyCode.Help => "Help",
            PhysKeyCode.Home => "Home",
            PhysKeyCode.I => "I",
            PhysKeyCode.Insert => "Insert",
            PhysKeyCode.J => "J",
            PhysKeyCode.K => "K",
            PhysKeyCode.K0 => "0",
            PhysKeyCode.K1 => "1",
            PhysKeyCode.K2 => "2",
            PhysKeyCode.K3 => "3",
            PhysKeyCode.K4 => "4",
            PhysKeyCode.K5 => "5",
            PhysKeyCode.K6 => "6",
            PhysKeyCode.K7 => "7",
            PhysKeyCode.K8 => "8",
            PhysKeyCode.K9 => "9",
            PhysKeyCode.Keypad0 => "Keypad0",
            PhysKeyCode.Keypad1 => "Keypad1",
            PhysKeyCode.Keypad2 => "Keypad2",
            PhysKeyCode.Keypad3 => "Keypad3",
            PhysKeyCode.Keypad4 => "Keypad4",
            PhysKeyCode.Keypad5 => "Keypad5",
            PhysKeyCode.Keypad6 => "Keypad6",
            PhysKeyCode.Keypad7 => "Keypad7",
            PhysKeyCode.Keypad8 => "Keypad8",
            PhysKeyCode.Keypad9 => "Keypad9",
            PhysKeyCode.KeypadClear => "KeypadClear",
            PhysKeyCode.KeypadDecimal => "KeypadDecimal",
            PhysKeyCode.KeypadDelete => "KeypadDelete",
            PhysKeyCode.KeypadDivide => "KeypadDivide",
            PhysKeyCode.KeypadEnter => "KeypadEnter",
            PhysKeyCode.KeypadEquals => "KeypadEquals",
            PhysKeyCode.KeypadSubtract => "KeypadSubtract",
            PhysKeyCode.KeypadMultiply => "KeypadMultiply",
            PhysKeyCode.KeypadAdd => "KeypadAdd",
            PhysKeyCode.L => "L",
            PhysKeyCode.LeftAlt => "LeftAlt",
            PhysKeyCode.LeftArrow => "LeftArrow",
            PhysKeyCode.LeftBracket => "LeftBracket",
            PhysKeyCode.LeftControl => "LeftControl",
            PhysKeyCode.LeftShift => "LeftShift",
            PhysKeyCode.LeftWindows => "LeftWindows",
            PhysKeyCode.M => "M",
            PhysKeyCode.Minus => "Minus",
            PhysKeyCode.VolumeMute => "VolumeMute",
            PhysKeyCode.N => "N",
            PhysKeyCode.NumLock => "NumLock",
            PhysKeyCode.O => "O",
            PhysKeyCode.P => "P",
            PhysKeyCode.PageDown => "PageDown",
            PhysKeyCode.PageUp => "PageUp",
            PhysKeyCode.Period => "Period",
            PhysKeyCode.Q => "Q",
            PhysKeyCode.Quote => "Quote",
            PhysKeyCode.R => "R",
            PhysKeyCode.Return => "Return",
            PhysKeyCode.RightAlt => "RightAlt",
            PhysKeyCode.RightArrow => "RightArrow",
            PhysKeyCode.RightBracket => "RightBracket",
            PhysKeyCode.RightControl => "RightControl",
            PhysKeyCode.RightShift => "RightShift",
            PhysKeyCode.RightWindows => "RightWindows",
            PhysKeyCode.S => "S",
            PhysKeyCode.Semicolon => "Semicolon",
            PhysKeyCode.Slash => "Slash",
            PhysKeyCode.Space => "Space",
            PhysKeyCode.T => "T",
            PhysKeyCode.Tab => "Tab",
            PhysKeyCode.U => "U",
            PhysKeyCode.UpArrow => "UpArrow",
            PhysKeyCode.V => "V",
            PhysKeyCode.VolumeDown => "VolumeDown",
            PhysKeyCode.VolumeUp => "VolumeUp",
            PhysKeyCode.W => "W",
            PhysKeyCode.X => "X",
            PhysKeyCode.Y => "Y",
            PhysKeyCode.Z => "Z",
        };
    }

    pub static fn fromStr(s: []const u8): !PhysKeyCode {
        if (s.len == 1) {
            return switch (s[0]) {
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
                else => error.InvalidPhysKeyCode,
            };
        }
        if (std.mem.eql(u8, s, "Backslash")) return PhysKeyCode.Backslash;
        if (std.mem.eql(u8, s, "CapsLock")) return PhysKeyCode.CapsLock;
        if (std.mem.eql(u8, s, "Comma")) return PhysKeyCode.Comma;
        if (std.mem.eql(u8, s, "Backspace")) return PhysKeyCode.Backspace;
        if (std.mem.eql(u8, s, "DownArrow")) return PhysKeyCode.DownArrow;
        if (std.mem.eql(u8, s, "End")) return PhysKeyCode.End;
        if (std.mem.eql(u8, s, "Equal")) return PhysKeyCode.Equal;
        if (std.mem.eql(u8, s, "Escape")) return PhysKeyCode.Escape;
        if (std.mem.eql(u8, s, "Delete")) return PhysKeyCode.Delete;
        if (std.mem.eql(u8, s, "Function")) return PhysKeyCode.Function;
        if (std.mem.eql(u8, s, "Grave")) return PhysKeyCode.Grave;
        if (std.mem.eql(u8, s, "Help")) return PhysKeyCode.Help;
        if (std.mem.eql(u8, s, "Home")) return PhysKeyCode.Home;
        if (std.mem.eql(u8, s, "Insert")) return PhysKeyCode.Insert;
        if (std.mem.eql(u8, s, "LeftAlt")) return PhysKeyCode.LeftAlt;
        if (std.mem.eql(u8, s, "LeftArrow")) return PhysKeyCode.LeftArrow;
        if (std.mem.eql(u8, s, "LeftBracket")) return PhysKeyCode.LeftBracket;
        if (std.mem.eql(u8, s, "LeftControl")) return PhysKeyCode.LeftControl;
        if (std.mem.eql(u8, s, "LeftShift")) return PhysKeyCode.LeftShift;
        if (std.mem.eql(u8, s, "LeftWindows")) return PhysKeyCode.LeftWindows;
        if (std.mem.eql(u8, s, "Minus")) return PhysKeyCode.Minus;
        if (std.mem.eql(u8, s, "VolumeMute")) return PhysKeyCode.VolumeMute;
        if (std.mem.eql(u8, s, "NumLock")) return PhysKeyCode.NumLock;
        if (std.mem.eql(u8, s, "PageDown")) return PhysKeyCode.PageDown;
        if (std.mem.eql(u8, s, "PageUp")) return PhysKeyCode.PageUp;
        if (std.mem.eql(u8, s, "Period")) return PhysKeyCode.Period;
        if (std.mem.eql(u8, s, "Quote")) return PhysKeyCode.Quote;
        if (std.mem.eql(u8, s, "Return")) return PhysKeyCode.Return;
        if (std.mem.eql(u8, s, "RightAlt")) return PhysKeyCode.RightAlt;
        if (std.mem.eql(u8, s, "RightArrow")) return PhysKeyCode.RightArrow;
        if (std.mem.eql(u8, s, "RightBracket")) return PhysKeyCode.RightBracket;
        if (std.mem.eql(u8, s, "RightControl")) return PhysKeyCode.RightControl;
        if (std.mem.eql(u8, s, "RightShift")) return PhysKeyCode.RightShift;
        if (std.mem.eql(u8, s, "RightWindows")) return PhysKeyCode.RightWindows;
        if (std.mem.eql(u8, s, "Semicolon")) return PhysKeyCode.Semicolon;
        if (std.mem.eql(u8, s, "Slash")) return PhysKeyCode.Slash;
        if (std.mem.eql(u8, s, "Space")) return PhysKeyCode.Space;
        if (std.mem.eql(u8, s, "Tab")) return PhysKeyCode.Tab;
        if (std.mem.eql(u8, s, "UpArrow")) return PhysKeyCode.UpArrow;
        if (std.mem.eql(u8, s, "VolumeDown")) return PhysKeyCode.VolumeDown;
        if (std.mem.eql(u8, s, "VolumeUp")) return PhysKeyCode.VolumeUp;
        if (std.mem.eql(u8, s, "F1")) return PhysKeyCode.F1;
        if (std.mem.eql(u8, s, "F2")) return PhysKeyCode.F2;
        if (std.mem.eql(u8, s, "F3")) return PhysKeyCode.F3;
        if (std.mem.eql(u8, s, "F4")) return PhysKeyCode.F4;
        if (std.mem.eql(u8, s, "F5")) return PhysKeyCode.F5;
        if (std.mem.eql(u8, s, "F6")) return PhysKeyCode.F6;
        if (std.mem.eql(u8, s, "F7")) return PhysKeyCode.F7;
        if (std.mem.eql(u8, s, "F8")) return PhysKeyCode.F8;
        if (std.mem.eql(u8, s, "F9")) return PhysKeyCode.F9;
        if (std.mem.eql(u8, s, "F10")) return PhysKeyCode.F10;
        if (std.mem.eql(u8, s, "F11")) return PhysKeyCode.F11;
        if (std.mem.eql(u8, s, "F12")) return PhysKeyCode.F12;
        if (std.mem.eql(u8, s, "F13")) return PhysKeyCode.F13;
        if (std.mem.eql(u8, s, "F14")) return PhysKeyCode.F14;
        if (std.mem.eql(u8, s, "F15")) return PhysKeyCode.F15;
        if (std.mem.eql(u8, s, "F16")) return PhysKeyCode.F16;
        if (std.mem.eql(u8, s, "F17")) return PhysKeyCode.F17;
        if (std.mem.eql(u8, s, "F18")) return PhysKeyCode.F18;
        if (std.mem.eql(u8, s, "F19")) return PhysKeyCode.F19;
        if (std.mem.eql(u8, s, "F20")) return PhysKeyCode.F20;
        if (std.mem.eql(u8, s, "F21")) return PhysKeyCode.F21;
        if (std.mem.eql(u8, s, "F22")) return PhysKeyCode.F22;
        if (std.mem.eql(u8, s, "F23")) return PhysKeyCode.F23;
        if (std.mem.eql(u8, s, "F24")) return PhysKeyCode.F24;
        if (std.mem.eql(u8, s, "Keypad0")) return PhysKeyCode.Keypad0;
        if (std.mem.eql(u8, s, "Keypad1")) return PhysKeyCode.Keypad1;
        if (std.mem.eql(u8, s, "Keypad2")) return PhysKeyCode.Keypad2;
        if (std.mem.eql(u8, s, "Keypad3")) return PhysKeyCode.Keypad3;
        if (std.mem.eql(u8, s, "Keypad4")) return PhysKeyCode.Keypad4;
        if (std.mem.eql(u8, s, "Keypad5")) return PhysKeyCode.Keypad5;
        if (std.mem.eql(u8, s, "Keypad6")) return PhysKeyCode.Keypad6;
        if (std.mem.eql(u8, s, "Keypad7")) return PhysKeyCode.Keypad7;
        if (std.mem.eql(u8, s, "Keypad8")) return PhysKeyCode.Keypad8;
        if (std.mem.eql(u8, s, "Keypad9")) return PhysKeyCode.Keypad9;
        if (std.mem.eql(u8, s, "KeypadClear")) return PhysKeyCode.KeypadClear;
        if (std.mem.eql(u8, s, "KeypadDecimal")) return PhysKeyCode.KeypadDecimal;
        if (std.mem.eql(u8, s, "KeypadDelete")) return PhysKeyCode.KeypadDelete;
        if (std.mem.eql(u8, s, "KeypadDivide")) return PhysKeyCode.KeypadDivide;
        if (std.mem.eql(u8, s, "KeypadEnter")) return PhysKeyCode.KeypadEnter;
        if (std.mem.eql(u8, s, "KeypadEquals")) return PhysKeyCode.KeypadEquals;
        if (std.mem.eql(u8, s, "KeypadSubtract")) return PhysKeyCode.KeypadSubtract;
        if (std.mem.eql(u8, s, "KeypadMultiply")) return PhysKeyCode.KeypadMultiply;
        if (std.mem.eql(u8, s, "KeypadAdd")) return PhysKeyCode.KeypadAdd;
        return error.InvalidPhysKeyCode;
    }
}
