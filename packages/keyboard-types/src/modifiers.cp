// keyboard-types/src/modifiers.cp — W3C UI Events modifier key bitflags.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/modifiers.rs.

const std = @import("std");

/// Pressed modifier keys (`https://w3c.github.io/uievents-key/#keys-modifier`).
pub struct Modifiers {
    bits: u32 = 0,

    pub const EMPTY: Modifiers = Modifiers { bits: 0 };
    pub const ALT: Modifiers = Modifiers { bits: 0x01 };
    pub const ALT_GRAPH: Modifiers = Modifiers { bits: 0x02 };
    pub const CAPS_LOCK: Modifiers = Modifiers { bits: 0x04 };
    pub const CONTROL: Modifiers = Modifiers { bits: 0x08 };
    pub const FN: Modifiers = Modifiers { bits: 0x10 };
    pub const FN_LOCK: Modifiers = Modifiers { bits: 0x20 };
    pub const META: Modifiers = Modifiers { bits: 0x40 };
    pub const NUM_LOCK: Modifiers = Modifiers { bits: 0x80 };
    pub const SCROLL_LOCK: Modifiers = Modifiers { bits: 0x100 };
    pub const SHIFT: Modifiers = Modifiers { bits: 0x200 };
    pub const SYMBOL: Modifiers = Modifiers { bits: 0x400 };
    pub const SYMBOL_LOCK: Modifiers = Modifiers { bits: 0x800 };
    pub const HYPER: Modifiers = Modifiers { bits: 0x1000 };
    pub const SUPER: Modifiers = Modifiers { bits: 0x2000 };

    pub const ALL_BITS: u32 = 0x3FFF;

    pub static fn empty(): Modifiers { return Modifiers { bits: 0 }; }
    pub static fn default(): Modifiers { return Modifiers { bits: 0 }; }
    pub static fn fromBits(raw: u32): Modifiers { return Modifiers { bits: raw & ALL_BITS }; }

    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: Modifiers): bool { return (_.bits & other.bits) == other.bits; }
    pub fn intersects(other: Modifiers): bool { return (_.bits & other.bits) != 0; }
    pub fn unionWith(other: Modifiers): Modifiers { return Modifiers { bits: _.bits | other.bits }; }
    pub fn intersect(other: Modifiers): Modifiers { return Modifiers { bits: _.bits & other.bits }; }
    pub fn difference(other: Modifiers): Modifiers { return Modifiers { bits: _.bits & ~other.bits }; }
    pub fn insert(*_, other: Modifiers) { _.bits |= other.bits; }
    pub fn remove(*_, other: Modifiers) { _.bits &= ~other.bits; }
    pub fn toggle(*_, other: Modifiers) { _.bits ^= other.bits; }
    pub fn eql(other: Modifiers): bool { return _.bits == other.bits; }

    /// Return `true` if a shift key is pressed.
    pub fn shift(): bool { return _.contains(Modifiers.SHIFT); }

    /// Return `true` if a control key is pressed.
    pub fn ctrl(): bool { return _.contains(Modifiers.CONTROL); }

    /// Return `true` if an alt key is pressed.
    pub fn alt(): bool { return _.contains(Modifiers.ALT); }

    /// Return `true` if a meta key is pressed.
    pub fn meta(): bool { return _.contains(Modifiers.META); }

    /// Return `true` if CapsLock is active.
    pub fn capsLock(): bool { return _.contains(Modifiers.CAPS_LOCK); }

    /// Return `true` if NumLock is active.
    pub fn numLock(): bool { return _.contains(Modifiers.NUM_LOCK); }

    /// Return `true` if AltGraph is active.
    pub fn altGraph(): bool { return _.contains(Modifiers.ALT_GRAPH); }

    /// Restrict modifiers to the 4 primary shortcut modifiers (`SHIFT | CONTROL | ALT | META`).
    pub fn shortcutMask(): Modifiers {
        const mask = Modifiers.SHIFT.bits | Modifiers.CONTROL.bits | Modifiers.ALT.bits | Modifiers.META.bits;
        return Modifiers { bits: _.bits & mask };
    }

    /// Helper to append a modifier label with `+` separator.
    fn appendModLabel(buf: []u8, pos: *usize, active: bool, label: []const u8) {
        * = _;
        if (!active) return;
        if (pos.* > 0 && pos.* < buf.len) {
            buf[pos.*] = '+';
            pos.* += 1;
        }
        if (pos.* + label.len <= buf.len) {
            @memcpy(buf[pos.* .. pos.* + label.len], label);
            pos.* += label.len;
        }
    }

    /// Format active modifiers as `"Ctrl+Shift+Alt+Meta"` into `buf`.
    pub fn formatInto(buf: []u8): []const u8 {
        let pos: usize = 0;
        _.appendModLabel(buf, &pos, _.contains(Modifiers.CONTROL), "Ctrl");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.ALT), "Alt");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.SHIFT), "Shift");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.META), "Meta");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.ALT_GRAPH), "AltGraph");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.CAPS_LOCK), "CapsLock");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.NUM_LOCK), "NumLock");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.SCROLL_LOCK), "ScrollLock");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.FN), "Fn");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.SYMBOL), "Symbol");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.HYPER), "Hyper");
        _.appendModLabel(buf, &pos, _.contains(Modifiers.SUPER), "Super");
        return buf[0..pos];
    }
}
