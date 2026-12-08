// One-time initialization guard (`Once`, mirroring `dispatch::Once` / `dispatch_once_t`).
const std = @import("std");

pub const OnceState = enum(u8) {
    uninit = 0,
    running = 1,
    done = 2,
};

pub struct Once {
    pub state: std.atomic.Value(u8),

    pub static fn init(): Once {
        return Once{
            .state = std.atomic.Value(u8).init(@intFromEnum(OnceState.uninit)),
        };
    }

    pub fn isCompleted(): bool {
        return _.state.load(.acquire) == @intFromEnum(OnceState.done);
    }

    pub fn callOnce(*_, ctx: anytype, f: *const fn (@TypeOf(ctx)) void) {
        if (_.state.load(.acquire) == @intFromEnum(OnceState.done)) return;
        const prev = _.state.cmpxchgStrong(
            @intFromEnum(OnceState.uninit),
            @intFromEnum(OnceState.running),
            .acq_rel,
            .acquire,
        );
        if (prev == null) {
            f(ctx);
            _.state.store(@intFromEnum(OnceState.done), .release);
            return;
        }
        while (_.state.load(.acquire) != @intFromEnum(OnceState.done)) {
            std.atomic.spinLoopHint();
        }
    }

    pub fn reset(*_) {
        _.state.store(@intFromEnum(OnceState.uninit), .release);
    }
}
