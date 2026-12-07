// Type definitions for CP

export fn monotonicNs(): i64;
export fn ProgressEvent(comptime T: type): type;
export fn BatchTask(comptime Ctx: type, comptime T: type): type;
export fn BatchResult(comptime T: type): type;
export fn Batch(comptime Ctx: type, comptime T: type): type;
