// Source: npm/snake-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 5 -> CP LOC: 6 (120.0%)
const std = @import("std");
import { Options as NoCaseOptions, noCaseWithDelimiter } from "../../no-case/src/index.cp";
pub const Options = NoCaseOptions;
pub fn snakeCase(alloc: std.mem.Allocator, input: []const u8) -> ![]u8 { return noCaseWithDelimiter(alloc, input, "_", Options{}); }
pub fn snakeCaseWithOptions(alloc: std.mem.Allocator, input: []const u8, options: Options) -> ![]u8 { return noCaseWithDelimiter(alloc, input, "_", options); }
