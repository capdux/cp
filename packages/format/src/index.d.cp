// Type definitions for CP

export fn argAsInt(arg: FormatArg): i64;
export fn argAsFloat(arg: FormatArg): f64;
export fn appendArgStr(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;
export fn appendArgJson(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;
export fn appendFixedFloat(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), raw: f64, prec: usize, leading_zero: bool): !void;
export fn format(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;
export fn vsprintf(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;
