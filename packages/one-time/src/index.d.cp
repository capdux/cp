// Type definitions for CP

export fn extractFnName(raw_name: &[]u8): &[]u8;
export class OneTime {
    called: bool,
    value: Ret?,
    callback: (&(Arg) => Ret)?,
    display_name: &[]u8,
    fn init(callback: &(Arg) => Ret, raw_name: &[]u8): OneTime<Arg, Ret>;
    fn call(_: auto, arg: Arg): Ret;
    fn isCalled(): bool;
    fn displayName(): &[]u8;
}

export class OneTimeVoid {
    called: bool,
    value: Ret?,
    callback: (&() => Ret)?,
    display_name: &[]u8,
    fn init(callback: &() => Ret, raw_name: &[]u8): OneTimeVoid<Ret>;
    fn call(_: auto): Ret;
    fn isCalled(): bool;
    fn displayName(): &[]u8;
}

export class OneTimeCtx {
    called: bool,
    value: Ret?,
    ctx: (&mut Ctx)?,
    callback: (&(&mut Ctx, Arg) => Ret)?,
    display_name: &[]u8,
    fn init(ctx: &mut Ctx, callback: &(&mut Ctx, Arg) => Ret, raw_name: &[]u8): OneTimeCtx<Ctx, Arg, Ret>;
    fn call(_: auto, arg: Arg): Ret;
    fn isCalled(): bool;
    fn displayName(): &[]u8;
}

export class OneTimeAsync {
    called: bool,
    value: Ret?,
    callback: (&(Arg) => Ret ! AnyErr)?,
    display_name: &[]u8,
    fn init(callback: &(Arg) => Ret ! AnyErr, raw_name: &[]u8): OneTimeAsync<Arg, Ret>;
    fn call(_: auto, arg: Arg): !Ret;
    fn isCalled(): bool;
    fn displayName(): &[]u8;
}

export fn one(comptime Arg: type, comptime Ret: type, callback: &(Arg) => Ret, raw_name: &[]u8): OneTime<Arg, Ret>;
export fn oneVoid(comptime Ret: type, callback: &() => Ret, raw_name: &[]u8): OneTimeVoid<Ret>;
export fn oneCtx(comptime Ctx: type, comptime Arg: type, comptime Ret: type, ctx: &mut Ctx, callback: &(&mut Ctx, Arg) => Ret, raw_name: &[]u8): OneTimeCtx<Ctx, Arg, Ret>;
export fn oneAsync(comptime Arg: type, comptime Ret: type, callback: &(Arg) => Ret ! AnyErr, raw_name: &[]u8): OneTimeAsync<Arg, Ret>;
