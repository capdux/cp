// Type definitions for CP

export class CoverageRange {
    startOffset: u32,
    endOffset: u32,
    count: u32,
}

export class FunctionCoverage {
    functionName: &[]u8,
    ranges: &[]CoverageRange,
    isBlockCoverage: bool,
}

export class ScriptCoverage {
    scriptId: &[]u8,
    url: &[]u8,
    functions: &[]FunctionCoverage,
}

export class CoverageInstrumenter {
    connected: bool,
    instrumenting: bool,
    forceWin32: bool,
    postedMethods: std.ArrayList([]const u8),
    scripts: std.ArrayList(ScriptCoverage),
    fn init(): CoverageInstrumenter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn startInstrumenting(_: auto, allocator: std.mem.Allocator): !void;
    fn stopInstrumenting(_: auto, allocator: std.mem.Allocator): ![]ScriptCoverage;
}

