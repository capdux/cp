// Type definitions for CP

import { DelegateError } from "./attributes.cp";
import { DelegatedSegment } from "./inputs.cp";
import { expandDelegationBlock } from "./codegen.cp";
export fn validateSegmentKeyword(raw_header: &[]u8): !&[]u8;
export fn delegate(allocator: std.mem.Allocator, segments: &[]DelegatedSegment): ![]u8;
export fn totalDelegatedMethods(segments: &[]DelegatedSegment): usize;
export fn extractOuterAttributes(allocator: std.mem.Allocator, src: &[]u8): !struct { attrs: [][]const u8, rest: []const u8 };
