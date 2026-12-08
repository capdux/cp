import * as lr from "../../packages/lazy-regex/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. LazyRegex
    let re = lr.LazyRegex.init("[0-9]+");
    if (!(try re.isMatch("abc 123 def"))) return error.IsMatchFailed;
    const found = (try re.findStr("abc 123 def")) orelse return error.FindStrFailed;
    if (!std.mem.eql(u8, found, "123")) return error.FindMismatch;

    const rep1 = try re.replace(alloc, "a1b22c333", "X");
    defer alloc.free(rep1);
    if (!std.mem.eql(u8, rep1, "aXb22c333")) return error.ReplaceFirstFailed;

    const rep_all = try re.replaceAll(alloc, "a1b22c333", "X");
    defer alloc.free(rep_all);
    if (!std.mem.eql(u8, rep_all, "aXbXcX")) return error.ReplaceAllFailed;

    // 2. RegexCache
    let cache = lr.RegexCache.init(alloc);
    defer cache.deinit();
    if (!(try cache.isMatch("[a-z]+", "HELLO world"))) return error.CacheMatch1Failed;
    if (!(try cache.isMatch("[a-z]+", "foo"))) return error.CacheMatch2Failed;
    if (cache.hits != 1 or cache.misses != 1) return error.CacheStatsMismatch;

    // 3. removeMatchInPlace
    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(alloc);
    try buf.appendSlice(alloc, "hello 42 world 99");
    const compiled = try re.get();
    const removed = lr.removeAllMatchesInPlace(compiled, &buf);
    if (removed != 2 or !std.mem.eql(u8, buf.items, "hello  world ")) return error.RemoveInPlaceFailed;

    // 4. regexSwitch & partitionFirst
    const pats: [2][]const u8 = .{ "^[0-9]+$", "^[a-z]+$" };
    if ((try lr.regexSwitch(&pats, "hello")).? != 1) return error.SwitchFailed;
    const part = try lr.partitionFirst(":", "key:value");
    if (!part.matched or !std.mem.eql(u8, part.before, "key") or !std.mem.eql(u8, part.after, "value")) {
        return error.PartitionFailed;
    }

    print("testPkgLazyRegex: ALL PASSED\n");
}
