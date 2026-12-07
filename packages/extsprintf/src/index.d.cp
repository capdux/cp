// Type definitions for CP

export class ExceptionInfo {
    name: &[]u8,
    stack: &[]u8,
    cause: (&ExceptionInfo)?,
}

export class SpecMatch {
    prefix_end: usize,
    spec_end: usize,
    flags_start: usize,
    flags_end: usize,
    width: usize,
    has_precision: bool,
    conversion: u8,
}

export fn isFlagChar(c: u8): bool;
export fn isLengthMod(c: u8): bool;
export fn isConversionChar(c: u8): bool;
export fn matchNextSpecifier(fmt: &[]u8): SpecMatch?;
export fn formatError(allocator: std.mem.Allocator, fmtstr: &[]u8, convposn: usize, curconv: &[]u8, reason: &[]u8): ![]u8;
export fn doPad(allocator: std.mem.Allocator, chr: u8, width: usize, left: bool, str: &[]u8): ![]u8;
export fn dumpException(allocator: std.mem.Allocator, ex: &ExceptionInfo): ![]u8;
export fn formatFloatCompact(allocator: std.mem.Allocator, val: f64): ![]u8;
export fn formatArgAsString(allocator: std.mem.Allocator, arg: FormatArg): ![]u8;
export fn formatArgAsInspect(allocator: std.mem.Allocator, arg: FormatArg): ![]u8;
export fn argToFloorInt(arg: FormatArg): i64;
export fn argToHex(allocator: std.mem.Allocator, arg: FormatArg): ![]u8;
export fn setErrMsg(allocator: std.mem.Allocator, err_msg_out: (&mut ([]u8)?)?, ofmt: &[]u8, convposn: usize, curconv: &[]u8, reason: &[]u8);
export fn sprintfWithError(allocator: std.mem.Allocator, ofmt: &[]u8, args: &[]FormatArg, err_msg_out: (&mut ([]u8)?)?): []u8 ! SprintfError;
export fn sprintf(allocator: std.mem.Allocator, ofmt: &[]u8, args: &[]FormatArg): []u8 ! SprintfError;
export fn fprintf(allocator: std.mem.Allocator, out_buf: &mut std.ArrayListUnmanaged(u8), ofmt: &[]u8, args: &[]FormatArg): void ! SprintfError;
export fn printf(allocator: std.mem.Allocator, ofmt: &[]u8, args: &[]FormatArg): void ! SprintfError;
