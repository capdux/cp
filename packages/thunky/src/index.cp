// Source: npm/thunky@1.1.0 (https://github.com/mafintosh/thunky, MIT) | Upstream LOC: 75 -> CP LOC: 79 (105.3%)

pub enum ThunkState {
    idle,
    running,
    finished,
}

/// Lazy once-evaluated thunk with result caching and automatic retry on error.
pub fn Thunk(comptime Ctx: type, comptime T: type): type {
    return struct {
        const Self = @This();

        state: ThunkState = .idle,
        runner: *const fn (*Ctx) anyerror!T,
        ctx: *Ctx,
        cached: T? = null,
        cached_err: anyerror? = null,
        retry_on_error: bool = true,
        evaluations: usize = 0,

        pub static fn init(runner: *const fn (*Ctx) anyerror!T, ctx: *Ctx): Self {
            return Self {
                runner: runner,
                ctx: ctx,
            };
        }

        pub static fn initWithRetry(
            runner: *const fn (*Ctx) anyerror!T,
            ctx: *Ctx,
            retry_on_error: bool,
        ): Self {
            return Self {
                runner: runner,
                ctx: ctx,
                retry_on_error: retry_on_error,
            };
        }

        pub fn call(*_): anyerror!T {
            if (_.state == .finished) {
                if (e := _.cached_err) {
                    return e;
                }
                return _.cached.?;
            }
            _.state = .running;
            _.evaluations += 1;
            const res = _.runner(_.ctx) catch |e| {
                if (_.retry_on_error) {
                    _.state = .idle;
                } else {
                    _.cached_err = e;
                    _.state = .finished;
                }
                return e;
            };
            _.cached = res;
            _.cached_err = null;
            _.state = .finished;
            return res;
        }

        pub fn isFinished(): bool {
            return _.state == .finished;
        }

        pub fn peek(): T? {
            return _.cached;
        }

        pub fn reset(*_) {
            _.state = .idle;
            _.cached = null;
            _.cached_err = null;
        }
    };
}
