// keyboard-types/src/composition.cp — IME CompositionState and CompositionEvent.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/composition.rs.

const std = @import("std");

/// Describes the state of an IME composition session.
pub enum CompositionState: u8 {
    /// The `compositionstart` event.
    Start = 0,
    /// The `compositionupdate` event.
    Update = 1,
    /// The `compositionend` event.
    End = 2,

    pub static fn default(): CompositionState {
        return CompositionState.Start;
    }

    pub fn domEventName(): []const u8 {
        return switch (_) {
            .Start => "compositionstart",
            .Update => "compositionupdate",
            .End => "compositionend",
        };
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            .Start => "Start",
            .Update => "Update",
            .End => "End",
        };
    }
}

/// Event to expose input methods (IME) to applications (`W3C UI Events CompositionEvent`).
pub struct CompositionEvent {
    /// Describes the event kind (`Start`, `Update`, `End`).
    state: CompositionState = CompositionState.Start,
    /// Current composition text payload.
    data: []const u8 = "",

    pub static fn init(st: CompositionState, text: []const u8): CompositionEvent {
        return CompositionEvent {
            state: st,
            data: text,
        };
    }

    pub static fn start(text: []const u8): CompositionEvent {
        return CompositionEvent { state: CompositionState.Start, data: text };
    }

    pub static fn update(text: []const u8): CompositionEvent {
        return CompositionEvent { state: CompositionState.Update, data: text };
    }

    pub static fn end(text: []const u8): CompositionEvent {
        return CompositionEvent { state: CompositionState.End, data: text };
    }

    pub fn eql(other: CompositionEvent): bool {
        return _.state == other.state && std.mem.eql(u8, _.data, other.data);
    }
}
