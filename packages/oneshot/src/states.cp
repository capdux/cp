// packages/oneshot/src/states.cp
// Atomic channel state constants and transition utilities matching crates.io/oneshot@0.2.1.
//
// State values are stored in a `std.atomic.Value(u32)` (so `cap:sync` Futex can wait/wake directly
// on the state word without an auxiliary mutex). The low 3 bits preserve the exact upstream
// bit-pattern layout (`EMPTY`, `MESSAGE`, `RECEIVING`, `UNPARKING`, `DISCONNECTED`).

/// The initial channel state. Active while both endpoints are still alive, no message has been
/// sent, and the receiver is not currently parked/receiving.
pub const EMPTY: u32 = 0b011;

/// A message has been sent to the channel, and the receiver has not yet read it.
pub const MESSAGE: u32 = 0b100;

/// No message has yet been sent on the channel, and the receiver is currently waiting/receiving.
pub const RECEIVING: u32 = 0b000;

/// The `Sender` observed `RECEIVING` and is currently reading out the waker from the channel
/// to unpark the waiting receiver. During this transient state, the `Sender` has exclusive
/// access to the waker slot.
pub const UNPARKING: u32 = 0b001;

/// The channel has been closed. Either the sender or receiver was dropped, or the single
/// message has already been consumed.
pub const DISCONNECTED: u32 = 0b010;

/// Bitmask covering all valid state values.
pub const STATE_MASK: u32 = 0b111;

/// Structured enum view of the raw atomic state word for debugging and diagnostics.
pub enum ChannelState {
    Empty,
    Message,
    Receiving,
    Unparking,
    Disconnected,
    Unknown,

    /// Convert a raw atomic state value into a typed `ChannelState`.
    pub static fn fromRaw(raw: u32): ChannelState {
        if (raw == EMPTY) return ChannelState.Empty;
        if (raw == MESSAGE) return ChannelState.Message;
        if (raw == RECEIVING) return ChannelState.Receiving;
        if (raw == UNPARKING) return ChannelState.Unparking;
        if (raw == DISCONNECTED) return ChannelState.Disconnected;
        return ChannelState.Unknown;
    }

    /// Convert a typed `ChannelState` back into its raw atomic representation.
    pub fn toRaw(): u32 {
        return switch (_) {
            .Empty => EMPTY,
            .Message => MESSAGE,
            .Receiving => RECEIVING,
            .Unparking => UNPARKING,
            .Disconnected => DISCONNECTED,
            .Unknown => 0xFF,
        };
    }

    /// Return a human-readable state name.
    pub fn name(): string {
        return switch (_) {
            .Empty => "EMPTY",
            .Message => "MESSAGE",
            .Receiving => "RECEIVING",
            .Unparking => "UNPARKING",
            .Disconnected => "DISCONNECTED",
            .Unknown => "UNKNOWN",
        };
    }

    /// True if the state represents an active, open channel with no message yet.
    pub fn isPending(): bool {
        return switch (_) {
            .Empty, .Receiving, .Unparking => true,
            else => false,
        };
    }

    /// True if a message is stored in the channel and ready to be consumed.
    pub fn hasMessage(): bool {
        return _ == ChannelState.Message;
    }

    /// True if the channel is permanently disconnected.
    pub fn isDisconnected(): bool {
        return _ == ChannelState.Disconnected;
    }
}

/// Return true if `raw` is one of the five legal oneshot state values.
pub fn isValidState(raw: u32): bool {
    return raw == EMPTY or
        raw == MESSAGE or
        raw == RECEIVING or
        raw == UNPARKING or
        raw == DISCONNECTED;
}

/// Return true if the state indicates that the opposite half has already disconnected.
pub fn isClosedState(raw: u32): bool {
    return raw == DISCONNECTED;
}

/// Return true if a message is currently buffered in the channel.
pub fn isMessageState(raw: u32): bool {
    return raw == MESSAGE;
}

/// Return true if a receiver is actively parked or being unparked.
pub fn isWaitingState(raw: u32): bool {
    return raw == RECEIVING or raw == UNPARKING;
}

/// Return true if a transition from `from_state` to `to_state` is valid in the oneshot protocol.
pub fn isValidTransition(from_state: u32, to_state: u32): bool {
    if (from_state == EMPTY) {
        return to_state == MESSAGE or to_state == RECEIVING or to_state == DISCONNECTED;
    }
    if (from_state == RECEIVING) {
        return to_state == UNPARKING or to_state == MESSAGE or to_state == DISCONNECTED or to_state == EMPTY;
    }
    if (from_state == UNPARKING) {
        return to_state == MESSAGE or to_state == DISCONNECTED;
    }
    if (from_state == MESSAGE) {
        return to_state == DISCONNECTED;
    }
    return false;
}

/// Format a raw state value into a static string label.
pub fn stateLabel(raw: u32): string {
    return switch (ChannelState.fromRaw(raw)) {
        .Empty => "EMPTY",
        .Message => "MESSAGE",
        .Receiving => "RECEIVING",
        .Unparking => "UNPARKING",
        .Disconnected => "DISCONNECTED",
        .Unknown => "UNKNOWN",
    };
}

/// Compute the bit-flip delta used when transitioning from `EMPTY` to `DISCONNECTED`.
/// Mirrors upstream `EMPTY ^ DISCONNECTED == 0b001`.
pub const EMPTY_TO_DISCONNECTED_XOR: u32 = EMPTY ^ DISCONNECTED;

/// Compute the bit-flip delta used when transitioning from `EMPTY` to `RECEIVING`.
/// Mirrors upstream `EMPTY ^ RECEIVING == 0b011`.
pub const EMPTY_TO_RECEIVING_XOR: u32 = EMPTY ^ RECEIVING;

/// Compute the bit-flip delta used when transitioning from `RECEIVING` to `UNPARKING`.
/// Mirrors upstream `RECEIVING ^ UNPARKING == 0b001`.
pub const RECEIVING_TO_UNPARKING_XOR: u32 = RECEIVING ^ UNPARKING;
