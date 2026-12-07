// packages/oneshot/src/channel.cp
// Internal shared heap-allocated Channel(T) state machine matching crates.io/oneshot@0.2.1.
//
// Coordinates SPSC message transfer between `Sender(T)` and `Receiver(T)`/`AsyncReceiver(T)`
// using a single atomic state word (`EMPTY`, `MESSAGE`, `RECEIVING`, `UNPARKING`, `DISCONNECTED`),
// an optional payload slot, and a `ReceiverWaker` slot for Futex thread parking or async task wakeups.

const std = @import("std");
import {
    EMPTY,
    MESSAGE,
    RECEIVING,
    UNPARKING,
    DISCONNECTED,
    ChannelState,
} from "./states.cp";
import {
    RecvError,
    RecvResult,
    PollResult,
} from "./errors.cp";
import {
    ReceiverWaker,
    TaskWaker,
    ThreadParker,
} from "./waker.cp";

/// Heap-allocated shared oneshot channel core (`oneshot::channel::Channel<T>`).
///
/// Allocated once when `channel(T)` is created and freed by whichever endpoint observes
/// `DISCONNECTED` (or frees the channel after extracting the message).
pub fn Channel(comptime T: type): type {
    return struct {
        const Self = @This();

        /// Atomic channel state word: EMPTY | MESSAGE | RECEIVING | UNPARKING | DISCONNECTED.
        state: std.atomic.Value(u32),

        /// Single-slot message storage (written at most once by Sender, read at most once by Receiver).
        has_val: bool,
        payload: T,

        /// Waker registered while the receiver is in `RECEIVING` state.
        waker: ReceiverWaker,

        /// Embedded thread parker for synchronous `recv` / `recvTimeout` / `recvDeadline` waits.
        parker: ThreadParker,

        /// Allocator used to allocate and free this `Channel(T)` instance.
        alloc: std.mem.Allocator,

        /// Allocate and initialize a new `Channel(T)` in the `EMPTY` state on the heap.
        pub static fn create(alloc: std.mem.Allocator): !*Self {
            let ch = try alloc.create(Self);
            ch.* = Self{
                .state = std.atomic.Value(u32).init(EMPTY),
                .has_val = false,
                .payload = undefined,
                .waker = ReceiverWaker.empty(),
                .parker = ThreadParker.init(),
                .alloc = alloc,
            };
            return ch;
        }

        /// Deallocate a heap-allocated `Channel(T)` once exclusive ownership is guaranteed.
        pub static fn destroy(ch: *Self) {
            const alloc = ch.alloc;
            alloc.destroy(ch);
        }

        /// Load the current raw state with the specified memory ordering.
        pub fn loadState(ordering: std.builtin.AtomicOrder): u32 {
            return _.state.load(ordering);
        }

        /// Load the current state as a typed `ChannelState` (acquire ordering).
        pub fn currentState(): ChannelState {
            return ChannelState.fromRaw(_.state.load(.acquire));
        }

        /// Write the message into the channel payload slot.
        /// Caller must hold exclusive write access (before publishing `MESSAGE`).
        pub fn writeMessage(*_, val: T) {
            _.payload = val;
            _.has_val = true;
        }

        /// Read and consume the message from the payload slot.
        /// Caller must have synchronized via an acquire load/exchange observing `MESSAGE`.
        pub fn takeMessage(*_): T {
            const val = _.payload;
            _.has_val = false;
            return val;
        }

        /// Borrow a read-only pointer to the stored message (when `has_val` is true).
        pub fn peekMessage(): *const T {
            return &_.payload;
        }

        /// Clear the message slot without returning it (called when dropping an unread message).
        pub fn dropMessage(*_) {
            _.has_val = false;
        }

        /// Store a `ReceiverWaker` before publishing the `RECEIVING` state.
        pub fn writeWaker(*_, w: ReceiverWaker) {
            _.waker = w;
        }

        /// Take and clear the stored `ReceiverWaker` (exclusive access during `UNPARKING`).
        pub fn takeWaker(*_): ReceiverWaker {
            const w = _.waker;
            _.waker = ReceiverWaker.empty();
            return w;
        }

        /// Clear any stored waker without invoking it.
        pub fn dropWaker(*_) {
            _.waker = ReceiverWaker.empty();
        }

        /// Prepare the embedded `ThreadParker` and register it as the channel waker.
        pub fn installThreadWaker(*_) {
            _.parker.reset();
            _.waker = ReceiverWaker.fromThread(&_.parker);
        }

        /// Spin briefly while the sender is in the transient `UNPARKING` state, waiting
        /// until the sender finishes transitioning to `MESSAGE` or `DISCONNECTED`.
        pub fn waitForUnparkFinish(*_): u32 {
            let st = _.state.load(.acquire);
            let spins: u32 = 0;
            while (st == UNPARKING) {
                std.atomic.spinLoopHint();
                spins += 1;
                if (spins >= 64) {
                    std.Thread.yield() catch {};
                    spins = 0;
                }
                st = _.state.load(.acquire);
            }
            return st;
        }

        /// Attempt an async-style poll with a `TaskWaker` (mirrors `Channel::poll`).
        ///
        /// Transitions `EMPTY -> RECEIVING` after installing `task_waker`, or replaces an
        /// existing waker if already in `RECEIVING`. Returns `.ready(.ok(val))` if a message
        /// arrived, `.ready(.err(RecvError))` if the sender disconnected, or `.pending` if
        /// still waiting.
        pub fn pollWithWaker(*_, task_waker: TaskWaker): PollResult(T) {
            const state = _.state.load(.acquire);
            if (state == MESSAGE) {
                const val = _.takeMessage();
                _.state.store(DISCONNECTED, .release);
                return PollResult(T){ .ready = RecvResult(T){ .ok = val } };
            }
            if (state == DISCONNECTED) {
                return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
            }

            if (state == EMPTY) {
                _.writeWaker(ReceiverWaker.fromTask(task_waker));
                const prev = _.state.cmpxchgStrong(EMPTY, RECEIVING, .acq_rel, .acquire);
                if (prev == null) {
                    return PollResult(T){ .pending = {} };
                }
                // State changed while we were installing the waker!
                _.dropWaker();
                const observed = prev.?;
                if (observed == MESSAGE) {
                    const val = _.takeMessage();
                    _.state.store(DISCONNECTED, .release);
                    return PollResult(T){ .ready = RecvResult(T){ .ok = val } };
                }
                if (observed == DISCONNECTED) {
                    return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
                }
                return PollResult(T){ .pending = {} };
            }

            if (state == RECEIVING) {
                // Temporarily pull state back to EMPTY to safely update the waker slot.
                const prev = _.state.cmpxchgStrong(RECEIVING, EMPTY, .acq_rel, .acquire);
                if (prev == null) {
                    _.writeWaker(ReceiverWaker.fromTask(task_waker));
                    const prev2 = _.state.cmpxchgStrong(EMPTY, RECEIVING, .acq_rel, .acquire);
                    if (prev2 == null) {
                        return PollResult(T){ .pending = {} };
                    }
                    _.dropWaker();
                    const obs2 = prev2.?;
                    if (obs2 == MESSAGE) {
                        const val = _.takeMessage();
                        _.state.store(DISCONNECTED, .release);
                        return PollResult(T){ .ready = RecvResult(T){ .ok = val } };
                    }
                    return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
                }
                const observed = prev.?;
                if (observed == UNPARKING) {
                    const final_st = _.waitForUnparkFinish();
                    if (final_st == MESSAGE) {
                        const val = _.takeMessage();
                        _.state.store(DISCONNECTED, .release);
                        return PollResult(T){ .ready = RecvResult(T){ .ok = val } };
                    }
                    return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
                }
                if (observed == MESSAGE) {
                    const val = _.takeMessage();
                    _.state.store(DISCONNECTED, .release);
                    return PollResult(T){ .ready = RecvResult(T){ .ok = val } };
                }
                if (observed == DISCONNECTED) {
                    return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
                }
                return PollResult(T){ .pending = {} };
            }

            if (state == UNPARKING) {
                const final_st = _.waitForUnparkFinish();
                if (final_st == MESSAGE) {
                    const val = _.takeMessage();
                    _.state.store(DISCONNECTED, .release);
                    return PollResult(T){ .ready = RecvResult(T){ .ok = val } };
                }
                return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
            }

            return PollResult(T){ .ready = RecvResult(T){ .err = RecvError.init() } };
        }

        /// Cancel an active `RECEIVING` wait (used on timeout or receiver drop).
        /// Returns the final observed state:
        /// - `EMPTY` if cancellation succeeded before the sender acted
        /// - `MESSAGE` if the sender delivered a message during cancellation
        /// - `DISCONNECTED` if the sender disconnected during cancellation
        pub fn cancelReceiving(*_): u32 {
            const prev = _.state.cmpxchgStrong(RECEIVING, EMPTY, .acq_rel, .acquire);
            if (prev == null) {
                _.dropWaker();
                return EMPTY;
            }
            const observed = prev.?;
            if (observed == UNPARKING) {
                return _.waitForUnparkFinish();
            }
            return observed;
        }
    };
}
