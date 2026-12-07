// keyboard-types/src/shortcuts.cp — Keyboard Shortcut descriptor, parser, and ShortcutMatcher<T>.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/shortcuts.rs.

import { Key } from "./key.cp";
import { NamedKey } from "./named_key.cp";
import { KeyState } from "./key_state.cp";
import { Modifiers } from "./modifiers.cp";
import { KeyboardEvent } from "./keyboard_event.cp";

const std = @import("std");

/// Declarative keyboard shortcut pairing normalized `Modifiers` (`SHIFT | CONTROL | ALT | META`) and a `Key`.
pub struct Shortcut {
    modifiers: Modifiers = Modifiers.EMPTY,
    key: Key = Key.default(),

    pub static fn init(mods: Modifiers, k: Key): Shortcut {
        return Shortcut {
            modifiers: mods.shortcutMask(),
            key: k,
        };
    }

    pub static fn named(mods: Modifiers, nk: NamedKey): Shortcut {
        return Shortcut.init(mods, Key.named(nk));
    }

    pub static fn charKey(mods: Modifiers, ch: []const u8): Shortcut {
        return Shortcut.init(mods, Key.character(ch));
    }

    /// Return `true` if `event` matches this shortcut (case-insensitive for ASCII letters).
    pub fn matchesEvent(ev: KeyboardEvent): bool {
        return _.matches(ev.modifiers, ev.key);
    }

    /// Return `true` if `(mods, k)` matches this shortcut.
    pub fn matches(mods: Modifiers, k: Key): bool {
        return mods.shortcutMask().eql(_.modifiers) && _.key.eqlIgnoreAsciiCase(k);
    }

    pub fn eql(other: Shortcut): bool {
        return _.modifiers.eql(other.modifiers) && _.key.eqlIgnoreAsciiCase(other.key);
    }

    /// Parse a human-readable shortcut string such as `"Ctrl+Shift+C"`, `"Meta+Q"`, `"Alt+Enter"`.
    pub static fn parse(spec: []const u8): Shortcut? {
        const trimmed = std.mem.trim(u8, spec, " \t\r\n");
        if (trimmed.len == 0) return null;

        let mods = Modifiers.EMPTY;
        let last_key: ([]const u8)? = null;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= trimmed.len) {
            if (i == trimmed.len || trimmed[i] == '+') {
                const tok = std.mem.trim(u8, trimmed[start..i], " \t");
                if (tok.len > 0) {
                    if (std.ascii.eqlIgnoreCase(tok, "ctrl") || std.ascii.eqlIgnoreCase(tok, "control")) {
                        mods.insert(Modifiers.CONTROL);
                    } else if (std.ascii.eqlIgnoreCase(tok, "shift")) {
                        mods.insert(Modifiers.SHIFT);
                    } else if (std.ascii.eqlIgnoreCase(tok, "alt") || std.ascii.eqlIgnoreCase(tok, "option")) {
                        mods.insert(Modifiers.ALT);
                    } else if (std.ascii.eqlIgnoreCase(tok, "meta") || std.ascii.eqlIgnoreCase(tok, "cmd") || std.ascii.eqlIgnoreCase(tok, "super")) {
                        mods.insert(Modifiers.META);
                    } else {
                        last_key = tok;
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        const key_tok = last_key orelse return null;
        return Shortcut.init(mods, Key.fromStr(key_tok));
    }

    /// Format this shortcut into `buf` (e.g. `"Ctrl+Shift+C"`).
    pub fn formatInto(buf: []u8): []const u8 {
        let pos: usize = 0;
        if (!_.modifiers.isEmpty()) {
            const mstr = _.modifiers.formatInto(buf);
            pos = mstr.len;
            if (pos < buf.len) {
                buf[pos] = '+';
                pos += 1;
            }
        }
        const kstr = _.key.toStr();
        const take = if (pos + kstr.len <= buf.len) kstr.len else (buf.len -| pos);
        if (take > 0) {
            @memcpy(buf[pos .. pos + take], kstr[0..take]);
            pos += take;
        }
        return buf[0..pos];
    }
}

/// Match keyboard shortcuts in priority order and produce an action result `T`.
/// Mirrors `keyboard_types::ShortcutMatcher<T>`.
pub struct ShortcutMatcher<T> {
    state: KeyState = KeyState.Down,
    key: Key = Key.default(),
    modifiers: Modifiers = Modifiers.EMPTY,
    matched: bool = false,
    value: T? = null,

    /// Create a new shortcut matcher from `(state, key, modifiers)`.
    pub static fn init(st: KeyState, k: Key, mods: Modifiers): ShortcutMatcher<T> {
        return ShortcutMatcher<T> {
            state: st,
            key: k,
            modifiers: mods.shortcutMask(),
            matched: false,
            value: null,
        };
    }

    /// Create a new shortcut matcher from a `KeyboardEvent`.
    pub static fn fromEvent(ev: KeyboardEvent): ShortcutMatcher<T> {
        return ShortcutMatcher<T>.init(ev.state, ev.key, ev.modifiers);
    }

    /// Test a keyboard shortcut `(mods, k)` and assign `action_val` on `KeyState.Down`.
    /// Also consumes `KeyState.Up` so release events are not forwarded to `otherwise`.
    pub fn shortcut(*_, mods: Modifiers, k: Key, action_val: T): *ShortcutMatcher<T> {
        if (_.matched) return _;
        if (mods.shortcutMask().eql(_.modifiers) && k.eqlIgnoreAsciiCase(_.key)) {
            if (_.state.isDown()) {
                _.value = action_val;
            }
            _.matched = true;
        }
        return _;
    }

    /// Test a shortcut only if `enabled` is `true` (e.g. platform-specific shortcuts).
    pub fn optionalShortcut(*_, enabled: bool, mods: Modifiers, k: Key, action_val: T): *ShortcutMatcher<T> {
        if (!enabled) return _;
        return _.shortcut(mods, k, action_val);
    }

    /// Test a pre-constructed `Shortcut`.
    pub fn matchShortcut(*_, sc: Shortcut, action_val: T): *ShortcutMatcher<T> {
        return _.shortcut(sc.modifiers, sc.key, action_val);
    }

    /// Return `true` if any shortcut matched (either `Down` or `Up`).
    pub fn isMatched(): bool {
        return _.matched;
    }

    /// Return the matched action value (present only on `KeyState.Down`).
    pub fn result(): T? {
        return _.value;
    }

    /// Return the matched action value, or `fallback` if no shortcut matched.
    pub fn otherwise(fallback: T): T? {
        if (!_.matched) {
            return fallback;
        }
        return _.value;
    }
}
