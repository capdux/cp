// keyboard-types/src/webdriver.cp — W3C WebDriver Perform Actions & Element Send Keys keyboard support.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/webdriver.rs.

import { Vec } from "cap:collections";
import { Code } from "./code.cp";
import { NamedKey } from "./named_key.cp";
import { Key } from "./key.cp";
import { KeyState } from "./key_state.cp";
import { Location } from "./location.cp";
import { Modifiers } from "./modifiers.cp";
import { KeyboardEvent } from "./keyboard_event.cp";
import { CompositionEvent, CompositionState } from "./composition.cp";

const std = @import("std");

/// Normalize a W3C WebDriver raw Unicode codepoint into a logical `Key`.
pub fn normalisedKeyValue(raw_key: u21, raw_utf8: []const u8): Key {
    return switch (raw_key) {
        0xE000 => Key.named(NamedKey.Unidentified),
        0xE001 => Key.named(NamedKey.Cancel),
        0xE002 => Key.named(NamedKey.Help),
        0xE003 => Key.named(NamedKey.Backspace),
        0xE004 => Key.named(NamedKey.Tab),
        0xE005 => Key.named(NamedKey.Clear),
        0xE006 => Key.named(NamedKey.Enter),
        0xE007 => Key.named(NamedKey.Enter),
        0xE008 => Key.named(NamedKey.Shift),
        0xE009 => Key.named(NamedKey.Control),
        0xE00A => Key.named(NamedKey.Alt),
        0xE00B => Key.named(NamedKey.Pause),
        0xE00C => Key.named(NamedKey.Escape),
        0xE00E => Key.named(NamedKey.PageUp),
        0xE00F => Key.named(NamedKey.PageDown),
        0xE010 => Key.named(NamedKey.End),
        0xE011 => Key.named(NamedKey.Home),
        0xE012 => Key.named(NamedKey.ArrowLeft),
        0xE013 => Key.named(NamedKey.ArrowUp),
        0xE014 => Key.named(NamedKey.ArrowRight),
        0xE015 => Key.named(NamedKey.ArrowDown),
        0xE016 => Key.named(NamedKey.Insert),
        0xE017 => Key.named(NamedKey.Delete),
        0xE031 => Key.named(NamedKey.F1),
        0xE032 => Key.named(NamedKey.F2),
        0xE033 => Key.named(NamedKey.F3),
        0xE034 => Key.named(NamedKey.F4),
        0xE035 => Key.named(NamedKey.F5),
        0xE036 => Key.named(NamedKey.F6),
        0xE037 => Key.named(NamedKey.F7),
        0xE038 => Key.named(NamedKey.F8),
        0xE039 => Key.named(NamedKey.F9),
        0xE03A => Key.named(NamedKey.F10),
        0xE03B => Key.named(NamedKey.F11),
        0xE03C => Key.named(NamedKey.F12),
        0xE03D => Key.named(NamedKey.Meta),
        0xE040 => Key.named(NamedKey.ZenkakuHankaku),
        0xE050 => Key.named(NamedKey.Shift),
        0xE051 => Key.named(NamedKey.Control),
        0xE052 => Key.named(NamedKey.Alt),
        0xE053 => Key.named(NamedKey.Meta),
        0xE054 => Key.named(NamedKey.PageUp),
        0xE055 => Key.named(NamedKey.PageDown),
        0xE056 => Key.named(NamedKey.End),
        0xE057 => Key.named(NamedKey.Home),
        0xE058 => Key.named(NamedKey.ArrowLeft),
        0xE059 => Key.named(NamedKey.ArrowUp),
        0xE05A => Key.named(NamedKey.ArrowRight),
        0xE05B => Key.named(NamedKey.ArrowDown),
        0xE05C => Key.named(NamedKey.Insert),
        0xE05D => Key.named(NamedKey.Delete),
        0xE00D => Key.character(" "),
        0xE018 => Key.character(";"),
        0xE019 => Key.character("="),
        0xE01A => Key.character("0"),
        0xE01B => Key.character("1"),
        0xE01C => Key.character("2"),
        0xE01D => Key.character("3"),
        0xE01E => Key.character("4"),
        0xE01F => Key.character("5"),
        0xE020 => Key.character("6"),
        0xE021 => Key.character("7"),
        0xE022 => Key.character("8"),
        0xE023 => Key.character("9"),
        0xE024 => Key.character("*"),
        0xE025 => Key.character("+"),
        0xE026 => Key.character(","),
        0xE027 => Key.character("-"),
        0xE028 => Key.character("."),
        0xE029 => Key.character("/"),
        else => Key.character(raw_utf8),
    };
}

/// Return the W3C WebDriver physical `Code` for a raw Unicode codepoint.
pub fn keyCode(raw_key: u21): Code {
    return switch (raw_key) {
        0x0060 => Code.Backquote,
        0x007E => Code.Backquote,
        0x005C => Code.Backslash,
        0x007C => Code.Backslash,
        0xE003 => Code.Backspace,
        0x005B => Code.BracketLeft,
        0x007B => Code.BracketLeft,
        0x005D => Code.BracketRight,
        0x007D => Code.BracketRight,
        0x002C => Code.Comma,
        0x003C => Code.Comma,
        0x0030 => Code.Digit0,
        0x0029 => Code.Digit0,
        0x0031 => Code.Digit1,
        0x0021 => Code.Digit1,
        0x0032 => Code.Digit2,
        0x0040 => Code.Digit2,
        0x0033 => Code.Digit3,
        0x0023 => Code.Digit3,
        0x0034 => Code.Digit4,
        0x0024 => Code.Digit4,
        0x0035 => Code.Digit5,
        0x0025 => Code.Digit5,
        0x0036 => Code.Digit6,
        0x005E => Code.Digit6,
        0x0037 => Code.Digit7,
        0x0026 => Code.Digit7,
        0x0038 => Code.Digit8,
        0x002A => Code.Digit8,
        0x0039 => Code.Digit9,
        0x0028 => Code.Digit9,
        0x003D => Code.Equal,
        0x002B => Code.Equal,
        0x003E => Code.IntlBackslash,
        0x0061 => Code.KeyA,
        0x0041 => Code.KeyA,
        0x0062 => Code.KeyB,
        0x0042 => Code.KeyB,
        0x0063 => Code.KeyC,
        0x0043 => Code.KeyC,
        0x0064 => Code.KeyD,
        0x0044 => Code.KeyD,
        0x0065 => Code.KeyE,
        0x0045 => Code.KeyE,
        0x0066 => Code.KeyF,
        0x0046 => Code.KeyF,
        0x0067 => Code.KeyG,
        0x0047 => Code.KeyG,
        0x0068 => Code.KeyH,
        0x0048 => Code.KeyH,
        0x0069 => Code.KeyI,
        0x0049 => Code.KeyI,
        0x006A => Code.KeyJ,
        0x004A => Code.KeyJ,
        0x006B => Code.KeyK,
        0x004B => Code.KeyK,
        0x006C => Code.KeyL,
        0x004C => Code.KeyL,
        0x006D => Code.KeyM,
        0x004D => Code.KeyM,
        0x006E => Code.KeyN,
        0x004E => Code.KeyN,
        0x006F => Code.KeyO,
        0x004F => Code.KeyO,
        0x0070 => Code.KeyP,
        0x0050 => Code.KeyP,
        0x0071 => Code.KeyQ,
        0x0051 => Code.KeyQ,
        0x0072 => Code.KeyR,
        0x0052 => Code.KeyR,
        0x0073 => Code.KeyS,
        0x0053 => Code.KeyS,
        0x0074 => Code.KeyT,
        0x0054 => Code.KeyT,
        0x0075 => Code.KeyU,
        0x0055 => Code.KeyU,
        0x0076 => Code.KeyV,
        0x0056 => Code.KeyV,
        0x0077 => Code.KeyW,
        0x0057 => Code.KeyW,
        0x0078 => Code.KeyX,
        0x0058 => Code.KeyX,
        0x0079 => Code.KeyY,
        0x0059 => Code.KeyY,
        0x007A => Code.KeyZ,
        0x005A => Code.KeyZ,
        0x002D => Code.Minus,
        0x005F => Code.Minus,
        0x002E => Code.Period,
        0x0027 => Code.Quote,
        0x0022 => Code.Quote,
        0x003B => Code.Semicolon,
        0x003A => Code.Semicolon,
        0x002F => Code.Slash,
        0x003F => Code.Slash,
        0xE00A => Code.AltLeft,
        0xE052 => Code.AltRight,
        0xE009 => Code.ControlLeft,
        0xE051 => Code.ControlRight,
        0xE006 => Code.Enter,
        0xE00B => Code.Pause,
        0xE03D => Code.MetaLeft,
        0xE053 => Code.MetaRight,
        0xE008 => Code.ShiftLeft,
        0xE050 => Code.ShiftRight,
        0x0020 => Code.Space,
        0xE00D => Code.Space,
        0xE004 => Code.Tab,
        0xE017 => Code.Delete,
        0xE010 => Code.End,
        0xE002 => Code.Help,
        0xE011 => Code.Home,
        0xE016 => Code.Insert,
        0xE01E => Code.PageDown,
        0xE00F => Code.PageDown,
        0xE01F => Code.PageUp,
        0xE00E => Code.PageUp,
        0xE015 => Code.ArrowDown,
        0xE012 => Code.ArrowLeft,
        0xE014 => Code.ArrowRight,
        0xE013 => Code.ArrowUp,
        0xE00C => Code.Escape,
        0xE031 => Code.F1,
        0xE032 => Code.F2,
        0xE033 => Code.F3,
        0xE034 => Code.F4,
        0xE035 => Code.F5,
        0xE036 => Code.F6,
        0xE037 => Code.F7,
        0xE038 => Code.F8,
        0xE039 => Code.F9,
        0xE03A => Code.F10,
        0xE03B => Code.F11,
        0xE03C => Code.F12,
        0xE019 => Code.NumpadEqual,
        0xE01A => Code.Numpad0,
        0xE05C => Code.Numpad0,
        0xE01B => Code.Numpad1,
        0xE056 => Code.Numpad1,
        0xE01C => Code.Numpad2,
        0xE05B => Code.Numpad2,
        0xE01D => Code.Numpad3,
        0xE055 => Code.Numpad3,
        0xE058 => Code.Numpad4,
        0xE020 => Code.Numpad6,
        0xE05A => Code.Numpad6,
        0xE021 => Code.Numpad7,
        0xE057 => Code.Numpad7,
        0xE022 => Code.Numpad8,
        0xE059 => Code.Numpad8,
        0xE023 => Code.Numpad9,
        0xE054 => Code.Numpad9,
        0xE025 => Code.NumpadAdd,
        0xE026 => Code.NumpadComma,
        0xE028 => Code.NumpadDecimal,
        0xE05D => Code.NumpadDecimal,
        0xE029 => Code.NumpadDivide,
        0xE007 => Code.NumpadEnter,
        0xE024 => Code.NumpadMultiply,
        0xE027 => Code.NumpadSubtract,
        else => Code.Unidentified,
    };
}

/// Return `true` if `raw_key` requires Shift on a US QWERTY layout (W3C WebDriver shifted character table).
pub fn isShiftedCharacter(raw_key: u21): bool {
    if (raw_key >= 'A' && raw_key <= 'Z') return true;
    return switch (raw_key) {
        '~', '|', '{', '}', '<', ')', '!', '@', '#', '$',
        '%', '^', '&', '*', '(', '+', '>', '_', '"', ':',
        '?', 0xE00D, 0xE05C, 0xE056, 0xE05B, 0xE055, 0xE058, 0xE05A,
        0xE057, 0xE059, 0xE054, 0xE05D => true,
        else => false,
    };
}

/// Return the W3C WebDriver `Location` for a raw Unicode codepoint.
pub fn keyLocation(raw_key: u21): Location {
    if (raw_key >= 0xE007 && raw_key <= 0xE00A) return Location.Left;
    if (raw_key == 0xE03D) return Location.Left;
    if (raw_key >= 0xE050 && raw_key <= 0xE053) return Location.Right;
    if (raw_key >= 0xE01A && raw_key <= 0xE029) return Location.Numpad;
    if (raw_key >= 0xE054 && raw_key <= 0xE05D) return Location.Numpad;
    if (raw_key == 0xE019) return Location.Numpad;
    return Location.Standard;
}

/// Map a logical `Key` to its corresponding `Modifiers` flag if it is a modifier key.
pub fn getModifier(key: Key): Modifiers {
    if (nk := key.asNamed()) {
        return switch (nk) {
            .Alt => Modifiers.ALT,
            .Shift => Modifiers.SHIFT,
            .Control => Modifiers.CONTROL,
            .Meta => Modifiers.META,
            else => Modifiers.EMPTY,
        };
    }
    return Modifiers.EMPTY;
}

/// Event kind emitted by WebDriver `sendKeys`.
pub enum WebDriverEventKind: u8 {
    Keyboard = 0,
    Composition = 1,
}

/// Unified event emitted by WebDriver `sendKeys`.
pub struct WebDriverEvent {
    kind: WebDriverEventKind = WebDriverEventKind.Keyboard,
    keyboard: KeyboardEvent = KeyboardEvent.default(),
    composition: CompositionEvent = CompositionEvent {},

    pub static fn fromKeyboard(ev: KeyboardEvent): WebDriverEvent {
        return WebDriverEvent {
            kind: WebDriverEventKind.Keyboard,
            keyboard: ev,
            composition: CompositionEvent {},
        };
    }

    pub static fn fromComposition(ev: CompositionEvent): WebDriverEvent {
        return WebDriverEvent {
            kind: WebDriverEventKind.Composition,
            keyboard: KeyboardEvent.default(),
            composition: ev,
        };
    }
}

/// Maximum simultaneously held keys tracked by `KeyInputState`.
pub const MAX_PRESSED_KEYS: usize = 64;

/// W3C WebDriver virtual keyboard input state (`KeyInputState`).
pub struct KeyInputState {
    pressed: [MAX_PRESSED_KEYS]u21 = std.mem.zeroes([MAX_PRESSED_KEYS]u21),
    pressed_count: usize = 0,
    alt: bool = false,
    shift: bool = false,
    ctrl: bool = false,
    meta: bool = false,

    pub static fn init(): KeyInputState {
        return KeyInputState {};
    }

    pub fn isPressed(cp: u21): bool {
        for (i of 0.._.pressed_count) {
            if (_.pressed[i] == cp) return true;
        }
        return false;
    }

    fn addPressed(*_, cp: u21): bool {
        if (_.isPressed(cp)) return true;
        if (_.pressed_count < MAX_PRESSED_KEYS) {
            _.pressed[_.pressed_count] = cp;
            _.pressed_count += 1;
        }
        return false;
    }

    fn removePressed(*_, cp: u21): bool {
        for (i of 0.._.pressed_count) {
            if (_.pressed[i] == cp) {
                _.pressed[i] = _.pressed[_.pressed_count - 1];
                _.pressed_count -= 1;
                return true;
            }
        }
        return false;
    }

    pub fn modifiers(): Modifiers {
        let m = Modifiers.EMPTY;
        if (_.alt) m.insert(Modifiers.ALT);
        if (_.shift) m.insert(Modifiers.SHIFT);
        if (_.ctrl) m.insert(Modifiers.CONTROL);
        if (_.meta) m.insert(Modifiers.META);
        return m;
    }

    /// Dispatch a WebDriver `keyDown` action for Unicode codepoint `raw_key`.
    pub fn dispatchKeydown(*_, raw_key: u21, raw_utf8: []const u8): KeyboardEvent {
        const key = normalisedKeyValue(raw_key, raw_utf8);
        const repeat = _.addPressed(raw_key);
        if (nk := key.asNamed()) {
            switch (nk) {
                .Alt => _.alt = true,
                .Shift => _.shift = true,
                .Control => _.ctrl = true,
                .Meta => _.meta = true,
                else => {},
            }
        }
        return KeyboardEvent {
            state: KeyState.Down,
            key: key,
            code: keyCode(raw_key),
            location: keyLocation(raw_key),
            modifiers: _.modifiers(),
            repeat: repeat,
            is_composing: false,
        };
    }

    /// Dispatch a WebDriver `keyUp` action for Unicode codepoint `raw_key`.
    pub fn dispatchKeyup(*_, raw_key: u21, raw_utf8: []const u8): KeyboardEvent? {
        if (!_.removePressed(raw_key)) return null;
        const key = normalisedKeyValue(raw_key, raw_utf8);
        if (nk := key.asNamed()) {
            switch (nk) {
                .Alt => _.alt = false,
                .Shift => _.shift = false,
                .Control => _.ctrl = false,
                .Meta => _.meta = false,
                else => {},
            }
        }
        return KeyboardEvent {
            state: KeyState.Up,
            key: key,
            code: keyCode(raw_key),
            location: keyLocation(raw_key),
            modifiers: _.modifiers(),
            repeat: false,
            is_composing: false,
        };
    }
}

/// W3C WebDriver *Element Send Keys* helper converting a UTF-8 string into keyboard/composition events.
pub fn sendKeys(text: []const u8): Vec<WebDriverEvent> {
    let events = Vec<WebDriverEvent>.init();
    let state = KeyInputState.init();
    let idx: usize = 0;
    while (idx < text.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(text[idx]) catch {
            idx += 1;
            continue;
        };
        if (idx + seq_len > text.len) break;
        const slice = text[idx .. idx + seq_len];
        const cp = std.unicode.utf8Decode(slice) catch {
            idx += seq_len;
            continue;
        };
        idx += seq_len;

        const needs_shift = isShiftedCharacter(cp);
        if (needs_shift && !state.shift) {
            events.push(WebDriverEvent.fromKeyboard(state.dispatchKeydown(0xE008, "")));
        }
        events.push(WebDriverEvent.fromKeyboard(state.dispatchKeydown(cp, slice)));
        if (up_ev := state.dispatchKeyup(cp, slice)) {
            events.push(WebDriverEvent.fromKeyboard(up_ev));
        }
        if (needs_shift && state.shift) {
            if (shift_up := state.dispatchKeyup(0xE008, "")) {
                events.push(WebDriverEvent.fromKeyboard(shift_up));
            }
        }
    }
    return events;
}
