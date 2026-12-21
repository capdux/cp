// Source: npm/collect-v8-coverage@1.0.3 (https://github.com/SimenB/collect-v8-coverage, MIT) | Upstream LOC: 56 -> CP LOC: 54 (96.4%)
const std = @import("std");
const builtin = @import("builtin");

pub struct CoverageRange { pub startOffset: u32, pub endOffset: u32, pub count: u32 }
pub struct FunctionCoverage { pub functionName: []const u8, pub ranges: []const CoverageRange, pub isBlockCoverage: bool }
pub struct ScriptCoverage { pub scriptId: []const u8, pub url: []const u8, pub functions: []const FunctionCoverage }

pub struct CoverageInstrumenter {
    pub connected: bool,
    pub instrumenting: bool,
    pub forceWin32: bool,
    pub postedMethods: std.ArrayList([]const u8),
    pub scripts: std.ArrayList(ScriptCoverage),

    pub static fn init(): CoverageInstrumenter {
        return CoverageInstrumenter {
            connected: false, instrumenting: false, forceWin32: false,
            postedMethods: std.ArrayList([]const u8).empty,
            scripts: std.ArrayList(ScriptCoverage).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.postedMethods.deinit(allocator);
        _.scripts.deinit(allocator);
    }

    pub fn startInstrumenting(*_, allocator: std.mem.Allocator): !void {
        _.connected = true;
        try _.postedMethods.append(allocator, "Debugger.enable");
        try _.postedMethods.append(allocator, "Profiler.enable");
        try _.postedMethods.append(allocator, "Profiler.startPreciseCoverage");
        _.instrumenting = true;
    }

    pub fn stopInstrumenting(*_, allocator: std.mem.Allocator): ![]ScriptCoverage {
        try _.postedMethods.append(allocator, "Profiler.takePreciseCoverage");
        try _.postedMethods.append(allocator, "Profiler.stopPreciseCoverage");
        try _.postedMethods.append(allocator, "Profiler.disable");
        try _.postedMethods.append(allocator, "Debugger.disable");
        _.instrumenting = false;
        let out = try unsafe { allocator.alloc(ScriptCoverage, _.scripts.items.len) };
        const win = _.forceWin32 || builtin.os.tag == .windows;
        for (i of 0.._.scripts.items.len) {
            const idx = @as(usize, @intCast(i));
            const s = _.scripts.items[idx];
            let url = s.url;
            if (win && std.mem.startsWith(u8, url, "file:////")) url = try std.fmt.allocPrint(allocator, "file://{s}", .{url[9..]});
            out[idx] = ScriptCoverage { scriptId: s.scriptId, url: url, functions: s.functions };
        }
        return out;
    }
}
