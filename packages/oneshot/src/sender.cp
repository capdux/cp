// packages/oneshot/src/sender.cp
// Sending half of a single-use SPSC oneshot channel matching crates.io/oneshot@0.2.1.

const std = @import("std");
import {
    EMPTY,
    MESSAGE,
    RECEIVING,
    UNPARKING,
    DISCONNECTED,
} from "./states.cp";
import {
    SendError,
    SendResult,
} from "./errors.cp";
import { Channel } from "./channel.cp";

/// The sending half of a oneshot channel (`oneshot::Sender<T>`).
///
/// Can be used at most once to send a single value to the corresponding `Receiver(T)`
/// or `AsyncReceiver(T)`. Dropping/calling `deinit()` without sending marks the channel
/// as `DISCONNECTED` and unparks any waiting receiver.
pub fn Sender(comptime T: type): type {
    return struct {
        const Self = @This();
        const Chan = Channel(T);

        /// Pointer to the shared channel core, or null once consumed/dropped.
        ch: (*Chan)?,

        /// Construct a `Sender(T)` wrapping an allocated `Channel(T)`.
        pub static fn init(ch: *Chan): Self {
            return Self{ .ch = ch };
        }

        /// Send `val` through the oneshot channel (`Sender::send`).
        ///
        /// Consumes the `Sender` (subsequent calls to `deinit()` become a no-op).
        /// - If the receiver is still alive, stores `val`, publishes `MESSAGE`, unparks
        ///   any waiting receiver, and returns `.ok`.
        /// - If the receiver has already been dropped (`DISCONNECTED`), frees the shared
        ///   channel and returns `.err(SendError(T))` containing `val`.
        pub fn send(*_, val: T): SendResult(T) {
            const ch = _.ch orelse {
                return SendResult(T){ .err = SendError(T).init(val) };
            };
            _.ch = null;

            // Fast check if receiver already dropped before we write payload.
            const initial = ch.state.load(.acquire);
            if (initial == DISCONNECTED) {
                Chan.destroy(ch);
                return SendResult(T){ .err = SendError(T).init(val) };
            }

            // Write the message into the channel slot before publishing MESSAGE.
            ch.writeMessage(val);

            // Atomically publish MESSAGE or claim UNPARKING if receiver is parked.
            while (true) {
                const cur = ch.state.load(.acquire);
                if (cur == EMPTY) {
                    if (ch.state.cmpxchgWeak(EMPTY, MESSAGE, .acq_rel, .acquire) == null) {
                        return SendResult(T){ .ok = {} };
                    }
                    continue;
                }
                if (cur == RECEIVING) {
                    if (ch.state.cmpxchgWeak(RECEIVING, UNPARKING, .acq_rel, .acquire) == null) {
                        // Exclusive access to waker while in UNPARKING.
                        const w = ch.takeWaker();
                        // Publish MESSAGE before unparking so receiver sees MESSAGE immediately.
                        ch.state.store(MESSAGE, .release);
                        w.unpark();
                        return SendResult(T){ .ok = {} };
                    }
                    continue;
                }
                if (cur == DISCONNECTED) {
                    // Receiver dropped concurrently: reclaim message and destroy channel.
                    const rejected = ch.takeMessage();
                    Chan.destroy(ch);
                    return SendResult(T){ .err = SendError(T).init(rejected) };
                }
                // Unexpected transient state; spin briefly.
                std.atomic.spinLoopHint();
            }
        }

        /// Convenience helper that sends `val` and returns `true` on success, `false` if closed.
        pub fn trySend(*_, val: T): bool {
            let res = _.send(val);
            return res.isOk();
        }

        /// Return `true` if the corresponding `Receiver` has already been closed/dropped,
        /// or if this `Sender` has already been consumed (`Sender::is_closed`).
        pub fn isClosed(): bool {
            const ch = _.ch orelse return true;
            return ch.state.load(.acquire) == DISCONNECTED;
        }

        /// Return `true` if this `Sender` still owns an active channel endpoint.
        pub fn isActive(): bool {
            return _.ch != null;
        }

        /// Consume this `Sender` and return an opaque raw pointer (`Sender::into_raw`).
        /// The caller becomes responsible for restoring it via `Sender.fromRaw` to avoid leaks.
        pub fn intoRaw(*_): (*anyopaque)? {
            const ch = _.ch orelse return null;
            _.ch = null;
            return unsafe { @ptrCast(ch) };
        }

        /// Reconstruct a `Sender(T)` from a raw pointer previously returned by `intoRaw`
        /// (`Sender::from_raw`).
        pub static fn fromRaw(raw: *anyopaque): Self {
            const ch: *Chan = unsafe { @ptrCast(@alignCast(raw)) };
            return Self{ .ch = ch };
        }

        /// Close/drop the `Sender` without sending a message (`Drop for Sender<T>`).
        ///
        /// If a receiver is waiting (`RECEIVING`), transitions through `UNPARKING -> DISCONNECTED`
        /// and wakes the receiver. If the receiver already dropped (`DISCONNECTED`), frees
        /// the shared `Channel(T)`. Safe to call multiple times (idempotent after `send` or `deinit`).
        pub fn deinit(*_) {
            const ch = _.ch orelse return;
            _.ch = null;

            while (true) {
                const cur = ch.state.load(.acquire);
                if (cur == EMPTY) {
                    if (ch.state.cmpxchgWeak(EMPTY, DISCONNECTED, .acq_rel, .acquire) == null) {
                        // Receiver is still alive and will free the channel when it drops.
                        return;
                    }
                    continue;
                }
                if (cur == RECEIVING) {
                    if (ch.state.cmpxchgWeak(RECEIVING, UNPARKING, .acq_rel, .acquire) == null) {
                        const w = ch.takeWaker();
                        ch.state.store(DISCONNECTED, .release);
                        w.unpark();
                        // Receiver is still alive and will free the channel after waking.
                        return;
                    }
                    continue;
                }
                if (cur == DISCONNECTED) {
                    // Receiver already disconnected first: we are the last owner, so free!
                    Chan.destroy(ch);
                    return;
                }
                std.atomic.spinLoopHint();
            }
        }
    };
}
