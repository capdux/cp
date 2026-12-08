// Type definitions for CP

import {  } from "./once.cp";
import {  } from "./sem.cp";
import {  } from "./group.cp";
import {  } from "./queue.cp";
import {  } from "./ffi.cp";
export class DispatchTime {
    nanos: u64,
    fn now(): DispatchTime;
    fn forever(): DispatchTime;
    fn afterMillis(ms: u64): DispatchTime;
    fn afterSecs(secs: u64): DispatchTime;
    fn isForever(): bool;
    fn asMillis(): u64;
}

export fn serialQueue(allocator: std.mem.Allocator, label: &[]u8): Queue;
export fn concurrentQueue(allocator: std.mem.Allocator, label: &[]u8): Queue;
export fn parallelForEach(allocator: std.mem.Allocator, priority: QueuePriority, comptime T: type, slice: []T, ctx: auto, work: &(@TypeOf(ctx), &mut T) => void);
export fn parallelMap(allocator: std.mem.Allocator, priority: QueuePriority, comptime T: type, comptime U: type, slice: &[]T, ctx: auto, f: &(@TypeOf(ctx), T) => U): ![]U;
