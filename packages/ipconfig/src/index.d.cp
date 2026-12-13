// Type definitions for CP

import { Adapter, getDefaultLoopbackAdapter } from "./adapter.cp";
export fn getAdapters(allocator: std.mem.Allocator): ![]Adapter;
export fn freeAdapters(allocator: std.mem.Allocator, adapters: []Adapter);
