import { CoverageInstrumenter, ScriptCoverage, FunctionCoverage, CoverageRange } from "collect-v8-coverage";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;
    let inst = CoverageInstrumenter.init();
    defer inst.deinit(allocator);

    try inst.startInstrumenting(allocator);
    if (!inst.connected || !inst.instrumenting) return error.ExpectedInstrumenting;
    if (inst.postedMethods.items.len != 3) return error.ExpectedThreeStartCalls;

    const ranges: []const CoverageRange = [CoverageRange { startOffset: 0, endOffset: 100, count: 5 }];
    const funcs: []const FunctionCoverage = [FunctionCoverage { functionName: "main", ranges: ranges, isBlockCoverage: true }];
    try inst.scripts.append(allocator, ScriptCoverage { scriptId: "1", url: "file:////host/share/app.js", functions: funcs });
    try inst.scripts.append(allocator, ScriptCoverage { scriptId: "2", url: "file:///local/app.js", functions: funcs });

    inst.forceWin32 = true;
    const res = try inst.stopInstrumenting(allocator);
    if (inst.instrumenting) return error.ExpectedStopped;
    if (inst.postedMethods.items.len != 7) return error.ExpectedSevenCalls;
    if (res.len != 2) return error.ExpectedTwoScripts;
    if (!std.mem.eql(u8, res[0].url, "file://host/share/app.js")) return error.ExpectedWinUncFix;
    if (!std.mem.eql(u8, res[1].url, "file:///local/app.js")) return error.ExpectedLocalUnchanged;
}
