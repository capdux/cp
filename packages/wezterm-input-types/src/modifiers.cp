// Modifiers, KeyboardLedStatus, KittyKeyboardFlags, WindowDecorations, Mouse types, and Geometry.
// Mirrors crates.io/wezterm-input-types bitflags and UI/mouse structs.
const std = @import("std");
import { trim } from "cap:ascii";

pub struct Point {
    x: isize,
    y: isize,
    pub static fn init(x: isize, y: isize): Point { return Point { x: x, y: y }; }
}

pub struct PointF {
    x: f32,
    y: f32,
    pub static fn init(x: f32, y: f32): PointF { return PointF { x: x, y: y }; }
}

pub struct ScreenPoint {
    x: isize,
    y: isize,
    pub static fn init(x: isize, y: isize): ScreenPoint { return ScreenPoint { x: x, y: y }; }
}

/// UI keycap rendering styles for modifier formatting.
pub enum UIKeyCapRendering: u8 {
    UnixLong,
    Emacs,
    AppleSymbols,
    WindowsLong,
    WindowsSymbols,

    pub static fn defaultStyle(): UIKeyCapRendering {
        return UIKeyCapRendering.UnixLong;
    }
}

/// Keyboard LED lock status bitflags.
pub struct KeyboardLedStatus {
    bits: u8,

    pub const NONE: u8 = 0;
    pub const CAPS_LOCK: u8 = 1 << 1;
    pub const NUM_LOCK: u8 = 1 << 2;

    pub static fn empty(): KeyboardLedStatus { return KeyboardLedStatus { bits: 0 }; }
    pub static fn fromBits(bits: u8): KeyboardLedStatus { return KeyboardLedStatus { bits: bits & (CAPS_LOCK | NUM_LOCK) }; }
    pub fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn insert(*_, mask: u8) { _.bits |= mask; }
    pub fn remove(*_, mask: u8) { _.bits &= ~mask; }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        if (_.contains(CAPS_LOCK)) try out.appendSlice(alloc, "CAPS_LOCK");
        if (_.contains(NUM_LOCK)) {
            if (out.items.len > 0) try out.append(alloc, '|');
            try out.appendSlice(alloc, "NUM_LOCK");
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Options controlling `Modifiers.toStringWithSeparator`.
pub struct ModifierToStringArgs {
    separator: []const u8,
    want_none: bool,
    ui_key_cap_rendering: UIKeyCapRendering?,

    pub static fn defaultArgs(): ModifierToStringArgs {
        return ModifierToStringArgs {
            separator: "|",
            want_none: true,
            ui_key_cap_rendering: null,
        };
    }
}

/// Keyboard modifier bitflags matching WezTerm `Modifiers`.
pub struct Modifiers {
    bits: u16,

    pub const NONE: u16 = 0;
    pub const SHIFT: u16 = 1 << 1;
    pub const ALT: u16 = 1 << 2;
    pub const CTRL: u16 = 1 << 3;
    pub const SUPER: u16 = 1 << 4;
    pub const LEFT_ALT: u16 = 1 << 5;
    pub const RIGHT_ALT: u16 = 1 << 6;
    pub const LEADER: u16 = 1 << 7;
    pub const LEFT_CTRL: u16 = 1 << 8;
    pub const RIGHT_CTRL: u16 = 1 << 9;
    pub const LEFT_SHIFT: u16 = 1 << 10;
    pub const RIGHT_SHIFT: u16 = 1 << 11;
    pub const ENHANCED_KEY: u16 = 1 << 12;

    pub static fn empty(): Modifiers { return Modifiers { bits: 0 }; }
    pub static fn fromBits(bits: u16): Modifiers { return Modifiers { bits: bits }; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    pub fn intersects(mask: u16): bool { return (_.bits & mask) != 0; }
    pub fn with(mask: u16): Modifiers { return Modifiers { bits: _.bits | mask }; }
    pub fn without(mask: u16): Modifiers { return Modifiers { bits: _.bits & ~mask }; }
    pub fn eql(other: Modifiers): bool { return _.bits == other.bits; }

    /// Encode SHIFT/ALT/CTRL into xterm modifier parameter bitmask (0..7).
    pub fn encodeXterm(): u8 {
        let number: u8 = 0;
        if (_.contains(SHIFT)) number |= 1;
        if (_.contains(ALT)) number |= 2;
        if (_.contains(CTRL)) number |= 4;
        return number;
    }

    /// Remove positional and supplemental modifier bits.
    pub fn removePositionalMods(): Modifiers {
        const mask: u16 = LEFT_ALT | RIGHT_ALT | LEFT_CTRL | RIGHT_CTRL | LEFT_SHIFT | RIGHT_SHIFT | ENHANCED_KEY;
        return Modifiers { bits: _.bits & ~mask };
    }

    /// Parse pipe-separated modifier names (e.g. "CTRL|SHIFT|OPT").
    pub static fn fromStr(s: []const u8): !Modifiers {
        let bits: u16 = 0;
        let it = std.mem.splitScalar(u8, s, '|');
        while (raw_ele := it.next()) {
            const ele = trim(raw_ele);
            if (std.mem.eql(u8, ele, "SHIFT")) {
                bits |= SHIFT;
            } else if (std.mem.eql(u8, ele, "ALT") || std.mem.eql(u8, ele, "OPT") || std.mem.eql(u8, ele, "META")) {
                bits |= ALT;
            } else if (std.mem.eql(u8, ele, "CTRL")) {
                bits |= CTRL;
            } else if (std.mem.eql(u8, ele, "SUPER") || std.mem.eql(u8, ele, "CMD") || std.mem.eql(u8, ele, "WIN")) {
                bits |= SUPER;
            } else if (std.mem.eql(u8, ele, "LEADER")) {
                bits |= LEADER;
            } else if (std.mem.eql(u8, ele, "NONE") || ele.len == 0) {
                bits |= NONE;
            } else {
                return error.InvalidModifier;
            }
        }
        return Modifiers { bits: bits };
    }

    pub fn toStringWithSeparator(alloc: std.mem.Allocator, args: ModifierToStringArgs): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        if (args.want_none && _.bits == 0) {
            try out.appendSlice(alloc, "NONE");
            return try out.toOwnedSlice(alloc);
        }

        const apple_cmd = "\u{f0633}";
        const apple_ctrl = "\u{f0634}";
        const apple_opt = "\u{f0635}";
        const apple_shift = "\u{f0636}";
        const win_logo = "\u{f05b3}";

        try appendModPart(alloc, &out, _.contains(SHIFT), args, "SHIFT", "Shift", "S", apple_shift, "Shift", "Shift");
        try appendModPart(alloc, &out, _.contains(ALT), args, "ALT", "Alt", "M", apple_opt, "Alt", "Alt");
        try appendModPart(alloc, &out, _.contains(CTRL), args, "CTRL", "Ctrl", "C", apple_ctrl, "Ctrl", "Ctrl");
        try appendModPart(alloc, &out, _.contains(SUPER), args, "SUPER", "Super", "Super", apple_cmd, "Win", win_logo);
        try appendModPart(alloc, &out, _.contains(LEFT_ALT), args, "LEFT_ALT", "Alt", "M", apple_opt, "Alt", "Alt");
        try appendModPart(alloc, &out, _.contains(RIGHT_ALT), args, "RIGHT_ALT", "Alt", "M", apple_opt, "Alt", "Alt");
        try appendModPart(alloc, &out, _.contains(LEADER), args, "LEADER", "Leader", "Leader", "Leader", "Leader", "Leader");
        try appendModPart(alloc, &out, _.contains(LEFT_CTRL), args, "LEFT_CTRL", "Ctrl", "C", apple_ctrl, "Ctrl", "Ctrl");
        try appendModPart(alloc, &out, _.contains(RIGHT_CTRL), args, "RIGHT_CTRL", "Ctrl", "C", apple_ctrl, "Ctrl", "Ctrl");
        try appendModPart(alloc, &out, _.contains(LEFT_SHIFT), args, "LEFT_SHIFT", "Shift", "S", apple_shift, "Shift", "Shift");
        try appendModPart(alloc, &out, _.contains(RIGHT_SHIFT), args, "RIGHT_SHIFT", "Shift", "S", apple_shift, "Shift", "Shift");
        try appendModPart(alloc, &out, _.contains(ENHANCED_KEY), args, "ENHANCED_KEY", "ENHANCED_KEY", "ENHANCED_KEY", "ENHANCED_KEY", "ENHANCED_KEY", "ENHANCED_KEY");

        return try out.toOwnedSlice(alloc);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try _.toStringWithSeparator(alloc, ModifierToStringArgs.defaultArgs());
    }
}

fn appendModPart(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    present: bool,
    args: ModifierToStringArgs,
    label: []const u8,
    unix: []const u8,
    emacs: []const u8,
    apple: []const u8,
    windows: []const u8,
    win_sym: []const u8,
): !void {
    if (!present) return;
    if (out.items.len > 0) try out.appendSlice(alloc, args.separator);
    const txt: []const u8 = if (style := args.ui_key_cap_rendering) switch (style) {
        UIKeyCapRendering.UnixLong => unix,
        UIKeyCapRendering.Emacs => emacs,
        UIKeyCapRendering.AppleSymbols => apple,
        UIKeyCapRendering.WindowsLong => windows,
        UIKeyCapRendering.WindowsSymbols => win_sym,
    } else label;
    try out.appendSlice(alloc, txt);
}

/// Kitty keyboard protocol flags.
pub struct KittyKeyboardFlags {
    bits: u16,

    pub const NONE: u16 = 0;
    pub const DISAMBIGUATE_ESCAPE_CODES: u16 = 1;
    pub const REPORT_EVENT_TYPES: u16 = 2;
    pub const REPORT_ALTERNATE_KEYS: u16 = 4;
    pub const REPORT_ALL_KEYS_AS_ESCAPE_CODES: u16 = 8;
    pub const REPORT_ASSOCIATED_TEXT: u16 = 16;

    pub static fn empty(): KittyKeyboardFlags { return KittyKeyboardFlags { bits: 0 }; }
    pub static fn fromBits(bits: u16): KittyKeyboardFlags { return KittyKeyboardFlags { bits: bits }; }
    pub fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    pub fn with(mask: u16): KittyKeyboardFlags { return KittyKeyboardFlags { bits: _.bits | mask }; }
}

/// Window decorations bitflags.
pub struct WindowDecorations {
    bits: u8,

    pub const NONE: u8 = 0;
    pub const TITLE: u8 = 1;
    pub const RESIZE: u8 = 2;
    pub const MACOS_FORCE_DISABLE_SHADOW: u8 = 4;
    pub const MACOS_FORCE_ENABLE_SHADOW: u8 = 4 | 8;
    pub const INTEGRATED_BUTTONS: u8 = 16;

    pub static fn defaultDecorations(): WindowDecorations { return WindowDecorations { bits: TITLE | RESIZE }; }
    pub static fn fromBits(bits: u8): WindowDecorations { return WindowDecorations { bits: bits }; }
    pub fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
    pub fn eql(other: WindowDecorations): bool { return _.bits == other.bits; }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        if (_.contains(TITLE)) try out.appendSlice(alloc, "TITLE");
        if (_.contains(RESIZE)) {
            if (out.items.len > 0) try out.append(alloc, '|');
            try out.appendSlice(alloc, "RESIZE");
        }
        if (_.contains(INTEGRATED_BUTTONS)) {
            if (out.items.len > 0) try out.append(alloc, '|');
            try out.appendSlice(alloc, "INTEGRATED_BUTTONS");
        }
        if (_.contains(MACOS_FORCE_ENABLE_SHADOW)) {
            if (out.items.len > 0) try out.append(alloc, '|');
            try out.appendSlice(alloc, "MACOS_FORCE_ENABLE_SHADOW");
        } else if (_.contains(MACOS_FORCE_DISABLE_SHADOW)) {
            if (out.items.len > 0) try out.append(alloc, '|');
            try out.appendSlice(alloc, "MACOS_FORCE_DISABLE_SHADOW");
        }
        if (out.items.len == 0) try out.appendSlice(alloc, "NONE");
        return try out.toOwnedSlice(alloc);
    }

    pub static fn fromStr(s: []const u8): !WindowDecorations {
        let bits: u8 = 0;
        let it = std.mem.splitScalar(u8, s, '|');
        while (raw_ele := it.next()) {
            const ele = trim(raw_ele);
            if (std.mem.eql(u8, ele, "TITLE")) {
                bits |= TITLE;
            } else if (std.mem.eql(u8, ele, "NONE") || std.mem.eql(u8, ele, "None")) {
                bits = NONE;
            } else if (std.mem.eql(u8, ele, "RESIZE")) {
                bits |= RESIZE;
            } else if (std.mem.eql(u8, ele, "MACOS_FORCE_DISABLE_SHADOW")) {
                bits |= MACOS_FORCE_DISABLE_SHADOW;
            } else if (std.mem.eql(u8, ele, "MACOS_FORCE_ENABLE_SHADOW")) {
                bits |= MACOS_FORCE_ENABLE_SHADOW;
            } else if (std.mem.eql(u8, ele, "INTEGRATED_BUTTONS")) {
                bits |= INTEGRATED_BUTTONS;
            } else {
                return error.InvalidWindowDecoration;
            }
        }
        return WindowDecorations { bits: bits };
    }
}

pub enum IntegratedTitleButton: u8 {
    Hide,
    Maximize,
    Close,
}

pub enum IntegratedTitleButtonAlignment: u8 {
    Right,
    Left,
}

pub enum IntegratedTitleButtonStyle: u8 {
    Windows,
    Gnome,
    MacOsNative,

    pub static fn defaultStyle(): IntegratedTitleButtonStyle {
        return IntegratedTitleButtonStyle.Windows;
    }

    pub static fn fromStr(s: []const u8): !IntegratedTitleButtonStyle {
        if (std.mem.eql(u8, s, "Windows")) return IntegratedTitleButtonStyle.Windows;
        if (std.mem.eql(u8, s, "Gnome")) return IntegratedTitleButtonStyle.Gnome;
        if (std.mem.eql(u8, s, "MacOsNative")) return IntegratedTitleButtonStyle.MacOsNative;
        return error.InvalidTitleButtonStyle;
    }
}

/// Mouse button bitflags.
pub struct MouseButtons {
    bits: u8,

    pub const NONE: u8 = 0;
    pub const LEFT: u8 = 1 << 0;
    pub const RIGHT: u8 = 1 << 1;
    pub const MIDDLE: u8 = 1 << 2;
    pub const X1: u8 = 1 << 3;
    pub const X2: u8 = 1 << 4;

    pub static fn empty(): MouseButtons { return MouseButtons { bits: 0 }; }
    pub static fn fromBits(bits: u8): MouseButtons { return MouseButtons { bits: bits }; }
    pub fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
}

pub enum MousePress: u8 {
    Left,
    Right,
    Middle,
}

pub enum MouseEventKindTag: u8 {
    Move,
    Press,
    Release,
    VertWheel,
    HorzWheel,
}

pub struct MouseEventKind {
    tag: MouseEventKindTag,
    button: MousePress,
    wheel_delta: i16,

    pub static fn move(): MouseEventKind { return MouseEventKind { tag: MouseEventKindTag.Move, button: MousePress.Left, wheel_delta: 0 }; }
    pub static fn press(btn: MousePress): MouseEventKind { return MouseEventKind { tag: MouseEventKindTag.Press, button: btn, wheel_delta: 0 }; }
    pub static fn release(btn: MousePress): MouseEventKind { return MouseEventKind { tag: MouseEventKindTag.Release, button: btn, wheel_delta: 0 }; }
    pub static fn vertWheel(delta: i16): MouseEventKind { return MouseEventKind { tag: MouseEventKindTag.VertWheel, button: MousePress.Left, wheel_delta: delta }; }
    pub static fn horzWheel(delta: i16): MouseEventKind { return MouseEventKind { tag: MouseEventKindTag.HorzWheel, button: MousePress.Left, wheel_delta: delta }; }
}

pub struct MouseEvent {
    kind: MouseEventKind,
    coords: Point,
    screen_coords: ScreenPoint,
    mouse_buttons: MouseButtons,
    modifiers: Modifiers,
}

/// Atomic handled flag shared across event listeners.
pub struct Handled {
    flag: std.atomic.Value(bool),

    pub static fn init(): Handled { return Handled { flag: std.atomic.Value(bool).init(false) }; }
    pub fn setHandled(*_) { _.flag.store(true, .monotonic); }
    pub fn isHandled(): bool { return _.flag.load(.monotonic); }
}
