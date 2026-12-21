// RawKeyEvent, KeyEvent, Kitty keyboard protocol encoder, and Win32 input mode encoder.
// Mirrors crates.io/wezterm-input-types RawKeyEvent & KeyEvent.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { PhysKeyCode } from "./phys_key.cp";
import { Modifiers, KeyboardLedStatus, KittyKeyboardFlags, Handled } from "./modifiers.cp";
import {
    KeyCode,
    KeyCodeKind,
    physToKeyCode,
    normalizeShiftKey,
    normalizeCtrlKey,
    usLayoutUnshift,
    ctrlMapping,
} from "./key_code.cp";

/// A key event prior to any dead key or IME composition.
pub struct RawKeyEvent {
    key: KeyCode,
    modifiers: Modifiers,
    leds: KeyboardLedStatus,
    phys_code: PhysKeyCode?,
    raw_code: u32,
    scan_code: u32,
    repeat_count: u16,
    key_is_down: bool,
    handled: Handled,

    pub static fn init(key: KeyCode, modifiers: Modifiers, key_is_down: bool): RawKeyEvent {
        return RawKeyEvent {
            key: key,
            modifiers: modifiers,
            leds: KeyboardLedStatus.empty(),
            phys_code: null,
            raw_code: 0,
            scan_code: 0,
            repeat_count: 1,
            key_is_down: key_is_down,
            handled: Handled.init(),
        };
    }

    pub fn setHandled(*_) {
        _.handled.setHandled();
    }

    pub fn isHandled(): bool {
        return _.handled.isHandled();
    }

    /// Kitty keyboard protocol functional key code (Unicode PUA codepoints).
    pub fn kittyFunctionCode(): u32? {
        switch (_.key.kind) {
            KeyCodeKind.Function => {
                const n = _.key.num_val;
                if (n >= 13 && n <= 35) return 57376 + u32(n) - 13;
            },
            KeyCodeKind.Numpad => return u32(_.key.num_val) + 57399,
            KeyCodeKind.Decimal => return 57409,
            KeyCodeKind.Divide => return 57410,
            KeyCodeKind.Multiply => return 57411,
            KeyCodeKind.Subtract => return 57412,
            KeyCodeKind.Add => return 57413,
            KeyCodeKind.Separator => return 57416,
            KeyCodeKind.ApplicationLeftArrow => return 57417,
            KeyCodeKind.ApplicationRightArrow => return 57418,
            KeyCodeKind.ApplicationUpArrow => return 57419,
            KeyCodeKind.ApplicationDownArrow => return 57420,
            KeyCodeKind.KeyPadHome => return 57423,
            KeyCodeKind.KeyPadEnd => return 57424,
            KeyCodeKind.KeyPadBegin => return 57427,
            KeyCodeKind.KeyPadPageUp => return 57421,
            KeyCodeKind.KeyPadPageDown => return 57422,
            KeyCodeKind.Insert => return 57425,
            KeyCodeKind.MediaPlayPause => return 57430,
            KeyCodeKind.MediaStop => return 57432,
            KeyCodeKind.MediaNextTrack => return 57435,
            KeyCodeKind.MediaPrevTrack => return 57436,
            KeyCodeKind.VolumeDown => return 57436,
            KeyCodeKind.VolumeUp => return 57439,
            KeyCodeKind.VolumeMute => return 57440,
            KeyCodeKind.LeftShift => return 57441,
            KeyCodeKind.LeftControl => return 57442,
            KeyCodeKind.LeftAlt => return 57443,
            KeyCodeKind.LeftWindows => return 57444,
            KeyCodeKind.RightShift => return 57447,
            KeyCodeKind.RightControl => return 57448,
            KeyCodeKind.RightAlt => return 57449,
            KeyCodeKind.RightWindows => return 57450,
            else => {},
        }
        if (phys := _.phys_code) {
            return phys.kittyFunctionCode();
        }
        return null;
    }
}

/// Encode a single character with legacy CTRL/ALT handling into `out`.
pub fn csiUEncode(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), c_in: u32, mods: Modifiers): !void {
    let c = c_in;
    if (mods.contains(Modifiers.CTRL)) {
        if (mapped := ctrlMapping(c_in)) {
            c = mapped;
        }
    }
    if (mods.contains(Modifiers.ALT)) {
        try out.append(alloc, 0x1b);
    }
    let buf: [4]u8 = undefined;
    const n = encodeCodepoint(c, &buf);
    try out.appendSlice(alloc, buf[0..n]);
}

fn isAsciiAlnumOrPunct(c: u32): bool {
    return c >= 0x21 && c <= 0x7e;
}

fn toAsciiUpper(c: u32): u32 {
    if (c >= 'a' && c <= 'z') return c - 32;
    return c;
}

/// Processed keyboard event with optional underlying RawKeyEvent.
pub struct KeyEvent {
    key: KeyCode,
    modifiers: Modifiers,
    leds: KeyboardLedStatus,
    repeat_count: u16,
    key_is_down: bool,
    raw: RawKeyEvent?,
    win32_uni_char: u32?,

    pub static fn init(key: KeyCode, modifiers: Modifiers, key_is_down: bool): KeyEvent {
        return KeyEvent {
            key: key,
            modifiers: modifiers,
            leds: KeyboardLedStatus.empty(),
            repeat_count: 1,
            key_is_down: key_is_down,
            raw: null,
            win32_uni_char: null,
        };
    }

    pub fn normalizeShift(*_) {
        const res = normalizeShiftKey(_.key, _.modifiers);
        _.key = res.key;
        _.modifiers = res.modifiers;
    }

    pub fn normalizeCtrl(*_) {
        const res = normalizeCtrlKey(_.key, _.modifiers);
        _.key = res.key;
        _.modifiers = res.modifiers;
    }

    /// Replace generic modifier KeyCode with positional Left/Right variant from raw event if present.
    pub fn resurfacePositionalModifierKey(*_) {
        if (raw := _.raw) {
            if (_.key.kind == KeyCodeKind.Control) {
                if (raw.key.kind == KeyCodeKind.LeftControl ||
                    (raw.key.kind == KeyCodeKind.Physical && raw.key.phys_val == PhysKeyCode.LeftControl))
                {
                    _.key = KeyCode.named(KeyCodeKind.LeftControl);
                } else if (raw.key.kind == KeyCodeKind.RightControl ||
                    (raw.key.kind == KeyCodeKind.Physical && raw.key.phys_val == PhysKeyCode.RightControl))
                {
                    _.key = KeyCode.named(KeyCodeKind.RightControl);
                }
            } else if (_.key.kind == KeyCodeKind.Alt) {
                if (raw.key.kind == KeyCodeKind.LeftAlt ||
                    (raw.key.kind == KeyCodeKind.Physical && raw.key.phys_val == PhysKeyCode.LeftAlt))
                {
                    _.key = KeyCode.named(KeyCodeKind.LeftAlt);
                } else if (raw.key.kind == KeyCodeKind.RightAlt ||
                    (raw.key.kind == KeyCodeKind.Physical && raw.key.phys_val == PhysKeyCode.RightAlt))
                {
                    _.key = KeyCode.named(KeyCodeKind.RightAlt);
                }
            } else if (_.key.kind == KeyCodeKind.Shift) {
                if (raw.key.kind == KeyCodeKind.LeftShift ||
                    (raw.key.kind == KeyCodeKind.Physical && raw.key.phys_val == PhysKeyCode.LeftShift))
                {
                    _.key = KeyCode.named(KeyCodeKind.LeftShift);
                } else if (raw.key.kind == KeyCodeKind.RightShift ||
                    (raw.key.kind == KeyCodeKind.Physical && raw.key.phys_val == PhysKeyCode.RightShift))
                {
                    _.key = KeyCode.named(KeyCodeKind.RightShift);
                }
            }
        }
    }

    /// Encode this KeyEvent using the Windows Terminal Win32 input mode escape sequence.
    pub fn encodeWin32InputMode(alloc: std.mem.Allocator): !([]u8)? {
        const phys = _.raw orelse return null;
        if (_.key.kind == KeyCodeKind.Composed) return null;

        let ctrl_state: usize = 0;
        const SHIFT_PRESSED: usize = 0x10;
        const ENHANCED_KEY: usize = 0x100;
        const RIGHT_ALT_PRESSED: usize = 0x01;
        const LEFT_ALT_PRESSED: usize = 0x02;
        const LEFT_CTRL_PRESSED: usize = 0x08;
        const RIGHT_CTRL_PRESSED: usize = 0x04;

        if (_.modifiers.intersects(Modifiers.SHIFT | Modifiers.LEFT_SHIFT | Modifiers.RIGHT_SHIFT)) {
            ctrl_state |= SHIFT_PRESSED;
        }
        if (_.modifiers.contains(Modifiers.RIGHT_ALT)) {
            ctrl_state |= RIGHT_ALT_PRESSED;
        } else if (_.modifiers.contains(Modifiers.ALT)) {
            ctrl_state |= LEFT_ALT_PRESSED;
        }
        if (_.modifiers.contains(Modifiers.LEFT_ALT)) {
            ctrl_state |= LEFT_ALT_PRESSED;
        }
        if (_.modifiers.contains(Modifiers.RIGHT_CTRL)) {
            ctrl_state |= RIGHT_CTRL_PRESSED;
        } else if (_.modifiers.contains(Modifiers.CTRL)) {
            ctrl_state |= LEFT_CTRL_PRESSED;
        }
        if (_.modifiers.contains(Modifiers.LEFT_CTRL)) {
            ctrl_state |= LEFT_CTRL_PRESSED;
        }
        if (_.modifiers.contains(Modifiers.ENHANCED_KEY)) {
            ctrl_state |= ENHANCED_KEY;
        }

        const key_down: u8 = if (_.key_is_down) 1 else 0;
        const uni: u32 = if (_.key.kind == KeyCodeKind.Char) (_.win32_uni_char orelse _.key.char_val) else 0;

        return try std.fmt.allocPrint(
            alloc,
            "\x1b[{d};{d};{d};{d};{d};{d}_",
            .{ phys.raw_code, phys.scan_code, uni, key_down, ctrl_state, _.repeat_count },
        );
    }

    /// Encode this KeyEvent according to the Kitty keyboard protocol flags.
    pub fn encodeKitty(alloc: std.mem.Allocator, flags: KittyKeyboardFlags): ![]u8 {
        if (!flags.contains(KittyKeyboardFlags.REPORT_EVENT_TYPES) && !_.key_is_down) {
            return try unsafe { alloc.dupe(u8, "") };
        }

        if (_.modifiers.isEmpty() &&
            !flags.contains(KittyKeyboardFlags.REPORT_ALL_KEYS_AS_ESCAPE_CODES) &&
            _.key_is_down &&
            _.key.kind == KeyCodeKind.Char)
        {
            if (_.key.char_val == 0x08) return try unsafe { alloc.dupe(u8, "\x7f") };
            if (_.key.char_val == 0x7f) return try unsafe { alloc.dupe(u8, "\x08") };
            let buf: [4]u8 = undefined;
            const n = encodeCodepoint(_.key.char_val, &buf);
            return try unsafe { alloc.dupe(u8, buf[0..n]) };
        }

        const raw_mods = if (r := _.raw) r.modifiers else _.modifiers;
        let mod_val: u32 = 0;
        if (raw_mods.contains(Modifiers.SHIFT)) mod_val |= 1;
        if (raw_mods.contains(Modifiers.ALT)) mod_val |= 2;
        if (raw_mods.contains(Modifiers.CTRL)) mod_val |= 4;
        if (raw_mods.contains(Modifiers.SUPER)) mod_val |= 8;
        if (_.leds.contains(KeyboardLedStatus.CAPS_LOCK)) mod_val |= 64;
        if (_.leds.contains(KeyboardLedStatus.NUM_LOCK)) mod_val |= 128;
        mod_val += 1;

        const event_type: []const u8 = if (flags.contains(KittyKeyboardFlags.REPORT_EVENT_TYPES) && !_.key_is_down) ":3" else "";

        let gen_text = OwnedBytes.init(alloc);
        if (_.key_is_down && flags.contains(KittyKeyboardFlags.REPORT_ASSOCIATED_TEXT)) {
            if (_.key.kind == KeyCodeKind.Char) {
                const s = try std.fmt.allocPrint(alloc, ";{d}", .{_.key.char_val});
                defer { unsafe { alloc.free(s); } }
                try gen_text.appendSlice(s);
            } else if (_.key.kind == KeyCodeKind.Numpad) {
                const s = try std.fmt.allocPrint(alloc, ";{d}", .{u32('0') + u32(_.key.num_val)});
                defer { unsafe { alloc.free(s); } }
                try gen_text.appendSlice(s);
            } else if (_.key.kind == KeyCodeKind.Composed) {
                try gen_text.appendByte(';');
                let off: usize = 0;
                let first_cp = true;
                while (off < _.key.composed_val.len) {
                    const decoded = decodeCodepoint(_.key.composed_val, off);
                    if (!decoded.valid || decoded.len == 0) break;
                    if (!first_cp) try gen_text.appendByte(':');
                    first_cp = false;
                    const s = try std.fmt.allocPrint(alloc, "{d}", .{decoded.codepoint});
                    defer { unsafe { alloc.free(s); } }
                    try gen_text.appendSlice(s);
                    off += decoded.len;
                }
            }
        }

        // Check physical numpad mapping
        const raw_phys: PhysKeyCode? = if (r := _.raw) r.phys_code else null;
        const guess_phys: PhysKeyCode? = raw_phys orelse _.key.toPhys();
        if (phys := guess_phys) {
            if (phys.isNumpad()) {
                const num_lock = _.leds.contains(KeyboardLedStatus.NUM_LOCK);
                if (phys == PhysKeyCode.Keypad5 && !num_lock) {
                    const xt_mods = _.modifiers.encodeXterm();
                    if (xt_mods == 0 && _.key_is_down) {
                        return try unsafe { alloc.dupe(u8, "\x1b[E") };
                    }
                    return try std.fmt.allocPrint(alloc, "\x1b[1;{d}{s}E", .{ 1 + xt_mods, event_type });
                }
                const code: u32 = switch (phys) {
                    PhysKeyCode.Keypad0 => if (num_lock) 57399 else 57425,
                    PhysKeyCode.Keypad1 => if (num_lock) 57400 else 57424,
                    PhysKeyCode.Keypad2 => if (num_lock) 57401 else 57420,
                    PhysKeyCode.Keypad3 => if (num_lock) 57402 else 57422,
                    PhysKeyCode.Keypad4 => if (num_lock) 57403 else 57417,
                    PhysKeyCode.Keypad5 => 57404,
                    PhysKeyCode.Keypad6 => if (num_lock) 57405 else 57418,
                    PhysKeyCode.Keypad7 => if (num_lock) 57406 else 57423,
                    PhysKeyCode.Keypad8 => if (num_lock) 57407 else 57419,
                    PhysKeyCode.Keypad9 => if (num_lock) 57408 else 57421,
                    PhysKeyCode.KeypadDecimal => 57409,
                    PhysKeyCode.KeypadDelete => 57426,
                    PhysKeyCode.KeypadDivide => 57410,
                    PhysKeyCode.KeypadEnter => 57414,
                    PhysKeyCode.KeypadEquals => 57415,
                    PhysKeyCode.KeypadSubtract => 57412,
                    PhysKeyCode.KeypadMultiply => 57411,
                    PhysKeyCode.KeypadAdd => 57413,
                    else => 57399,
                };
                return try std.fmt.allocPrint(alloc, "\x1b[{d};{d}{s}{s}u", .{ code, mod_val, event_type, gen_text.items });
            }
        }

        // PageUp / PageDown / Insert / Delete (0x7f)
        if (_.key.kind == KeyCodeKind.Insert ||
            _.key.kind == KeyCodeKind.PageUp ||
            _.key.kind == KeyCodeKind.PageDown ||
            (_.key.kind == KeyCodeKind.Char && _.key.char_val == 0x7f))
        {
            const c_num: u8 = switch (_.key.kind) {
                KeyCodeKind.Insert => 2,
                KeyCodeKind.Char => 3,
                KeyCodeKind.PageUp => 5,
                KeyCodeKind.PageDown => 6,
                else => 3,
            };
            return try std.fmt.allocPrint(alloc, "\x1b[{d};{d}{s}~", .{ c_num, mod_val, event_type });
        }

        if (_.key.kind == KeyCodeKind.Char) {
            const shifted_key: u32 = if (_.key.char_val == 0x08) 0x7f else _.key.char_val;
            const is_legacy_key = isAsciiAlnumOrPunct(_.key.char_val);
            const use_legacy = !flags.contains(KittyKeyboardFlags.REPORT_ALTERNATE_KEYS) &&
                event_type.len == 0 &&
                is_legacy_key &&
                !(flags.contains(KittyKeyboardFlags.DISAMBIGUATE_ESCAPE_CODES) &&
                    (_.modifiers.contains(Modifiers.CTRL) || _.modifiers.contains(Modifiers.ALT))) &&
                !_.modifiers.intersects(Modifiers.SUPER);

            if (use_legacy) {
                let output: std.ArrayListUnmanaged(u8) = .empty;
                errdefer output.deinit(alloc);
                if (_.modifiers.contains(Modifiers.CTRL)) {
                    try csiUEncode(alloc, &output, toAsciiUpper(shifted_key), _.modifiers);
                } else {
                    if (_.modifiers.contains(Modifiers.ALT)) try output.append(alloc, 0x1b);
                    let buf: [4]u8 = undefined;
                    const n = encodeCodepoint(shifted_key, &buf);
                    try output.appendSlice(alloc, buf[0..n]);
                }
                return try output.toOwnedSlice(alloc);
            }

            const c = usLayoutUnshift(shifted_key);
            let base_layout: u32? = null;
            if (r := _.raw) {
                if (p := r.phys_code) {
                    const bk = physToKeyCode(p);
                    if (bk.kind == KeyCodeKind.Char && bk.char_val != c) {
                        base_layout = bk.char_val;
                    }
                }
            }

            let key_code_buf = OwnedBytes.init(alloc);
            const c_str = try std.fmt.allocPrint(alloc, "{d}", .{c});
            defer { unsafe { alloc.free(c_str); } }
            try key_code_buf.appendSlice(c_str);

            if (flags.contains(KittyKeyboardFlags.REPORT_ALTERNATE_KEYS) && (c != shifted_key || base_layout != null)) {
                try key_code_buf.appendByte(':');
                if (c != shifted_key) {
                    const sh_str = try std.fmt.allocPrint(alloc, "{d}", .{shifted_key});
                    defer { unsafe { alloc.free(sh_str); } }
                    try key_code_buf.appendSlice(sh_str);
                }
                if (bl := base_layout) {
                    const bl_str = try std.fmt.allocPrint(alloc, ":{d}", .{bl});
                    defer { unsafe { alloc.free(bl_str); } }
                    try key_code_buf.appendSlice(bl_str);
                }
            }

            return try std.fmt.allocPrint(alloc, "\x1b[{s};{d}{s}{s}u", .{ key_code_buf.items, mod_val, event_type, gen_text.items });
        }

        // Cursor / Home / End keys
        if (_.key.kind == KeyCodeKind.UpArrow ||
            _.key.kind == KeyCodeKind.DownArrow ||
            _.key.kind == KeyCodeKind.RightArrow ||
            _.key.kind == KeyCodeKind.LeftArrow ||
            _.key.kind == KeyCodeKind.Home ||
            _.key.kind == KeyCodeKind.End)
        {
            const ch: u8 = switch (_.key.kind) {
                KeyCodeKind.UpArrow => 'A',
                KeyCodeKind.DownArrow => 'B',
                KeyCodeKind.RightArrow => 'C',
                KeyCodeKind.LeftArrow => 'D',
                KeyCodeKind.Home => 'H',
                KeyCodeKind.End => 'F',
                else => 'A',
            };
            return try std.fmt.allocPrint(alloc, "\x1b[1;{d}{s}{c}", .{ mod_val, event_type, ch });
        }

        // Function keys F1..F24
        if (_.key.kind == KeyCodeKind.Function && _.key.num_val >= 1 && _.key.num_val <= 24) {
            const n = _.key.num_val;
            const intro: []const u8 = switch (n) {
                1 => "\x1b[11",
                2 => "\x1b[12",
                3 => "\x1b[13",
                4 => "\x1b[14",
                5 => "\x1b[15",
                6 => "\x1b[17",
                7 => "\x1b[18",
                8 => "\x1b[19",
                9 => "\x1b[20",
                10 => "\x1b[21",
                11 => "\x1b[23",
                12 => "\x1b[24",
                13 => "\x1b[57376",
                14 => "\x1b[57377",
                15 => "\x1b[57378",
                16 => "\x1b[57379",
                17 => "\x1b[57380",
                18 => "\x1b[57381",
                19 => "\x1b[57382",
                20 => "\x1b[57383",
                21 => "\x1b[57384",
                22 => "\x1b[57385",
                23 => "\x1b[57386",
                24 => "\x1b[57387",
                else => "\x1b[11",
            };
            const end_char: u8 = if (n < 13) '~' else 'u';
            return try std.fmt.allocPrint(alloc, "{s};{d}{s}{c}", .{ intro, mod_val, event_type, end_char });
        }

        // Fallback: functional code from raw event if REPORT_ALL_KEYS_AS_ESCAPE_CODES is enabled
        if (flags.contains(KittyKeyboardFlags.REPORT_ALL_KEYS_AS_ESCAPE_CODES)) {
            if (r := _.raw) {
                if (code := r.kittyFunctionCode()) {
                    return try std.fmt.allocPrint(alloc, "\x1b[{d};{d}{s}{s}u", .{ code, mod_val, event_type, gen_text.items });
                }
            }
        }

        return try unsafe { alloc.dupe(u8, "") };
    }
}
