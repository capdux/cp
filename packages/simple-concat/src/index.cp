// Source: npm/simple-concat@1.0.1 (https://github.com/feross/simple-concat, MIT) | Upstream LOC: 15 -> CP LOC: 17 (113.3%)
const std = @import("std");
pub struct SimpleConcatStream {
    chunks: std.ArrayListUnmanaged(u8) = .empty,
    done: bool = false,
    err_msg: ([]const u8)? = null,
    buffer: ([]u8)? = null,
    calls: usize = 0,
    pub fn deinit(*_, a: std.mem.Allocator) { _.chunks.deinit(a); if (b := _.buffer) a.free(b); }
    pub fn onData(*_, a: std.mem.Allocator, chunk: []const u8): !void { if (!_.done) try _.chunks.appendSlice(a, chunk); }
    pub fn emitEnd(*_, a: std.mem.Allocator): !void {
        if (_.done) return;
        _.done = true; _.calls += 1; _.buffer = try _.chunks.toOwnedSlice(a);
    }
    pub fn emitError(*_, msg: []const u8) { if (!_.done) { _.done = true; _.calls += 1; _.err_msg = msg; } }
}
pub fn concat(a: std.mem.Allocator, chunks: []const []const u8): ![]u8 { return std.mem.concat(a, u8, chunks); }
