// Source: npm/async-sema@3.1.1 (https://github.com/vercel/async-sema, MIT) | Upstream LOC: 163 -> CP LOC: 185 (113.5%)
const std = @import("std");

pub const SemaError = error { MismatchedPauseResume, InvalidRateLimit, OutOfMemory };
pub type HookFn = *const fn(): void;
pub type InitTokenFn = *const fn(index: usize): u64;

pub fn pow2AtLeast(n_in: usize): usize {
    if (n_in <= 1) return 1;
    let n: usize = n_in - 1;
    n |= n >> 1; n |= n >> 2; n |= n >> 4; n |= n >> 8; n |= n >> 16;
    if (@sizeOf(usize) > 4) { n |= n >> 32; }
    return n + 1;
}

pub fn getCapacity(cap: usize): usize {
    const lo: usize = if (cap < 16) 16 else cap;
    return pow2AtLeast(if (lo > 1073741824) 1073741824 else lo);
}

pub struct Deque {
    buf: []u64,
    cap: usize,
    length: usize,
    front: usize,

    pub static fn init(alloc: std.mem.Allocator, initial_cap: usize): !Deque {
        const cap = getCapacity(initial_cap);
        return Deque { buf: try unsafe { alloc.alloc(u64, cap) }, cap: cap, length: 0, front: 0 };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.cap > 0) unsafe { alloc.free(_.buf); }
        _.cap = 0; _.length = 0; _.front = 0;
    }

    pub fn len(): usize { return _.length; }
    pub fn peekFront(): u64? { return if (_.length == 0) null else _.buf[_.front]; }

    pub fn push(*_, alloc: std.mem.Allocator, item: u64): !usize {
        if (_.cap < _.length + 1) try _.resizeTo(alloc, getCapacity(_.cap + (_.cap >> 1) + 16));
        _.buf[(_.front + _.length) & (_.cap - 1)] = item;
        _.length += 1;
        return _.length;
    }

    pub fn pop(*_): u64? {
        if (_.length == 0) return null;
        const ret = _.buf[(_.front + _.length - 1) & (_.cap - 1)];
        _.length -= 1;
        return ret;
    }

    pub fn shift(*_): u64? {
        if (_.length == 0) return null;
        const ret = _.buf[_.front];
        _.front = (_.front + 1) & (_.cap - 1);
        _.length -= 1;
        return ret;
    }

    fn resizeTo(*_, alloc: std.mem.Allocator, new_cap: usize): !void {
        let next_buf = try unsafe { alloc.alloc(u64, new_cap) };
        for (k of 0.._.length) { next_buf[k] = _.buf[(_.front + k) & (_.cap - 1)]; }
        unsafe { alloc.free(_.buf); }
        _.buf = next_buf; _.cap = new_cap; _.front = 0;
    }
}

pub struct SemaOptions {
    pub init_fn: InitTokenFn? = null,
    pub pause_fn: HookFn? = null,
    pub resume_fn: HookFn? = null,
    pub capacity: usize = 10,
}

pub struct AcquireOutcome { pub acquired: bool, pub token: u64 }
pub struct ReleaseOutcome { pub handed_to_waiter: bool, pub waiter_id: u64, pub token: u64 }

pub struct Sema {
    alloc: std.mem.Allocator,
    nr_tokens: usize,
    free: Deque,
    waiting: Deque,
    no_tokens: bool,
    pause_fn: HookFn?,
    resume_fn: HookFn?,
    paused: bool,

    pub static fn init(alloc: std.mem.Allocator, nr: usize, opts: SemaOptions): !Sema {
        if ((opts.pause_fn != null) != (opts.resume_fn != null)) return SemaError.MismatchedPauseResume;
        let free = try Deque.init(alloc, nr);
        errdefer free.deinit(alloc);
        let waiting = try Deque.init(alloc, opts.capacity);
        errdefer waiting.deinit(alloc);
        for (i of 0..nr) {
            let tok: u64 = 1;
            if (f := opts.init_fn) { tok = f(i); }
            * = try free.push(alloc, tok);
        }
        return Sema {
            alloc: alloc, nr_tokens: nr, free: free, waiting: waiting,
            no_tokens: opts.init_fn == null, pause_fn: opts.pause_fn,
            resume_fn: opts.resume_fn, paused: false,
        };
    }

    pub fn deinit(*_) { _.free.deinit(_.alloc); _.waiting.deinit(_.alloc); }
    pub fn tryAcquire(*_): u64? { return _.free.pop(); }

    pub fn acquire(*_, waiter_id: u64): !AcquireOutcome {
        if (tok := _.tryAcquire()) return AcquireOutcome { acquired: true, token: tok };
        if (pf := _.pause_fn) { if (!_.paused) { _.paused = true; pf(); } }
        * = try _.waiting.push(_.alloc, waiter_id);
        return AcquireOutcome { acquired: false, token: 0 };
    }

    pub fn release(*_, token: u64): !ReleaseOutcome {
        const eff: u64 = if (_.no_tokens) 1 else token;
        if (wid := _.waiting.shift()) return ReleaseOutcome { handed_to_waiter: true, waiter_id: wid, token: eff };
        if (rf := _.resume_fn) { if (_.paused) { _.paused = false; rf(); } }
        * = try _.free.push(_.alloc, eff);
        return ReleaseOutcome { handed_to_waiter: false, waiter_id: 0, token: eff };
    }

    pub fn drain(*_, out: []u64): usize {
        let count: usize = 0;
        while (count < _.nr_tokens && count < out.len) {
            const tok = _.tryAcquire() ?? break;
            out[count] = tok;
            count += 1;
        }
        return count;
    }

    pub fn nrWaiting(): usize { return _.waiting.len(); }
    pub fn nrFree(): usize { return _.free.len(); }
    pub fn isPaused(): bool { return _.paused; }
}

pub struct RateLimitOptions {
    pub time_unit_ms: u64 = 1000,
    pub uniform_distribution: bool = false,
}

pub struct RateLimit {
    alloc: std.mem.Allocator,
    max_tokens: usize,
    delay_ms: u64,
    releases: Deque,

    pub static fn init(alloc: std.mem.Allocator, rps: usize, opts: RateLimitOptions): !RateLimit {
        if (rps == 0 || opts.time_unit_ms == 0) return SemaError.InvalidRateLimit;
        const max_tok: usize = if (opts.uniform_distribution) 1 else rps;
        const delay: u64 = if (opts.uniform_distribution) @max(@as(u64, 1), opts.time_unit_ms / @as(u64, @intCast(rps))) else opts.time_unit_ms;
        return RateLimit { alloc: alloc, max_tokens: max_tok, delay_ms: delay, releases: try Deque.init(alloc, max_tok) };
    }

    pub fn deinit(*_) { _.releases.deinit(_.alloc); }

    pub fn purgeExpired(*_, now_ms: u64) {
        while (head := _.releases.peekFront()) {
            if (head <= now_ms) { * = _.releases.shift(); } else { break; }
        }
    }

    pub fn availableAt(*_, now_ms: u64): usize {
        _.purgeExpired(now_ms);
        return _.max_tokens - _.releases.len();
    }

    pub fn tryAcquireAt(*_, now_ms: u64): !bool {
        _.purgeExpired(now_ms);
        if (_.releases.len() >= _.max_tokens) return false;
        * = try _.releases.push(_.alloc, now_ms + _.delay_ms);
        return true;
    }

    pub fn waitTimeMs(*_, now_ms: u64): u64 {
        _.purgeExpired(now_ms);
        if (_.releases.len() < _.max_tokens) return 0;
        const next_free = _.releases.peekFront() ?? return 0;
        return if (next_free > now_ms) next_free - now_ms else 0;
    }
}
