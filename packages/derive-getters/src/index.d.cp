// Type definitions for CP

import { DeriveInput, emitGetters } from "./getters.cp";
import { emitDissolve } from "./dissolve.cp";
export fn getters(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;
export fn gettersAutoCopy(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;
export fn dissolve(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;
export fn deriveBoth(allocator: std.mem.Allocator, input: DeriveInput, auto_copy: bool): ![]u8;
export fn countGeneratedGetters(input: DeriveInput): usize;
