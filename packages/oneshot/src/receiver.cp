// packages/oneshot/src/receiver.cp
// Receiving halves (`Receiver(T)` and `AsyncReceiver(T)`) matching crates.io/oneshot@0.2.1.

const std = @import("std");
import {
    EMPTY,
    MESSAGE,
    RECEIVING,
    UNPARKING,
    DISCONNECTED,
} from "./states.cp";
import {
    RecvError,
    RecvResult,
    TryRecvError,
    TryRecvResult,
    RecvTimeoutError,
    RecvTimeoutResult,
    PollResult,
} from "./errors.cp";
import {
    TaskWaker,
    monotonicNowNs,
    millisToNs,
} from "./waker.cp";
import { Channel } from "./channel.cp";

/// The receiving half of a oneshot channel (`oneshot::Receiver<T>`).
///
/// Supports non-blocking `tryRecv`, blocking `recv` / `recvRef`, timed `recvTimeout` /
/// `recvTimeoutMs` / `recvDeadline`, status inspection (`isClosed`, `hasMessage`),
/// raw pointer conversion (`intoRaw` / `fromRaw`), and conversion into `AsyncReceiver(T)`.
pub fn Receiver(comptime T: type): type {
    return struct {
        const Self = @This();
        const Chan = Channel(T);

        /// Pointer to the shared channel core, or null once consumed/dropped.
        ch: (*Chan)?,

        /// Construct a `Receiver(T)` wrapping an allocated `Channel(T)`.
        pub static fn init(ch: *Chan): Self {
            return Self{ .ch = ch };
        }

        /// Attempt to receive a message without blocking (`Receiver::try_recv`).
        ///
        /// - Returns `.ok(val)` if a message was sent; transitions channel to closed/freed.
        /// - Returns `.err(.Empty)` if the sender is still alive and has not sent yet.
        /// - Returns `.err(.Disconnected)` if the sender was dropped or a message was already consumed.
        pub fn tryRecv(*_): TryRecvResult(T) {
            const ch = _.ch orelse {
                return TryRecvResult(T){ .err = TryRecvError.Disconnected };
            };

            const cur = ch.state.load(.acquire);
            if (cur == MESSAGE) {
                const val = ch.takeMessage();
                _.ch = null;
                // Sender already finished when it published MESSAGE; we are the sole owner.
                Chan.destroy(ch);
                return TryRecvResult(T){ .ok = val };
            }
            if (cur == DISCONNECTED) {
                _.ch = null;
                Chan.destroy(ch);
                return TryRecvResult(T){ .err = TryRecvError.Disconnected };
            }
            return TryRecvResult(T){ .err = TryRecvError.Empty };
        }

        /// Block the current thread until a message is sent or the sender is dropped (`Receiver::recv`).
        ///
        /// Consumes the `Receiver` and frees the shared channel before returning.
        pub fn recv(*_): RecvResult(T) {
            return _.recvRef();
        }

        /// Block the current thread until a message is sent or the sender is dropped (`Receiver::recv_ref`).
        pub fn recvRef(*_): RecvResult(T) {
            const ch = _.ch orelse {
                return RecvResult(T){ .err = RecvError.init() };
            };

            // Fast path: check if already MESSAGE or DISCONNECTED without parking.
            const initial = ch.state.load(.acquire);
            if (initial == MESSAGE) {
                const val = ch.takeMessage();
                _.ch = null;
                Chan.destroy(ch);
                return RecvResult(T){ .ok = val };
            }
            if (initial == DISCONNECTED) {
                _.ch = null;
                Chan.destroy(ch);
                return RecvResult(T){ .err = RecvError.init() };
            }

            // Register our ThreadParker and transition EMPTY -> RECEIVING.
            ch.installThreadWaker();
            const prev = ch.state.cmpxchgStrong(EMPTY, RECEIVING, .acq_rel, .acquire);
            if (prev == null) {
                // Successfully entered RECEIVING; park until sender unparks us.
                ch.parker.park();
                // Ensure sender has finished UNPARKING -> MESSAGE/DISCONNECTED.
                const final_st = ch.waitForUnparkFinish();
                if (final_st == MESSAGE) {
                    const val = ch.takeMessage();
                    _.ch = null;
                    Chan.destroy(ch);
                    return RecvResult(T){ .ok = val };
                }
                _.ch = null;
                Chan.destroy(ch);
                return RecvResult(T){ .err = RecvError.init() };
            }

            // CAS failed: sender transitioned out of EMPTY concurrently.
            ch.dropWaker();
            const observed = prev.?;
            if (observed == MESSAGE) {
                const val = ch.takeMessage();
                _.ch = null;
                Chan.destroy(ch);
                return RecvResult(T){ .ok = val };
            }
            _.ch = null;
            Chan.destroy(ch);
            return RecvResult(T){ .err = RecvError.init() };
        }

        /// Block the current thread for up to `timeout_ns` nanoseconds waiting for a message
        /// (`Receiver::recv_timeout`).
        ///
        /// If the timeout expires before a message arrives, the channel remains open and
        /// the caller may call `tryRecv`, `recv`, or `recvTimeout` again.
        pub fn recvTimeout(*_, timeout_ns: u64): RecvTimeoutResult(T) {
            const now = monotonicNowNs();
            return _.recvDeadline(now +| timeout_ns);
        }

        /// Convenience wrapper accepting timeout in milliseconds.
        pub fn recvTimeoutMs(*_, timeout_ms: u64): RecvTimeoutResult(T) {
            return _.recvTimeout(millisToNs(timeout_ms));
        }

        /// Block the current thread until a message arrives, the sender drops, or the
        /// monotonic `deadline_ns` timestamp is reached (`Receiver::recv_deadline`).
        pub fn recvDeadline(*_, deadline_ns: u64): RecvTimeoutResult(T) {
            const ch = _.ch orelse {
                return RecvTimeoutResult(T){ .err = RecvTimeoutError.Disconnected };
            };

            // Fast path: check immediate state.
            const initial = ch.state.load(.acquire);
            if (initial == MESSAGE) {
                const val = ch.takeMessage();
                _.ch = null;
                Chan.destroy(ch);
                return RecvTimeoutResult(T){ .ok = val };
            }
            if (initial == DISCONNECTED) {
                _.ch = null;
                Chan.destroy(ch);
                return RecvTimeoutResult(T){ .err = RecvTimeoutError.Disconnected };
            }

            const now_ns = monotonicNowNs();
            if (now_ns >= deadline_ns) {
                return RecvTimeoutResult(T){ .err = RecvTimeoutError.Timeout };
            }

            // Register our ThreadParker and transition EMPTY -> RECEIVING.
            ch.installThreadWaker();
            const prev = ch.state.cmpxchgStrong(EMPTY, RECEIVING, .acq_rel, .acquire);
            if (prev == null) {
                const woken = ch.parker.parkDeadline(deadline_ns);
                if (woken) {
                    const final_st = ch.waitForUnparkFinish();
                    if (final_st == MESSAGE) {
                        const val = ch.takeMessage();
                        _.ch = null;
                        Chan.destroy(ch);
                        return RecvTimeoutResult(T){ .ok = val };
                    }
                    _.ch = null;
                    Chan.destroy(ch);
                    return RecvTimeoutResult(T){ .err = RecvTimeoutError.Disconnected };
                }

                // Timed out: attempt to cancel RECEIVING -> EMPTY.
                const after_cancel = ch.cancelReceiving();
                if (after_cancel == EMPTY) {
                    return RecvTimeoutResult(T){ .err = RecvTimeoutError.Timeout };
                }
                if (after_cancel == MESSAGE) {
                    const val = ch.takeMessage();
                    _.ch = null;
                    Chan.destroy(ch);
                    return RecvTimeoutResult(T){ .ok = val };
                }
                _.ch = null;
                Chan.destroy(ch);
                return RecvTimeoutResult(T){ .err = RecvTimeoutError.Disconnected };
            }

            // CAS failed: sender acted concurrently.
            ch.dropWaker();
            const observed = prev.?;
            if (observed == MESSAGE) {
                const val = ch.takeMessage();
                _.ch = null;
                Chan.destroy(ch);
                return RecvTimeoutResult(T){ .ok = val };
            }
            _.ch = null;
            Chan.destroy(ch);
            return RecvTimeoutResult(T){ .err = RecvTimeoutError.Disconnected };
        }

        /// Return `true` if the channel is closed (`Receiver::is_closed`).
        ///
        /// Note: returns `false` if a message is sitting in the channel waiting to be read,
        /// matching upstream `oneshot` semantics.
        pub fn isClosed(): bool {
            const ch = _.ch orelse return true;
            return ch.state.load(.acquire) == DISCONNECTED;
        }

        /// Return `true` if a message has been sent and is ready to be received
        /// (`Receiver::has_message`).
        pub fn hasMessage(): bool {
            const ch = _.ch orelse return false;
            return ch.state.load(.acquire) == MESSAGE;
        }

        /// Return `true` if this `Receiver` still owns an active channel endpoint.
        pub fn isActive(): bool {
            return _.ch != null;
        }

        /// Convert this `Receiver(T)` into an `AsyncReceiver(T)` sharing the same channel.
        pub fn intoAsync(*_): AsyncReceiver(T) {
            const ch = _.ch;
            _.ch = null;
            return AsyncReceiver(T){ .ch = ch };
        }

        /// Consume this `Receiver` and return an opaque raw pointer (`Receiver::into_raw`).
        pub fn intoRaw(*_): (*anyopaque)? {
            const ch = _.ch orelse return null;
            _.ch = null;
            return unsafe { @ptrCast(ch) };
        }

        /// Reconstruct a `Receiver(T)` from a raw pointer previously returned by `intoRaw`
        /// (`Receiver::from_raw`).
        pub static fn fromRaw(raw: *anyopaque): Self {
            const ch: *Chan = unsafe { @ptrCast(@alignCast(raw)) };
            return Self{ .ch = ch };
        }

        /// Drop/close the `Receiver` (`Drop for Receiver<T>`).
        ///
        /// If a message was already sent, drops it and frees the channel. If the sender
        /// already dropped (`DISCONNECTED`), frees the channel. Otherwise transitions
        /// `EMPTY -> DISCONNECTED` so a future `Sender.send` returns `SendError(T)`.
        pub fn deinit(*_) {
            const ch = _.ch orelse return;
            _.ch = null;

            while (true) {
                const cur = ch.state.load(.acquire);
                if (cur == EMPTY) {
                    if (ch.state.cmpxchgWeak(EMPTY, DISCONNECTED, .acq_rel, .acquire) == null) {
                        // Sender is still alive and will free the channel on send/deinit.
                        return;
                    }
                    continue;
                }
                if (cur == RECEIVING) {
                    if (ch.state.cmpxchgWeak(RECEIVING, DISCONNECTED, .acq_rel, .acquire) == null) {
                        ch.dropWaker();
                        return;
                    }
                    continue;
                }
                if (cur == UNPARKING) {
                    const final_st = ch.waitForUnparkFinish();
                    if (final_st == MESSAGE) {
                        ch.dropMessage();
                    }
                    Chan.destroy(ch);
                    return;
                }
                if (cur == MESSAGE) {
                    ch.dropMessage();
                    Chan.destroy(ch);
                    return;
                }
                if (cur == DISCONNECTED) {
                    Chan.destroy(ch);
                    return;
                }
                std.atomic.spinLoopHint();
            }
        }
    };
}

/// Async-oriented receiving half of a oneshot channel (`oneshot::AsyncReceiver<T>`).
///
/// Mirrors upstream `AsyncReceiver<T>` with non-blocking `poll(waker)` registration,
/// `tryRecv`, `isClosed`, `hasMessage`, and safe cancellation on `deinit()`.
pub fn AsyncReceiver(comptime T: type): type {
    return struct {
        const Self = @This();
        const Chan = Channel(T);

        ch: (*Chan)?,

        pub static fn init(ch: *Chan): Self {
            return Self{ .ch = ch };
        }

        /// Poll the channel with a `TaskWaker`. If a message or disconnect is ready,
        /// consumes and frees the channel immediately; otherwise registers `waker` and
        /// returns `.pending`.
        pub fn poll(*_, waker: TaskWaker): PollResult(T) {
            const ch = _.ch orelse {
                return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
            };
            const res = ch.pollWithWaker(waker);
            if (res.isReady()) {
                _.ch = null;
                Chan.destroy(ch);
            }
            return res;
        }

        /// Non-blocking check for a message without registering a waker.
        pub fn tryRecv(*_): TryRecvResult(T) {
            const ch = _.ch orelse {
                return TryRecvResult(T){ .err = TryRecvError.Disconnected };
            };
            const cur = ch.state.load(.acquire);
            if (cur == MESSAGE) {
                const val = ch.takeMessage();
                _.ch = null;
                Chan.destroy(ch);
                return TryRecvResult(T){ .ok = val };
            }
            if (cur == DISCONNECTED) {
                _.ch = null;
                Chan.destroy(ch);
                return TryRecvResult(T){ .err = TryRecvError.Disconnected };
            }
            return TryRecvResult(T){ .err = TryRecvError.Empty };
        }

        /// Return `true` if the sender has closed without sending a message (`AsyncReceiver::is_closed`).
        pub fn isClosed(): bool {
            const ch = _.ch orelse return true;
            return ch.state.load(.acquire) == DISCONNECTED;
        }

        /// Return `true` if a message is buffered and ready to be polled (`AsyncReceiver::has_message`).
        pub fn hasMessage(): bool {
            const ch = _.ch orelse return false;
            return ch.state.load(.acquire) == MESSAGE;
        }

        /// Convert back into a blocking `Receiver(T)`.
        pub fn intoSync(*_): Receiver(T) {
            const ch = _.ch;
            _.ch = null;
            if (c := ch) {
                if (c.state.load(.acquire) == RECEIVING) {
                    * = c.cancelReceiving();
                }
            }
            return Receiver(T){ .ch = ch };
        }

        /// Drop/cancel the `AsyncReceiver` safely, cleaning up any registered waker.
        pub fn deinit(*_) {
            let sync_rx = _.intoSync();
            sync_rx.deinit();
        }
    };
}
