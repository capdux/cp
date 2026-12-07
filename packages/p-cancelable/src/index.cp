// Source: npm/p-cancelable@5.0.0 (https://github.com/sindresorhus/p-cancelable, MIT) | Upstream LOC: 156 -> CP LOC: 176 (112.8%)

pub const CancelError = struct {
    pub name: []const u8 = "CancelError",
    pub reason: []const u8 = "Promise was canceled",

    pub static fn init(reason: ([]const u8)?): CancelError {
        const msg = if (reason != null && reason.?.len > 0) { reason.? } else { "Promise was canceled" };
        return CancelError {
            name: "CancelError",
            reason: msg,
        };
    }

    pub fn isCanceled(): bool {
        return true;
    }

    pub fn message(): []const u8 {
        return _.reason;
    }
};

pub enum PromiseState {
    pending,
    canceled,
    resolved,
    rejected,

    pub fn description(): []const u8 {
        return switch (_) {
            .pending => "pending",
            .canceled => "canceled",
            .resolved => "resolved",
            .rejected => "rejected",
        };
    }
}

pub const CancelHandler = struct {
    pub ctx: (*anyopaque)? = null,
    pub callback: *const fn ((*anyopaque)?): ([]const u8)?,

    pub static fn from(ctx: (*anyopaque)?, cb: *const fn ((*anyopaque)?): ([]const u8)?): CancelHandler {
        return CancelHandler { ctx: ctx, callback: cb };
    }
};

pub const PCancelableError = error {
    AlreadySettled,
    TooManyCancelHandlers,
};

pub fn PCancelable(comptime T: type): type {
    return struct {
        pub state: PromiseState = PromiseState.pending,
        pub reject_on_cancel: bool = true,
        pub is_adopting: bool = false,
        pub val: T? = null,
        pub err_msg: ([]const u8)? = null,
        pub cancel_err: CancelError? = null,
        pub handlers: [32]CancelHandler = undefined,
        pub handler_count: usize = 0,

        pub static fn init(): @This() {
            return .{};
        }

        pub static fn withExecutor(ctx: (*anyopaque)?, executor: *const fn ((*anyopaque)?, *@This()): ([]const u8)?): @This() {
            let p = @This().init();
            if (err_reason := executor(ctx, &p)) {
                p.reject(err_reason);
            }
            return p;
        }

        pub fn setState(*_, next: PromiseState) {
            if (_.state == PromiseState.pending) {
                _.state = next;
            }
        }

        fn settleResolve(*_, v: T) {
            if (_.state == PromiseState.canceled && _.reject_on_cancel) {
                return;
            }
            if (_.state == PromiseState.pending || (_.state == PromiseState.canceled && !_.reject_on_cancel)) {
                _.val = v;
                _.setState(PromiseState.resolved);
            }
        }

        fn settleReject(*_, reason: []const u8) {
            if (_.state == PromiseState.canceled && _.reject_on_cancel) {
                return;
            }
            if (_.err_msg == null) {
                _.err_msg = reason;
            }
            _.setState(PromiseState.rejected);
        }

        pub fn resolve(*_, v: T) {
            if (_.is_adopting) { return; }
            _.settleResolve(v);
        }

        pub fn reject(*_, reason: []const u8) {
            if (_.is_adopting) { return; }
            _.settleReject(reason);
        }

        pub fn beginAdopt(*_) {
            _.is_adopting = true;
        }

        pub fn finishAdoptValue(*_, v: T) {
            _.is_adopting = false;
            _.settleResolve(v);
        }

        pub fn finishAdoptError(*_, reason: []const u8) {
            _.is_adopting = false;
            _.settleReject(reason);
        }

        pub fn onCancel(*_, handler: CancelHandler): PCancelableError!void {
            if (_.state != PromiseState.pending) {
                return error.AlreadySettled;
            }
            if (_.handler_count >= 32) {
                return error.TooManyCancelHandlers;
            }
            _.handlers[_.handler_count] = handler;
            _.handler_count += 1;
        }

        pub fn shouldReject(): bool { return _.reject_on_cancel; }
        pub fn setShouldReject(*_, flag: bool) { _.reject_on_cancel = flag; }

        pub fn cancel(*_, reason: ([]const u8)?) {
            if (_.state != PromiseState.pending) { return; }
            _.setState(PromiseState.canceled);
            let i: usize = 0;
            while (i < _.handler_count) {
                if (handler_err := _.handlers[i].callback(_.handlers[i].ctx)) {
                    if (_.err_msg == null) { _.err_msg = handler_err; }
                }
                i += 1;
            }
            if (_.reject_on_cancel) {
                const ce = CancelError.init(reason);
                _.cancel_err = ce;
                if (_.err_msg == null) { _.err_msg = ce.reason; }
            }
        }

        pub fn isCanceled(): bool { return _.state == PromiseState.canceled; }
        pub fn isPending(): bool { return _.state == PromiseState.pending; }
        pub fn isResolved(): bool { return _.state == PromiseState.resolved; }
        pub fn isRejected(): bool { return _.state == PromiseState.rejected; }
        pub fn value(): T? { return _.val; }
        pub fn errorMessage(): ([]const u8)? { return _.err_msg; }

        pub fn then(*_, onFulfilled: (*const fn (T) void)?, onRejected: (*const fn ([]const u8) void)?): *@This() {
            if (_.val != null && onFulfilled != null) { onFulfilled.?( _.val.? ); }
            else if (_.err_msg != null && onRejected != null) { onRejected.?( _.err_msg.? ); }
            return _;
        }

        pub fn onFinally(*_, handler: *const fn () void): *@This() {
            if (_.state != PromiseState.pending) { handler(); }
            return _;
        }
    };
}
