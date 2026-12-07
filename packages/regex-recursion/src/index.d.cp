// Type definitions for CP

import { isDigit } from "cap:ascii";
export enum RecursionMode {
    plugin,
    external
}

export class CaptureTransfer {
    to: usize,
    from: []usize,
}

export class RecursionOptions {
    mode: RecursionMode,
    hidden_captures: &[]usize,
    capture_transfers: &[]CaptureTransfer,
}

export class RecursionResult {
    pattern: []u8,
    hidden_captures: []usize,
    capture_transfers: []CaptureTransfer,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OpenGroup {
    num: usize,
    name: (&[]u8)?,
    has_recursed_within: bool,
}

export class GrToken {
    name_or_num: &[]u8,
    depth_str: &[]u8,
    end: usize,
}

export fn assertMaxInBounds(max_str: &[]u8): !usize;
export fn matchNamedCapture(pat: &[]u8, pos: usize): struct { name: []const u8, end: usize }?;
export fn matchGlobalRecToken(pat: &[]u8, pos: usize): struct { depth_str: []const u8, end: usize }?;
export fn matchGrToken(pat: &[]u8, pos: usize): GrToken?;
export fn hasUnescapedSubstr(pat: &[]u8, needle: &[]u8): bool;
export fn hasUnescapedRecToken(pat: &[]u8): bool;
export fn hasUnescapedNumberedBackref(pat: &[]u8): bool;
export fn countUnescapedCaptures(pat: &[]u8): usize;
export fn getGroupContents(pat: &[]u8, start_pos: usize): !&[]u8;
export fn incrementIfAtLeast(arr: []usize, threshold: usize);
export fn collectNamedCaptures(alloc: std.mem.Allocator, pat: &[]u8, set: &mut std.StringHashMap(void)): !void;
export fn repeatWithDepth(alloc: std.mem.Allocator, pat: &[]u8, forward: bool, reps: usize, names_in_recursed: (&std.StringHashMap(void))?, hidden_captures: &mut std.ArrayList(usize), added_hidden: &mut std.ArrayList(usize), num_captures_passed: usize): ![]u8;
export fn makeRecursive(alloc: std.mem.Allocator, left: &[]u8, right: &[]u8, reps: usize, is_subpattern: bool, hidden_captures: &mut std.ArrayList(usize), added_hidden: &mut std.ArrayList(usize), num_captures_passed: usize): ![]u8;
export fn mapCaptureTransfers(alloc: std.mem.Allocator, transfers: &mut std.ArrayList(CaptureTransfer), left: &[]u8, reps: usize, num_added: usize, num_pre: usize, num_passed: usize): !void;
export fn recursion(alloc: std.mem.Allocator, input_pattern: &[]u8, opts: RecursionOptions): !RecursionResult;
export fn expandShorthand(alloc: std.mem.Allocator, pat: &[]u8, max_depth: usize): !RecursionResult;
