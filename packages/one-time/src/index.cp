// Source: npm/one-time@1.0.0 (https://github.com/3rd-Eden/one-time, MIT) | Upstream LOC: 85 -> CP LOC: 90 (105.9%)
const std = @import("std");

pub fn extractFnName(raw_name: []const u8): []const u8 {
    const trimmed = std.mem.trim(u8, raw_name, " \t\r\n");
    return if (trimmed.len == 0) "anonymous" else trimmed;
}

pub struct OneTime<Arg, Ret> {
    called: bool,
    value: Ret?,
    callback: (*const fn (Arg): Ret)?,
    display_name: []const u8,
    pub static fn init(callback: *const fn (Arg): Ret, raw_name: []const u8): OneTime<Arg, Ret> {
        return OneTime<Arg, Ret>{ called: false, value: null, callback: callback, display_name: extractFnName(raw_name) };
    }
    pub fn call(*_, arg: Arg): Ret {
        if (_.called) { return _.value.?; }
        _.called = true;
        _.value = _.callback.?(arg);
        _.callback = null;
        return _.value.?;
    }
    pub fn isCalled(): bool { return _.called; }
    pub fn displayName(): []const u8 { return _.display_name; }
}

pub struct OneTimeVoid<Ret> {
    called: bool,
    value: Ret?,
    callback: (*const fn (): Ret)?,
    display_name: []const u8,
    pub static fn init(callback: *const fn (): Ret, raw_name: []const u8): OneTimeVoid<Ret> {
        return OneTimeVoid<Ret>{ called: false, value: null, callback: callback, display_name: extractFnName(raw_name) };
    }
    pub fn call(*_): Ret {
        if (_.called) { return _.value.?; }
        _.called = true;
        _.value = _.callback.?();
        _.callback = null;
        return _.value.?;
    }
    pub fn isCalled(): bool { return _.called; }
    pub fn displayName(): []const u8 { return _.display_name; }
}

pub struct OneTimeCtx<Ctx, Arg, Ret> {
    called: bool,
    value: Ret?,
    ctx: (*Ctx)?,
    callback: (*const fn (*Ctx, Arg): Ret)?,
    display_name: []const u8,
    pub static fn init(ctx: *Ctx, callback: *const fn (*Ctx, Arg): Ret, raw_name: []const u8): OneTimeCtx<Ctx, Arg, Ret> {
        return OneTimeCtx<Ctx, Arg, Ret>{ called: false, value: null, ctx: ctx, callback: callback, display_name: extractFnName(raw_name) };
    }
    pub fn call(*_, arg: Arg): Ret {
        if (_.called) { return _.value.?; }
        _.called = true;
        _.value = _.callback.?(_.ctx.?, arg);
        _.callback = null;
        _.ctx = null;
        return _.value.?;
    }
    pub fn isCalled(): bool { return _.called; }
    pub fn displayName(): []const u8 { return _.display_name; }
}

pub struct OneTimeAsync<Arg, Ret> {
    called: bool,
    value: Ret?,
    callback: (*const fn (Arg): anyerror!Ret)?,
    display_name: []const u8,
    pub static fn init(callback: *const fn (Arg): anyerror!Ret, raw_name: []const u8): OneTimeAsync<Arg, Ret> {
        return OneTimeAsync<Arg, Ret>{ called: false, value: null, callback: callback, display_name: extractFnName(raw_name) };
    }
    pub fn call(*_, arg: Arg): !Ret {
        if (_.called) { return _.value.?; }
        _.called = true;
        _.value = try _.callback.?(arg);
        _.callback = null;
        return _.value.?;
    }
    pub fn isCalled(): bool { return _.called; }
    pub fn displayName(): []const u8 { return _.display_name; }
}

pub fn one(comptime Arg: type, comptime Ret: type, callback: *const fn (Arg): Ret, raw_name: []const u8): OneTime<Arg, Ret> { return OneTime<Arg, Ret>.init(callback, raw_name); }
pub fn oneVoid(comptime Ret: type, callback: *const fn (): Ret, raw_name: []const u8): OneTimeVoid<Ret> { return OneTimeVoid<Ret>.init(callback, raw_name); }
pub fn oneCtx(comptime Ctx: type, comptime Arg: type, comptime Ret: type, ctx: *Ctx, callback: *const fn (*Ctx, Arg): Ret, raw_name: []const u8): OneTimeCtx<Ctx, Arg, Ret> { return OneTimeCtx<Ctx, Arg, Ret>.init(ctx, callback, raw_name); }
pub fn oneAsync(comptime Arg: type, comptime Ret: type, callback: *const fn (Arg): anyerror!Ret, raw_name: []const u8): OneTimeAsync<Arg, Ret> { return OneTimeAsync<Arg, Ret>.init(callback, raw_name); }
