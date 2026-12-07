// Type definitions for CP

export fn pFinally(comptime T: type, result: !T, onFinally: (&() => void)?): !T;
export fn pFinallyCtx(comptime T: type, comptime Ctx: type, result: !T, ctx: Ctx, onFinally: &(Ctx) => void): !T;
