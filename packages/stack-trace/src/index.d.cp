// Type definitions for CP

export class ErrorLike {
    stack: (&[]u8)?,
}

export class CallSiteProperties {
    this_val: (&[]u8)?,
    typeName: (&[]u8)?,
    functionName: (&[]u8)?,
    methodName: (&[]u8)?,
    fileName: (&[]u8)?,
    lineNumber: i64?,
    columnNumber: i64?,
    function_val: (&[]u8)?,
    evalOrigin: (&[]u8)?,
    topLevel: bool?,
    eval_flag: bool?,
    native_flag: bool?,
    constructor_flag: bool?,
}

export class CallSite {
    this_val: (&[]u8)?,
    typeName: (&[]u8)?,
    functionName: (&[]u8)?,
    methodName: (&[]u8)?,
    fileName: (&[]u8)?,
    lineNumber: i64?,
    columnNumber: i64?,
    function_val: (&[]u8)?,
    evalOrigin: (&[]u8)?,
    topLevel: bool?,
    eval_flag: bool?,
    native_flag: bool?,
    constructor_flag: bool?,
    fn init(props: CallSiteProperties): CallSite;
    fn getThis(): (&[]u8)?;
    fn getTypeName(): (&[]u8)?;
    fn getFunctionName(): (&[]u8)?;
    fn getMethodName(): (&[]u8)?;
    fn getFileName(): (&[]u8)?;
    fn getLineNumber(): i64?;
    fn getColumnNumber(): i64?;
    fn getFunction(): (&[]u8)?;
    fn getEvalOrigin(): (&[]u8)?;
    fn isTopLevel(): bool?;
    fn isEval(): bool?;
    fn isNative(): bool?;
    fn isConstructor(): bool?;
}

export fn createParsedCallSite(properties: CallSiteProperties): CallSite;
export fn isAsciiDigit(ch: u8): bool;
export fn isAsciiSpace(ch: u8): bool;
export fn hasColonWhitespace(s: &[]u8): bool;
export fn isExcludedScheme(s: &[]u8): bool;
export fn isDashedSeparator(line: &[]u8): bool;
export fn parseSourceLocation(input: &[]u8): SourceLoc?;
export fn parseAtLine(line: &[]u8): CallSite?;
export fn parseStack(allocator: std.mem.Allocator, stack: &[]u8): ![]CallSite;
export fn parse(allocator: std.mem.Allocator, err: ErrorLike): ![]CallSite;
export fn getFromStack(allocator: std.mem.Allocator, stack: &[]u8, below_fn: (&[]u8)?): ![]CallSite;
export fn get(allocator: std.mem.Allocator, below_fn: (&[]u8)?): ![]CallSite;
