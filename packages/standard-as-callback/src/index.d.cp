// Type definitions for CP

export class Options {
    spread: bool,
}

export fn Outcome(comptime T: type): type;
export fn normalizeReason(reason: &[]u8): &[]u8;
export fn asCallback(comptime T: type, outcome: Outcome(T), nodeback: (&((&[]u8)?, T?) => void)?, _: Options): Outcome(T);
export fn asCallbackWithCtx(comptime T: type, comptime Ctx: type, outcome: Outcome(T), ctx: Ctx, nodeback: (&(Ctx, (&[]u8)?, T?) => !void)?): !Outcome(T);
export fn asCallbackSpread(comptime T: type, outcome: Outcome([]const T), nodeback: (&((&[]u8)?, &[]T) => void)?, options: Options): Outcome([]const T);
