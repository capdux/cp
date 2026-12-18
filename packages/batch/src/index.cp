// Source: npm/batch@0.6.1 (https://github.com/visionmedia/batch, MIT) | Upstream LOC: 173 -> CP LOC: 197 (113.9%)
const std = @import("std");

fn monotonicNs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    zig {
        _ = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    }
    return @as(i64, @intCast(ts.sec)) * 1000000000 + @as(i64, @intCast(ts.nsec));
}

pub fn ProgressEvent(comptime T: type): type {
    return struct {
        index: usize,
        value: T?,
        err: anyerror?,
        pending: usize,
        total: usize,
        complete: usize,
        percent: u8,
        start_ns: i64,
        end_ns: i64,
        duration_ns: i64,
    };
}

pub fn BatchTask(comptime Ctx: type, comptime T: type): type {
    return struct {
        func: *const fn (*Ctx) anyerror!T,
        ctx: *Ctx,
    };
}

pub fn BatchResult(comptime T: type): type {
    return struct {
        const Self = @This();

        results: []T?,
        errors: []anyerror?,
        first_err: anyerror? = null,
        completed: usize = 0,
        failed: usize = 0,
        waves: usize = 0,

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            alloc.free(_.results);
            alloc.free(_.errors);
        }

        pub fn hasErrors(): bool {
            return _.failed > 0;
        }
    };
}

/// Concurrent task batch runner with configurable concurrency, progress tracking, and error collection.
pub fn Batch(comptime Ctx: type, comptime T: type): type {
    return struct {
        const Self = @This();
        const Task = BatchTask(Ctx, T);
        const Event = ProgressEvent(T);
        const Result = BatchResult(T);

        alloc: std.mem.Allocator,
        tasks: std.ArrayListUnmanaged(Task) = .empty,
        max_concurrency: usize = std.math.maxInt(usize),
        throws_on_err: bool = true,
        progress_cb: (*const fn (Event) void)? = null,

        pub static fn init(alloc: std.mem.Allocator): Self {
            return Self { alloc: alloc };
        }

        pub fn deinit(*_) {
            _.tasks.deinit(_.alloc);
        }

        pub fn concurrency(*_, n: usize): *Self {
            _.max_concurrency = if (n == 0) 1 else n;
            return _;
        }

        pub fn throws(*_, enabled: bool): *Self {
            _.throws_on_err = enabled;
            return _;
        }

        pub fn onProgress(*_, cb: *const fn (Event) void): *Self {
            _.progress_cb = cb;
            return _;
        }

        pub fn push(*_, func: *const fn (*Ctx) anyerror!T, ctx: *Ctx): anyerror!*Self {
            try _.tasks.append(_.alloc, Task {
                func: func,
                ctx: ctx,
            });
            return _;
        }

        pub fn len(): usize {
            return _.tasks.items.len;
        }

        pub fn end(*_): anyerror!Result {
            const total = _.tasks.items.len;
            let results = try _.alloc.alloc(T?, total);
            errdefer _.alloc.free(results);
            let errors = try _.alloc.alloc(anyerror?, total);
            errdefer _.alloc.free(errors);

            for (i of 0..total) {
                results[i] = null;
                errors[i] = null;
            }

            let out = Result {
                results: results,
                errors: errors,
            };
            if (total == 0) {
                return out;
            }

            const limit = if (_.max_concurrency < total) _.max_concurrency else total;
            let pending = total;
            let next_idx: usize = 0;
            let stopped = false;

            while (next_idx < total && !stopped) {
                out.waves += 1;
                const wave_end = if (next_idx + limit < total) next_idx + limit else total;
                for (i of next_idx..wave_end) {
                    const task = _.tasks.items[i];
                    const start_ns = monotonicNs();
                    let val: T? = null;
                    let task_err: anyerror? = null;
                    if (ok_val := task.func(task.ctx) catch |e| blk: {
                        task_err = e;
                        break :blk null;
                    }) {
                        val = ok_val;
                    }

                    const end_ns = monotonicNs();
                    const duration_ns = if (end_ns >= start_ns) end_ns - start_ns else 0;

                    if (e := task_err) {
                        out.failed += 1;
                        out.errors[i] = e;
                        if (out.first_err == null) {
                            out.first_err = e;
                        }
                        if (_.throws_on_err) {
                            stopped = true;
                            break;
                        }
                    } else {
                        out.results[i] = val;
                    }

                    out.completed += 1;
                    const complete = total - pending + 1;
                    const pct: u8 = @intCast((complete * 100) / total);
                    if (cb := _.progress_cb) {
                        cb(Event {
                            index: i,
                            value: val,
                            err: task_err,
                            pending: pending,
                            total: total,
                            complete: complete,
                            percent: pct,
                            start_ns: start_ns,
                            end_ns: end_ns,
                            duration_ns: duration_ns,
                        });
                    }
                    pending -= 1;
                }
                next_idx = wave_end;
            }
            return out;
        }

        pub fn endOrErr(*_): anyerror!Result {
            let res = try _.end();
            if (_.throws_on_err) {
                if (e := res.first_err) {
                    res.deinit(_.alloc);
                    return e;
                }
            }
            return res;
        }
    };
}
