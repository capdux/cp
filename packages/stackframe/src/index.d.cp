// Type definitions for CP

export fn isNumberString(s: &[]u8): bool;
export fn capitalize(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export class StackFrameOptions {
    isConstructor: bool?,
    isEval: bool?,
    isNative: bool?,
    isToplevel: bool?,
    columnNumber: i64?,
    lineNumber: i64?,
    fileName: (&[]u8)?,
    functionName: (&[]u8)?,
    source: (&[]u8)?,
    args: (&[]&[]u8)?,
    evalOrigin: (&StackFrame)?,
}

export class ParsedStackFrame {
    allocator: std.mem.Allocator,
    frame: StackFrame,
    owned_args: (&[]&[]u8)?,
    fn deinit(_: auto);
}

export class StackFrame {
    isConstructor: bool?,
    isEval: bool?,
    isNative: bool?,
    isToplevel: bool?,
    columnNumber: i64?,
    lineNumber: i64?,
    fileName: (&[]u8)?,
    functionName: (&[]u8)?,
    source: (&[]u8)?,
    args: (&[]&[]u8)?,
    evalOrigin: (&StackFrame)?,
    fn empty(): StackFrame;
    fn init(opts: StackFrameOptions): StackFrame;
    fn getIsConstructor(): bool?;
    fn setIsConstructor(_: auto, v: bool);
    fn getIsEval(): bool?;
    fn setIsEval(_: auto, v: bool);
    fn getIsNative(): bool?;
    fn setIsNative(_: auto, v: bool);
    fn getIsToplevel(): bool?;
    fn setIsToplevel(_: auto, v: bool);
    fn getColumnNumber(): i64?;
    fn setColumnNumber(_: auto, v: i64);
    fn setColumnNumberFromString(_: auto, s: &[]u8): !void;
    fn getLineNumber(): i64?;
    fn setLineNumber(_: auto, v: i64);
    fn setLineNumberFromString(_: auto, s: &[]u8): !void;
    fn getFileName(): (&[]u8)?;
    fn setFileName(_: auto, v: &[]u8);
    fn getFunctionName(): (&[]u8)?;
    fn setFunctionName(_: auto, v: &[]u8);
    fn getSource(): (&[]u8)?;
    fn setSource(_: auto, v: &[]u8);
    fn getArgs(): (&[]&[]u8)?;
    fn setArgs(_: auto, v: &[]&[]u8);
    fn getEvalOrigin(): (&StackFrame)?;
    fn setEvalOrigin(_: auto, v: &StackFrame);
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn fromString(allocator: std.mem.Allocator, str: &[]u8): !ParsedStackFrame;
}

export class TrailingColonMatch {
    colon_idx: usize,
    value: i64,
}

export fn parseTrailingDigitsColon(s: &[]u8): TrailingColonMatch?;
