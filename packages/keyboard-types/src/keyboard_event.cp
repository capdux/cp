// keyboard-types/src/keyboard_event.cp — W3C UI Events `KeyboardEvent` struct.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/keyboard_event.rs.

import { Code } from "./code.cp";
import { Key } from "./key.cp";
import { KeyState } from "./key_state.cp";
import { Location } from "./location.cp";
import { Modifiers } from "./modifiers.cp";

/// Keyboard events are issued for all pressed and released keys.
pub struct KeyboardEvent {
    /// Whether the key is pressed or released.
    state: KeyState = KeyState.Down,
    /// Logical key value.
    key: Key = Key.default(),
    /// Physical key position.
    code: Code = Code.Unidentified,
    /// Location for keys with multiple instances on common keyboards.
    location: Location = Location.Standard,
    /// Flags for pressed modifier keys.
    modifiers: Modifiers = Modifiers.EMPTY,
    /// True if the key is currently auto-repeated.
    repeat: bool = false,
    /// Events with this flag should be ignored in a text editor and handled via `CompositionEvent`.
    is_composing: bool = false,

    /// Default empty `KeyboardEvent`.
    pub static fn default(): KeyboardEvent {
        return KeyboardEvent {};
    }

    /// Convenience constructor setting `state = KeyState.Down` and all other fields to defaults.
    pub static fn keyDown(k: Key, c: Code): KeyboardEvent {
        return KeyboardEvent {
            state: KeyState.Down,
            key: k,
            code: c,
            location: Location.Standard,
            modifiers: Modifiers.EMPTY,
            repeat: false,
            is_composing: false,
        };
    }

    /// Convenience constructor setting `state = KeyState.Up` and all other fields to defaults.
    pub static fn keyUp(k: Key, c: Code): KeyboardEvent {
        return KeyboardEvent {
            state: KeyState.Up,
            key: k,
            code: c,
            location: Location.Standard,
            modifiers: Modifiers.EMPTY,
            repeat: false,
            is_composing: false,
        };
    }

    pub fn withModifiers(mods: Modifiers): KeyboardEvent {
        return KeyboardEvent {
            state: _.state,
            key: _.key,
            code: _.code,
            location: _.location,
            modifiers: mods,
            repeat: _.repeat,
            is_composing: _.is_composing,
        };
    }

    pub fn withLocation(loc: Location): KeyboardEvent {
        return KeyboardEvent {
            state: _.state,
            key: _.key,
            code: _.code,
            location: loc,
            modifiers: _.modifiers,
            repeat: _.repeat,
            is_composing: _.is_composing,
        };
    }

    pub fn withRepeat(is_rep: bool): KeyboardEvent {
        return KeyboardEvent {
            state: _.state,
            key: _.key,
            code: _.code,
            location: _.location,
            modifiers: _.modifiers,
            repeat: is_rep,
            is_composing: _.is_composing,
        };
    }

    pub fn withComposing(composing: bool): KeyboardEvent {
        return KeyboardEvent {
            state: _.state,
            key: _.key,
            code: _.code,
            location: _.location,
            modifiers: _.modifiers,
            repeat: _.repeat,
            is_composing: composing,
        };
    }

    pub fn isDown(): bool { return _.state.isDown(); }
    pub fn isUp(): bool { return _.state.isUp(); }

    pub fn eql(other: KeyboardEvent): bool {
        return _.state == other.state &&
            _.key.eql(other.key) &&
            _.code == other.code &&
            _.location == other.location &&
            _.modifiers.eql(other.modifiers) &&
            _.repeat == other.repeat &&
            _.is_composing == other.is_composing;
    }
}
