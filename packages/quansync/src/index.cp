// Source: npm/quansync@1.0.0 (https://github.com/quansync-dev/quansync, MIT) | Upstream LOC: 112 -> CP LOC: 122 (108.9%)
const std = @import("std");

pub const GET_IS_ASYNC: []const u8 = "quansync.getIsAsync";
pub const QuansyncError = error{ UnexpectedPromiseInSyncContext, GeneratorFailed, InvalidStep };

pub fn QuansyncValue(comptime T: type): type {
    return union(enum) {
        sync_val: T,
        promise_val: T,
        is_async_query: void,
        bool_val: bool,

        pub static fn of(v: T): @This() { return .{ .sync_val = v }; }
        pub static fn promise(v: T): @This() { return .{ .promise_val = v }; }
        pub static fn queryIsAsync(): @This() { return .is_async_query; }
        pub static fn flag(b: bool): @This() { return .{ .bool_val = b }; }
    };
}

pub fn isThenable(comptime T: type, val: QuansyncValue(T)): bool {
    return switch (val) {
        .promise_val => true,
        else => false,
    };
}

pub fn StepResult(comptime T: type): type {
    return struct { done: bool, value: QuansyncValue(T), failed: bool = false };
}

pub fn QuansyncGenerator(comptime T: type): type {
    const Val = QuansyncValue(T);
    return struct {
        pub const Self = @This();
        pub const StepFn = *const fn (ctx: *anyopaque, resume_val: ?Val) StepResult(T);
        pub const OnYieldFn = *const fn (value: Val, is_async: bool) Val;

        ctx: *anyopaque,
        step_fn: StepFn,
        is_quansync: bool = true,

        pub fn next(*_, resume_val: Val?): QuansyncError!StepResult(T) {
            const res = _.step_fn(_.ctx, resume_val);
            if (res.failed) return QuansyncError.GeneratorFailed;
            return res;
        }
    };
}

pub fn isQuansyncGenerator(comptime T: type, gen: QuansyncGenerator(T)): bool {
    return gen.is_quansync;
}

pub fn defaultOnYield(comptime T: type, value: QuansyncValue(T), _: bool): QuansyncValue(T) {
    return value;
}

pub fn unwrapYield(comptime T: type, value: QuansyncValue(T), is_async: bool): QuansyncError!QuansyncValue(T) {
    return switch (value) {
        .is_async_query => QuansyncValue(T).flag(is_async),
        .promise_val => |v| {
            if (!is_async) return QuansyncError.UnexpectedPromiseInSyncContext;
            return QuansyncValue(T).of(v);
        },
        .sync_val, .bool_val => value,
    };
}

pub fn iterateSync(comptime T: type, gen: *QuansyncGenerator(T), on_yield: (*const fn (value: QuansyncValue(T), is_async: bool) QuansyncValue(T))?): QuansyncError!T {
    let current = try gen.next(null);
    while (!current.done) {
        let mapped = defaultOnYield(T, current.value, false);
        if (h := on_yield) mapped = h(current.value, false);
        const unwrapped = try unwrapYield(T, mapped, false);
        current = try gen.next(unwrapped);
    }
    const final_val = try unwrapYield(T, current.value, false);
    return switch (final_val) {
        .sync_val => |v| v,
        else => return QuansyncError.InvalidStep,
    };
}

pub fn iterateAsync(comptime T: type, gen: *QuansyncGenerator(T), on_yield: (*const fn (value: QuansyncValue(T), is_async: bool) QuansyncValue(T))?): QuansyncError!T {
    let current = try gen.next(null);
    while (!current.done) {
        let mapped = defaultOnYield(T, current.value, true);
        if (h := on_yield) mapped = h(current.value, true);
        const unwrapped = try unwrapYield(T, mapped, true);
        current = try gen.next(unwrapped);
    }
    const final_val = try unwrapYield(T, current.value, true);
    return switch (final_val) {
        .sync_val => |v| v,
        else => return QuansyncError.InvalidStep,
    };
}

pub fn QuansyncPair(comptime Arg: type, comptime Ret: type): type {
    return struct {
        sync_fn: *const fn (arg: Arg) Ret,
        async_fn: *const fn (arg: Arg) Ret,

        pub fn sync(arg: Arg): Ret { return _.sync_fn(arg); }
        pub fn runAsync(arg: Arg): Ret { return _.async_fn(arg); }
    };
}

pub fn fromObject(comptime Arg: type, comptime Ret: type, sync_fn: *const fn (arg: Arg) Ret, async_fn: *const fn (arg: Arg) Ret): QuansyncPair(Arg, Ret) {
    return .{ .sync_fn = sync_fn, .async_fn = async_fn };
}

pub fn resolveValue(comptime T: type, val: QuansyncValue(T), is_async: bool): QuansyncError!T {
    const unwrapped = try unwrapYield(T, val, is_async);
    return switch (unwrapped) {
        .sync_val => |v| v,
        else => return QuansyncError.InvalidStep,
    };
}

pub fn getIsAsync(is_async: bool): bool { return is_async; }
