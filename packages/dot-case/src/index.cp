// Source: npm/dot-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 6 -> CP LOC: 6 (100.0%)
const std = @import("std");
import { Options as NoCaseOptions, noCaseWithDelimiter } from "../../no-case/src/index.cp";
pub const Options = NoCaseOptions;
pub fn dotCase(alloc: std.mem.Allocator, input: []const u8) -> ![]u8 { return noCaseWithDelimiter(alloc, input, ".", Options{}); }
pub fn dotCaseWithOptions(alloc: std.mem.Allocator, input: []const u8, options: Options) -> ![]u8 { return noCaseWithDelimiter(alloc, input, ".", options); }
