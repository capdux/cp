// Source: npm/constant-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 5 -> CP LOC: 6 (120.0%)
const std = @import("std");
import { Options as NoCaseOptions, split, freeWords } from "../../no-case/src/index.cp";
import { upperCase, localeUpperCase } from "../../upper-case/src/index.cp";
pub const Options = NoCaseOptions;
pub fn constantCase(alloc: std.mem.Allocator, input: []const u8, options: Options): ![]u8 { const ws = try split(alloc, input, options); defer freeWords(alloc, ws); let out: std.ArrayListUnmanaged(u8) = .empty; errdefer out.deinit(alloc); for (i of 0..ws.len) { if (i > 0) try out.append(alloc, '_'); const u = if (options.locale.len > 0) try localeUpperCase(alloc, ws[i], options.locale) else try upperCase(alloc, ws[i]); defer unsafe { alloc.free(u); } try out.appendSlice(alloc, u); } return out.toOwnedSlice(alloc); }
