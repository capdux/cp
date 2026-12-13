// Keyboard Accelerators: Modifiers, W3C KeyCode, Parser, Formatter, and Win32/macOS/iOS/GTK keymaps
// Ported from crates.io/muda@0.22.2/src/accelerator/{mod.rs,windows.rs,macos.rs,ios.rs,gtk.rs,gtk4.rs}
const std = @import("std");
import { MudaError } from "./error.cp";

pub const MOD_NONE: u32 = 0x00;
pub const MOD_ALT: u32 = 0x01;
pub const MOD_CONTROL: u32 = 0x02;
pub const MOD_META: u32 = 0x04;
pub const MOD_SHIFT: u32 = 0x08;
pub const MOD_SUPER: u32 = 0x04;

pub struct Modifiers {
    pub bits: u32,

    pub static fn empty(): Modifiers {
        return Modifiers { bits: MOD_NONE };
    }

    pub static fn fromBits(bits: u32): Modifiers {
        return Modifiers { bits: bits & 0x0F };
    }

    pub fn contains(flag: u32): bool {
        return (_.bits & flag) == flag;
    }

    pub fn withFlag(flag: u32): Modifiers {
        return Modifiers { bits: (_.bits | flag) & 0x0F };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Win32 ACCEL fVirt modifier bitmask (FVIRTKEY=0x01, FSHIFT=0x04, FCONTROL=0x08, FALT=0x10).
    pub fn toWin32FVirt(): u8 {
        let v: u8 = 0x01;
        if (_.contains(MOD_SHIFT)) v |= 0x04;
        if (_.contains(MOD_CONTROL)) v |= 0x08;
        if (_.contains(MOD_ALT)) v |= 0x10;
        return v;
    }

    /// macOS NSEventModifierFlags (Shift=1<<17, Control=1<<18, Option=1<<19, Command=1<<20).
    pub fn toMacOsModifierMask(): u64 {
        let m: u64 = 0;
        if (_.contains(MOD_SHIFT)) m |= (@as(u64, 1) << 17);
        if (_.contains(MOD_CONTROL)) m |= (@as(u64, 1) << 18);
        if (_.contains(MOD_ALT)) m |= (@as(u64, 1) << 19);
        if (_.contains(MOD_META)) m |= (@as(u64, 1) << 20);
        return m;
    }

    /// GTK3/GTK4 GdkModifierType (Shift=1<<0, Control=1<<2, Mod1/Alt=1<<3, Super=1<<26).
    pub fn toGdkModifierType(): u32 {
        let m: u32 = 0;
        if (_.contains(MOD_SHIFT)) m |= (@as(u32, 1) << 0);
        if (_.contains(MOD_CONTROL)) m |= (@as(u32, 1) << 2);
        if (_.contains(MOD_ALT)) m |= (@as(u32, 1) << 3);
        if (_.contains(MOD_META)) m |= (@as(u32, 1) << 26);
        return m;
    }
}

/// W3C UI Events KeyboardEvent `Code` enum (covering letters, digits, function keys, navigation, numpad).
pub enum KeyCode: u16 {
    KeyA,
    KeyB,
    KeyC,
    KeyD,
    KeyE,
    KeyF,
    KeyG,
    KeyH,
    KeyI,
    KeyJ,
    KeyK,
    KeyL,
    KeyM,
    KeyN,
    KeyO,
    KeyP,
    KeyQ,
    KeyR,
    KeyS,
    KeyT,
    KeyU,
    KeyV,
    KeyW,
    KeyX,
    KeyY,
    KeyZ,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
    Enter,
    Escape,
    Backspace,
    Tab,
    Space,
    Delete,
    Insert,
    Home,
    End,
    PageUp,
    PageDown,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight,
    Minus,
    Equal,
    BracketLeft,
    BracketRight,
    Backslash,
    Semicolon,
    Quote,
    Backquote,
    Comma,
    Period,
    Slash,
}

pub fn parseKeyCode(token: []const u8): !KeyCode {
    if (token.len == 1) {
        const ch = std.ascii.toUpper(token[0]);
        if (ch >= 'A' and ch <= 'Z') {
            return @enumFromInt(@as(u16, ch - 'A'));
        }
        if (ch >= '0' and ch <= '9') {
            return @enumFromInt(@as(u16, @intFromEnum(KeyCode.Digit0)) + @as(u16, ch - '0'));
        }
        if (ch == '+') return KeyCode.Equal;
        if (ch == '-') return KeyCode.Minus;
        if (ch == '=') return KeyCode.Equal;
        if (ch == ',') return KeyCode.Comma;
        if (ch == '.') return KeyCode.Period;
        if (ch == '/') return KeyCode.Slash;
        if (ch == ';') return KeyCode.Semicolon;
        if (ch == '[') return KeyCode.BracketLeft;
        if (ch == ']') return KeyCode.BracketRight;
    }
    if (std.ascii.eqlIgnoreCase(token, "Enter") or std.ascii.eqlIgnoreCase(token, "Return")) return KeyCode.Enter;
    if (std.ascii.eqlIgnoreCase(token, "Escape") or std.ascii.eqlIgnoreCase(token, "Esc")) return KeyCode.Escape;
    if (std.ascii.eqlIgnoreCase(token, "Backspace")) return KeyCode.Backspace;
    if (std.ascii.eqlIgnoreCase(token, "Tab")) return KeyCode.Tab;
    if (std.ascii.eqlIgnoreCase(token, "Space")) return KeyCode.Space;
    if (std.ascii.eqlIgnoreCase(token, "Delete") or std.ascii.eqlIgnoreCase(token, "Del")) return KeyCode.Delete;
    if (std.ascii.eqlIgnoreCase(token, "Insert")) return KeyCode.Insert;
    if (std.ascii.eqlIgnoreCase(token, "Home")) return KeyCode.Home;
    if (std.ascii.eqlIgnoreCase(token, "End")) return KeyCode.End;
    if (std.ascii.eqlIgnoreCase(token, "PageUp")) return KeyCode.PageUp;
    if (std.ascii.eqlIgnoreCase(token, "PageDown")) return KeyCode.PageDown;
    if (std.ascii.eqlIgnoreCase(token, "Up") or std.ascii.eqlIgnoreCase(token, "ArrowUp")) return KeyCode.ArrowUp;
    if (std.ascii.eqlIgnoreCase(token, "Down") or std.ascii.eqlIgnoreCase(token, "ArrowDown")) return KeyCode.ArrowDown;
    if (std.ascii.eqlIgnoreCase(token, "Left") or std.ascii.eqlIgnoreCase(token, "ArrowLeft")) return KeyCode.ArrowLeft;
    if (std.ascii.eqlIgnoreCase(token, "Right") or std.ascii.eqlIgnoreCase(token, "ArrowRight")) return KeyCode.ArrowRight;
    if (std.ascii.eqlIgnoreCase(token, "F1")) return KeyCode.F1;
    if (std.ascii.eqlIgnoreCase(token, "F2")) return KeyCode.F2;
    if (std.ascii.eqlIgnoreCase(token, "F3")) return KeyCode.F3;
    if (std.ascii.eqlIgnoreCase(token, "F4")) return KeyCode.F4;
    if (std.ascii.eqlIgnoreCase(token, "F5")) return KeyCode.F5;
    if (std.ascii.eqlIgnoreCase(token, "F6")) return KeyCode.F6;
    if (std.ascii.eqlIgnoreCase(token, "F7")) return KeyCode.F7;
    if (std.ascii.eqlIgnoreCase(token, "F8")) return KeyCode.F8;
    if (std.ascii.eqlIgnoreCase(token, "F9")) return KeyCode.F9;
    if (std.ascii.eqlIgnoreCase(token, "F10")) return KeyCode.F10;
    if (std.ascii.eqlIgnoreCase(token, "F11")) return KeyCode.F11;
    if (std.ascii.eqlIgnoreCase(token, "F12")) return KeyCode.F12;
    if (std.ascii.eqlIgnoreCase(token, "Plus") or std.ascii.eqlIgnoreCase(token, "Equal")) return KeyCode.Equal;
    if (std.ascii.eqlIgnoreCase(token, "Minus")) return KeyCode.Minus;
    return MudaError.UnsupportedKeyCode;
}

/// Map KeyCode to Win32 Virtual-Key code (VK_*).
pub fn keyCodeToWin32Vk(code: KeyCode): u16 {
    const idx = @intFromEnum(code);
    if (idx <= @intFromEnum(KeyCode.KeyZ)) return 0x41 + idx;
    if (idx >= @intFromEnum(KeyCode.Digit0) and idx <= @intFromEnum(KeyCode.Digit9)) {
        return 0x30 + (idx - @intFromEnum(KeyCode.Digit0));
    }
    if (idx >= @intFromEnum(KeyCode.F1) and idx <= @intFromEnum(KeyCode.F12)) {
        return 0x70 + (idx - @intFromEnum(KeyCode.F1));
    }
    return switch (code) {
        .Enter => 0x0D,
        .Escape => 0x1B,
        .Backspace => 0x08,
        .Tab => 0x09,
        .Space => 0x20,
        .Delete => 0x2E,
        .Insert => 0x2D,
        .Home => 0x24,
        .End => 0x23,
        .PageUp => 0x21,
        .PageDown => 0x22,
        .ArrowUp => 0x26,
        .ArrowDown => 0x28,
        .ArrowLeft => 0x25,
        .ArrowRight => 0x27,
        .Minus => 0xBD,
        .Equal => 0xBB,
        .BracketLeft => 0xDB,
        .BracketRight => 0xDD,
        .Backslash => 0xDC,
        .Semicolon => 0xBA,
        .Quote => 0xDE,
        .Backquote => 0xC0,
        .Comma => 0xBC,
        .Period => 0xBE,
        .Slash => 0xBF,
        else => 0,
    };
}

/// Map KeyCode to X11/GDK keyval (`GDK_KEY_*`).
pub fn keyCodeToGdkKeyval(code: KeyCode): u32 {
    const idx = @intFromEnum(code);
    if (idx <= @intFromEnum(KeyCode.KeyZ)) return @as(u32, 'a') + @as(u32, idx);
    if (idx >= @intFromEnum(KeyCode.Digit0) and idx <= @intFromEnum(KeyCode.Digit9)) {
        return @as(u32, '0') + @as(u32, idx - @intFromEnum(KeyCode.Digit0));
    }
    if (idx >= @intFromEnum(KeyCode.F1) and idx <= @intFromEnum(KeyCode.F12)) {
        return 0xFFBE + @as(u32, idx - @intFromEnum(KeyCode.F1));
    }
    return switch (code) {
        .Enter => 0xFF0D,
        .Escape => 0xFF1B,
        .Backspace => 0xFF08,
        .Tab => 0xFF09,
        .Space => 0x0020,
        .Delete => 0xFFFF,
        .Insert => 0xFF63,
        .Home => 0xFF50,
        .End => 0xFF57,
        .PageUp => 0xFF55,
        .PageDown => 0xFF56,
        .ArrowUp => 0xFF52,
        .ArrowDown => 0xFF54,
        .ArrowLeft => 0xFF51,
        .ArrowRight => 0xFF53,
        .Minus => '-',
        .Equal => '=',
        .Comma => ',',
        .Period => '.',
        .Slash => '/',
        else => 0,
    };
}

/// Keyboard shortcut accelerator (`muda::accelerator::Accelerator`).
pub struct Accelerator {
    pub mods: Modifiers,
    pub key: KeyCode,

    pub static fn init(mods: Modifiers?, key: KeyCode): Accelerator {
        return Accelerator {
            mods: mods orelse Modifiers.empty(),
            key: key,
        };
    }

    /// Parse accelerator string (e.g. `"CmdOrCtrl+Shift+S"`, `"Alt+F4"`, `"Ctrl+Q"`).
    pub static fn parse(text: []const u8, is_macos: bool): !Accelerator {
        if (text.len == 0) return MudaError.InvalidAccelerator;
        let mods_bits: u32 = 0;
        let parsed_key: KeyCode? = null;

        let it = std.mem.splitScalar(u8, text, '+');
        while (raw_tok := it.next()) {
            const tok = std.mem.trim(u8, raw_tok, " \t");
            if (tok.len == 0) continue;
            if (std.ascii.eqlIgnoreCase(tok, "Ctrl") or std.ascii.eqlIgnoreCase(tok, "Control")) {
                mods_bits |= MOD_CONTROL;
            } else if (std.ascii.eqlIgnoreCase(tok, "Alt") or std.ascii.eqlIgnoreCase(tok, "Option")) {
                mods_bits |= MOD_ALT;
            } else if (std.ascii.eqlIgnoreCase(tok, "Shift")) {
                mods_bits |= MOD_SHIFT;
            } else if (std.ascii.eqlIgnoreCase(tok, "Cmd") or std.ascii.eqlIgnoreCase(tok, "Command") or std.ascii.eqlIgnoreCase(tok, "Super") or std.ascii.eqlIgnoreCase(tok, "Meta")) {
                mods_bits |= MOD_META;
            } else if (std.ascii.eqlIgnoreCase(tok, "CmdOrCtrl") or std.ascii.eqlIgnoreCase(tok, "CommandOrControl")) {
                mods_bits |= if (is_macos) MOD_META else MOD_CONTROL;
            } else {
                if (parsed_key != null) return MudaError.InvalidAccelerator;
                parsed_key = try parseKeyCode(tok);
            }
        }
        if (k := parsed_key) {
            return Accelerator {
                mods: Modifiers.fromBits(mods_bits),
                key: k,
            };
        }
        return MudaError.InvalidAccelerator;
    }

    pub fn id(): u32 {
        return (_.mods.bits << 16) | @as(u32, @intFromEnum(_.key));
    }

    pub fn formatDisplay(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.mods.contains(MOD_CONTROL)) try out.appendSlice(allocator, "Ctrl+");
        if (_.mods.contains(MOD_ALT)) try out.appendSlice(allocator, "Alt+");
        if (_.mods.contains(MOD_SHIFT)) try out.appendSlice(allocator, "Shift+");
        if (_.mods.contains(MOD_META)) try out.appendSlice(allocator, "Super+");
        const idx = @intFromEnum(_.key);
        if (idx <= @intFromEnum(KeyCode.KeyZ)) {
            try out.append(allocator, @as(u8, 'A') + @as(u8, @truncate(idx)));
        } else if (idx >= @intFromEnum(KeyCode.Digit0) and idx <= @intFromEnum(KeyCode.Digit9)) {
            try out.append(allocator, @as(u8, '0') + @as(u8, @truncate(idx - @intFromEnum(KeyCode.Digit0))));
        } else {
            try out.appendSlice(allocator, @tagName(_.key));
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn formatGtkAccelerator(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.mods.contains(MOD_CONTROL)) try out.appendSlice(allocator, "<Primary>");
        if (_.mods.contains(MOD_ALT)) try out.appendSlice(allocator, "<Alt>");
        if (_.mods.contains(MOD_SHIFT)) try out.appendSlice(allocator, "<Shift>");
        if (_.mods.contains(MOD_META)) try out.appendSlice(allocator, "<Super>");
        const idx = @intFromEnum(_.key);
        if (idx <= @intFromEnum(KeyCode.KeyZ)) {
            try out.append(allocator, @as(u8, 'a') + @as(u8, @truncate(idx)));
        } else {
            try out.appendSlice(allocator, @tagName(_.key));
        }
        return out.toOwnedSlice(allocator);
    }
}
