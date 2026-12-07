// Type definitions for CP

import {  } from "./imp.cp";
export fn Count(comptime T: type): type;
export fn enable(yes: bool);
export fn isEnabled(): bool;
export fn get(comptime T: type): Counts;
export fn getByName(name: &[]u8): Counts;
export fn reset();
export fn resetType(comptime T: type);
export fn clear();
export fn formatSep(n_in: usize, buf: &mut [32]u8): &[]u8;
export fn writePaddedRight(list: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;
export fn writePaddedLeft(list: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;
export class AllCounts {
    entries: []Entry,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn isEmpty(): bool;
    fn len(): usize;
    fn find(name: &[]u8): Counts?;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn getAll(alloc: std.mem.Allocator): !AllCounts;
export fn get_all(alloc: std.mem.Allocator): !AllCounts;
