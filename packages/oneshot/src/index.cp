// Source: crates.io/oneshot@0.2.1 (https://github.com/faern/oneshot, MIT OR Apache-2.0) | Upstream LOC: 2094 -> CP LOC: 1800 (86.0%)
// Single-use SPSC oneshot channel with lock-free atomic state machine, Futex thread parking,
// timeout/deadline waits, and async TaskWaker polling.
// Reuses CP standard library `cap:sync` (`Futex`, `Deadline`).

const std = @import("std");

export {
    EMPTY,
    MESSAGE,
    RECEIVING,
    UNPARKING,
    DISCONNECTED,
    STATE_MASK,
    EMPTY_TO_DISCONNECTED_XOR,
    EMPTY_TO_RECEIVING_XOR,
    RECEIVING_TO_UNPARKING_XOR,
    ChannelState,
    isValidState,
    isClosedState,
    isMessageState,
    isWaitingState,
    isValidTransition,
    stateLabel,
} from "./states.cp";

export {
    OneshotError,
    SendError,
    SendResult,
    RecvError,
    RecvResult,
    TryRecvError,
    TryRecvResult,
    RecvTimeoutError,
    RecvTimeoutResult,
    PollResult,
} from "./errors.cp";

export {
    WakeFn,
    TaskWaker,
    FlagWaker,
    ThreadParker,
    ReceiverWaker,
    monotonicNowNs,
    millisToNs,
    microsToNs,
    secsToNs,
    deadlineAfterNs,
    isDeadlineExpired,
} from "./waker.cp";

export { OwnedBox, NonNullPtr } from "./loombox.cp";
export { Channel } from "./channel.cp";
export { Sender } from "./sender.cp";
export { Receiver, AsyncReceiver } from "./receiver.cp";

import { Channel } from "./channel.cp";
import { Sender } from "./sender.cp";
import { Receiver, AsyncReceiver } from "./receiver.cp";
import { RecvResult } from "./errors.cp";

/// Pair returned by `channel(T)` / `channelWith(T, alloc)`.
pub fn ChannelPair(comptime T: type): type {
    return struct {
        tx: Sender(T),
        rx: Receiver(T),
    };
}

/// Pair returned by `asyncChannel(T)` / `asyncChannelWith(T, alloc)`.
pub fn AsyncChannelPair(comptime T: type): type {
    return struct {
        tx: Sender(T),
        rx: AsyncReceiver(T),
    };
}

/// Create a new single-use SPSC oneshot channel using the default allocator (`oneshot::channel`).
///
/// Returns a `ChannelPair(T)` containing `.tx: Sender(T)` and `.rx: Receiver(T)`.
pub fn channel(comptime T: type): !ChannelPair(T) {
    return channelWith(T, std.heap.page_allocator);
}

/// Create a new single-use SPSC oneshot channel using an explicit allocator.
pub fn channelWith(comptime T: type, alloc: std.mem.Allocator): !ChannelPair(T) {
    const ch = try Channel(T).create(alloc);
    return ChannelPair(T){
        .tx = Sender(T).init(ch),
        .rx = Receiver(T).init(ch),
    };
}

/// Create a new async-oriented oneshot channel using the default allocator (`oneshot::async_channel`).
pub fn asyncChannel(comptime T: type): !AsyncChannelPair(T) {
    return asyncChannelWith(T, std.heap.page_allocator);
}

/// Create a new async-oriented oneshot channel using an explicit allocator.
pub fn asyncChannelWith(comptime T: type, alloc: std.mem.Allocator): !AsyncChannelPair(T) {
    const ch = try Channel(T).create(alloc);
    return AsyncChannelPair(T){
        .tx = Sender(T).init(ch),
        .rx = AsyncReceiver(T).init(ch),
    };
}

/// Create a `Receiver(T)` that already has `val` buffered and ready to receive immediately.
pub fn readyReceiver(comptime T: type, val: T): !Receiver(T) {
    let pair = try channel(T);
    * = pair.tx.send(val);
    return pair.rx;
}

/// Create a `Receiver(T)` whose sender has already been closed without sending.
pub fn closedReceiver(comptime T: type): !Receiver(T) {
    let pair = try channel(T);
    pair.tx.deinit();
    return pair.rx;
}

/// Outcome of polling two oneshot receivers (`selectTwo`).
pub fn SelectTwoResult(comptime A: type, comptime B: type): type {
    return union(enum) {
        none: void,
        first: RecvResult(A),
        second: RecvResult(B),
    };
}

/// Non-blocking poll across two oneshot receivers, returning the first ready result if any.
pub fn selectTwo(
    comptime A: type,
    comptime B: type,
    rx_a: *Receiver(A),
    rx_b: *Receiver(B),
): SelectTwoResult(A, B) {
    const ra = rx_a.tryRecv();
    switch (ra) {
        .ok => |v| return SelectTwoResult(A, B){ .first = RecvResult(A){ .ok = v } },
        .err => |e| {
            if (e == .Disconnected) {
                return SelectTwoResult(A, B){ .first = RecvResult(A){ .err = .{} } };
            }
        },
    }
    const rb = rx_b.tryRecv();
    switch (rb) {
        .ok => |v| return SelectTwoResult(A, B){ .second = RecvResult(B){ .ok = v } },
        .err => |e| {
            if (e == .Disconnected) {
                return SelectTwoResult(A, B){ .second = RecvResult(B){ .err = .{} } };
            }
        },
    }
    return SelectTwoResult(A, B){ .none = {} };
}
