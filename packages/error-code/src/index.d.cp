// Type definitions for CP

export class FmtCursor {
    buf: &mut MessageBuf,
    cursor: usize,
    fn new(buf: &mut MessageBuf): FmtCursor;
    fn len(): usize;
    fn remaining(): usize;
    fn writeStr(_: auto, text: &[]u8);
    fn writeByte(_: auto, b: u8);
    fn writeInt(_: auto, val: CInt);
    fn asStr(): &[]u8;
}

export fn genericMapErrorCode(code: CInt): &[]u8;
export fn writeMessageBuf(out: &mut MessageBuf, text: &[]u8): &[]u8;
export fn writeFallbackCode(out: &mut MessageBuf, code: CInt): &[]u8;
export fn newMessageBuf(): MessageBuf;
export fn sliceEq(a: &[]u8, b: &[]u8): bool;
export fn mapPosixCode(code: CInt): (&[]u8)?;
export fn setLastPosixError(code: CInt);
export fn getLastPosixError(): CInt;
export fn setLastSystemError(code: CInt);
export fn getLastSystemError(): CInt;
export fn posixMessage(code: CInt, out: &mut MessageBuf): &[]u8;
export fn posixIsWouldBlock(code: CInt): bool;
export fn windowsIsWouldBlock(code: CInt): bool;
export class Category {
    name: &[]u8,
    id: u64,
    messageFn: MessageFn,
    equivalentFn: EquivalentFn,
    isWouldBlockFn: IsWouldBlockFn,
    fn new(name: &[]u8, id: u64, messageFn: MessageFn, equivalentFn: EquivalentFn, isWouldBlockFn: IsWouldBlockFn): Category;
    fn sameCategory(other: Category): bool;
}

export fn posixEquivalent(code: CInt, other: ErrorCode): bool;
export fn systemEquivalent(code: CInt, other: ErrorCode): bool;
export class ErrorCode {
    code: CInt,
    cat: Category,
    fn new(code: CInt, cat: Category): ErrorCode;
    fn newPosix(code: CInt): ErrorCode;
    fn newSystem(code: CInt): ErrorCode;
    fn lastPosix(): ErrorCode;
    fn lastSystem(): ErrorCode;
    fn fromRawOsError(raw: CInt?): ErrorCode;
    fn rawCode(): CInt;
    fn category(): Category;
    fn isWouldBlock(): bool;
    fn eq(other: ErrorCode): bool;
    fn hash(): u64;
    fn message(out: &mut MessageBuf): &[]u8;
    fn formatDisplay(out: &mut MessageBuf): &[]u8;
    fn formatDebug(out: &mut MessageBuf): &[]u8;
}

export class CategoryVariant {
    code: CInt,
    msg: &[]u8,
    fn new(code: CInt, msg: &[]u8): CategoryVariant;
}

export fn nextCategoryId(): u64;
export class CustomCategoryDef {
    name: &[]u8,
    id: u64,
    variants: [64]CategoryVariant,
    variant_count: usize,
    would_block_code: CInt?,
    fn new(name: &[]u8): CustomCategoryDef;
    fn addVariant(_: auto, code: CInt, msg: &[]u8): bool;
    fn setWouldBlockCode(_: auto, code: CInt);
    fn mapCode(code: CInt): (&[]u8)?;
    fn formatMessage(code: CInt, out: &mut MessageBuf): &[]u8;
    fn isWouldBlockCode(code: CInt): bool;
    fn makeError(code: CInt): CustomErrorCode;
    fn formatDisplay(code: CInt, out: &mut MessageBuf): &[]u8;
    fn variantCount(): usize;
}

export class CustomErrorCode {
    code: CInt,
    category_id: u64,
    category_name: &[]u8,
    fn rawCode(): CInt;
    fn eq(other: CustomErrorCode): bool;
    fn eqErrorCode(other: ErrorCode): bool;
}

export class ErrorResult {
    ok_val: T?,
    err_val: ErrorCode?,
    fn ok(val: T): ErrorResult<T>;
    fn err(code: ErrorCode): ErrorResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn okValue(): T?;
    fn errValue(): ErrorCode?;
}

export fn posixError(code: CInt): ErrorCode;
export fn systemError(code: CInt): ErrorCode;
export fn isWouldBlockForPlatform(code: CInt, is_windows: bool, is_darwin: bool): bool;
