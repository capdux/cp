// Type definitions for CP

import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
export fn decodeUtf8Codepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u32;
export fn encodeUtf8Codepoints(allocator: std.mem.Allocator, chars: &[]u32): ![]u8;
export class Suffix {
    allocator: std.mem.Allocator,
    chars: []u32,
    sa: []usize,
    l: []usize,
    r: []usize,
    d: []usize,
    node_num: usize,
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn getNode(index: usize): SuffixNode?;
    fn getItem(index: usize): SuffixItem?;
    fn iter(): SuffixIterator;
}

export class SuffixIterator {
    i: usize,
    chars: &[]u32,
    sa: &[]usize,
    l: &[]usize,
    r: &[]usize,
    d: &[]usize,
    node_num: usize,
    fn next(_: auto): SuffixItem?;
    fn remaining(): usize;
    fn reset(_: auto);
}

export fn suffixFromCodepoints(allocator: std.mem.Allocator, input_chars: &[]u32): !Suffix;
export fn suffixRs(allocator: std.mem.Allocator, text: &[]u8): !Suffix;
export fn suffix(allocator: std.mem.Allocator, text: &[]u8): !Suffix;
