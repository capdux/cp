// Source: crates.io/local-channel@0.1.7 (https://github.com/actix/actix-net/tree/main/local-channel, MIT OR Apache-2.0) | Upstream LOC: 241 -> CP LOC: 275 (114.1%)
// Non-thread-safe multi-producer, single-consumer (MPSC), waker-aware FIFO channel.
// Senders and Receivers share an allocated ring buffer via single-threaded reference counting.

const std = @import("std");

pub const ChannelError = error{
    ChannelClosed,
    OutOfMemory,
};

/// Single-threaded waker callback slot, matching `local_waker::LocalWaker`.
pub struct LocalWaker {
    callback: (*const fn (ctx: *anyopaque?) void)?,
    ctx: *anyopaque?,
    woken_count: usize,

    pub static fn init(): LocalWaker {
        return LocalWaker{
            .callback = null,
            .ctx = null,
            .woken_count = 0,
        };
    }

    /// Registers a waker callback to be invoked when a message arrives or the channel closes.
    pub fn register(*_, callback: *const fn (ctx: *anyopaque?) void, ctx: *anyopaque?) {
        _.callback = callback;
        _.ctx = ctx;
    }

    /// Invokes and clears the registered waker, if any.
    pub fn wake(*_) {
        _.woken_count += 1;
        if (cb := _.callback) {
            const c = _.ctx;
            _.callback = null;
            _.ctx = null;
            cb(c);
        }
    }

    /// Returns whether a waker is currently registered.
    pub fn isRegistered(): bool {
        return _.callback != null;
    }

    /// Returns total number of times `wake()` has been triggered.
    pub fn wakeCount(): usize {
        return _.woken_count;
    }
}

/// Instantiates a single-threaded MPSC channel family for element type `T`.
pub fn Mpsc(comptime T: type): type {
    return struct {
        /// Error value returned when sending fails because the receiver was closed or dropped.
        pub struct SendError {
            pub value: T,

            /// Consumes the error and returns the unsent item.
            pub fn intoInner(): T {
                return _.value;
            }

            pub fn description(): []const u8 {
                return "Send failed because receiver has been closed or dropped";
            }
        }

        /// Result of polling the receiver stream (`pollNext`).
        pub const Poll = union(enum) {
            ready_item: T,
            ready_closed: void,
            pending: void,
        };

        /// Result of `trySend`: either `ok` or `failed` carrying the unsent `SendError`.
        pub const TrySendResult = union(enum) {
            ok: void,
            failed: SendError,
        };

        struct Shared {
            allocator: std.mem.Allocator,
            buf: []T,
            head: usize,
            len: usize,
            has_receiver: bool,
            ref_count: usize,
            sender_count: usize,
            blocked_recv: LocalWaker,

            fn pushBack(*_, item: T): !void {
                if (_.len == _.buf.len) {
                    const new_cap: usize = if (_.buf.len == 0) 8 else _.buf.len * 2;
                    let new_buf = try unsafe { _.allocator.alloc(T, new_cap) };
                    for (i of 0.._.len) {
                        new_buf[i] = _.buf[(_.head + i) % _.buf.len];
                    }
                    if (_.buf.len > 0) {
                        unsafe { _.allocator.free(_.buf); }
                    }
                    _.buf = new_buf;
                    _.head = 0;
                }
                const tail = (_.head + _.len) % _.buf.len;
                _.buf[tail] = item;
                _.len += 1;
            }

            fn popFront(*_): T? {
                if (_.len == 0) return null;
                const item = _.buf[_.head];
                _.head = (_.head + 1) % _.buf.len;
                _.len -= 1;
                return item;
            }

            fn release(*_) {
                _.ref_count -= 1;
                if (_.ref_count == 0) {
                    if (_.buf.len > 0) {
                        unsafe { _.allocator.free(_.buf); }
                    }
                    const alloc = _.allocator;
                    unsafe { alloc.destroy(_); }
                }
            }
        }

        /// The transmission end of a local MPSC channel.
        pub struct Sender {
            shared: *Shared,
            active: bool,

            /// Sends `item` along this channel, returning `ChannelClosed` if closed or receiver dropped.
            pub fn send(*_, item: T): !void {
                if (!_.shared.has_receiver) {
                    return ChannelError.ChannelClosed;
                }
                try _.shared.pushBack(item);
                _.shared.blocked_recv.wake();
            }

            /// Sends `item`, returning `SendError` containing `item` if the receiver is closed/dropped.
            pub fn trySend(*_, item: T): !TrySendResult {
                if (!_.shared.has_receiver) {
                    return TrySendResult{ .failed = SendError{ .value = item } };
                }
                try _.shared.pushBack(item);
                _.shared.blocked_recv.wake();
                return TrySendResult.ok;
            }

            /// Closes the channel so no further messages can be sent, while allowing
            /// the receiver to drain already-buffered items.
            pub fn close(*_) {
                _.shared.has_receiver = false;
                _.shared.blocked_recv.wake();
            }

            /// Clones this sender, incrementing the shared reference and sender counts.
            pub fn clone(*_): Sender {
                _.shared.ref_count += 1;
                _.shared.sender_count += 1;
                return Sender{ .shared = _.shared, .active = true };
            }

            /// Returns true if the receiver was dropped or the channel was explicitly closed.
            pub fn isClosed(): bool {
                return !_.shared.has_receiver;
            }

            /// Returns the number of buffered messages currently queued.
            pub fn bufferedLen(): usize {
                return _.shared.len;
            }

            /// Drops this sender handle, waking the receiver if this was the last sender.
            pub fn deinit(*_) {
                if (!_.active) return;
                _.active = false;
                _.shared.sender_count -= 1;
                if (_.shared.has_receiver && _.shared.sender_count == 0) {
                    _.shared.blocked_recv.wake();
                }
                _.shared.release();
            }
        }

        /// The receiving end of a local MPSC channel.
        pub struct Receiver {
            shared: *Shared,
            active: bool,

            /// Receives the next buffered value, or `null` if none is currently available.
            pub fn tryRecv(*_): T? {
                return _.shared.popFront();
            }

            /// Polls the channel stream: returns `ready_item`, `ready_closed` (when empty and
            /// closed or all senders dropped), or `pending` (registering optional waker).
            pub fn pollNext(*_, waker_cb: (*const fn (ctx: *anyopaque?) void)?, waker_ctx: *anyopaque?): Poll {
                if (msg := _.shared.popFront()) {
                    return Poll{ .ready_item = msg };
                }
                if (!_.shared.has_receiver || _.shared.sender_count == 0) {
                    return Poll.ready_closed;
                }
                if (cb := waker_cb) {
                    _.shared.blocked_recv.register(cb, waker_ctx);
                }
                return Poll.pending;
            }

            /// Creates an associated `Sender`. Works even after all previous senders were dropped,
            /// but does not reopen an explicitly closed channel.
            pub fn sender(*_): Sender {
                _.shared.ref_count += 1;
                _.shared.sender_count += 1;
                return Sender{ .shared = _.shared, .active = true };
            }

            /// Returns true if the channel is explicitly closed or all senders have been dropped.
            pub fn isClosed(): bool {
                return !_.shared.has_receiver || _.shared.sender_count == 0;
            }

            /// Returns the number of buffered messages waiting to be received.
            pub fn bufferedLen(): usize {
                return _.shared.len;
            }

            /// Returns how many times the internal waker has been triggered.
            pub fn wakeCount(): usize {
                return _.shared.blocked_recv.wakeCount();
            }

            /// Drops the receiver, clearing buffered items and marking the channel closed.
            pub fn deinit(*_) {
                if (!_.active) return;
                _.active = false;
                _.shared.len = 0;
                _.shared.head = 0;
                _.shared.has_receiver = false;
                _.shared.release();
            }
        }

        pub struct ChannelPair {
            pub sender: Sender,
            pub receiver: Receiver,
        }

        /// Creates an unbounded single-threaded MPSC channel pair `(sender, receiver)`.
        pub static fn channel(alloc: std.mem.Allocator): !ChannelPair {
            let shared = try unsafe { alloc.create(Shared) };
            shared.* = Shared{
                .allocator = alloc,
                .buf = try unsafe { alloc.alloc(T, 0) },
                .head = 0,
                .len = 0,
                .has_receiver = true,
                .ref_count = 2,
                .sender_count = 1,
                .blocked_recv = LocalWaker.init(),
            };
            return ChannelPair{
                .sender = Sender{ .shared = shared, .active = true },
                .receiver = Receiver{ .shared = shared, .active = true },
            };
        }
    };
}
