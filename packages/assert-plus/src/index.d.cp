// Type definitions for CP

export class AssertionFailure {
    message: &[]u8,
    actual: &[]u8,
    expected: &[]u8,
    operator: &[]u8,
}

export union Value {
    bool_val: bool,
    func_val: usize,
    string_val: &[]u8,
    object_val: usize,
    number_val: f64,
    buffer_val: &[]u8,
    array_val: &[]Value,
    stream_val: usize,
    date_val: i64,
    regexp_val: &[]u8,
    null_val: u8,
    undefined_val: u8,
    fn typeName(): &[]u8;
    fn className(): &[]u8;
    fn isNullOrUndefined(): bool;
    fn eql(other: Value): bool;
}

export fn isHexDigit(c: u8): bool;
export fn isUuid(s: &[]u8): bool;
export fn capitalize(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn formatAssertionMessage(allocator: std.mem.Allocator, name: &[]u8, expected: &[]u8): ![]u8;
export enum TypeKind {
    bool_t,
    func_t,
    string_t,
    object_t,
    number_t,
    finite_t,
    buffer_t,
    array_t,
    stream_t,
    date_t,
    regexp_t,
    uuid_t
}

export class AssertPlus {
    ndebug: bool,
    last_failure: AssertionFailure?,
    fn init(ndebug: bool): AssertPlus;
    fn fromEnv(): AssertPlus;
    fn toss(_: auto, msg: &[]u8, expected: &[]u8, op: &[]u8, actual: &[]u8): bool ! AssertError;
    fn checkSingle(_: auto, kind: TypeKind, arg: Value, msg: &[]u8): bool ! AssertError;
    fn checkOptional(_: auto, kind: TypeKind, arg: Value, msg: &[]u8): bool ! AssertError;
    fn checkArrayOf(_: auto, kind: TypeKind, arg: Value, msg: &[]u8): bool ! AssertError;
    fn checkOptionalArrayOf(_: auto, kind: TypeKind, arg: Value, msg: &[]u8): bool ! AssertError;
    fn ok(_: auto, arg: bool, msg: &[]u8): bool ! AssertError;
    fn equal(_: auto, a: Value, b: Value, msg: &[]u8): bool ! AssertError;
    fn notEqual(_: auto, a: Value, b: Value, msg: &[]u8): bool ! AssertError;
    fn strictEqual(_: auto, a: Value, b: Value, msg: &[]u8): bool ! AssertError;
    fn notStrictEqual(_: auto, a: Value, b: Value, msg: &[]u8): bool ! AssertError;
    fn fail(_: auto, msg: &[]u8): bool ! AssertError;
    fn assertBool(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn func(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn string(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn object(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn number(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn finite(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn buffer(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn array(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn stream(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn date(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn regexp(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn uuid(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalBool(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalFunc(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalString(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalObject(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalNumber(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalFinite(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalBuffer(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArray(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalStream(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalDate(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalRegexp(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalUuid(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfBool(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfFunc(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfString(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfObject(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfNumber(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfFinite(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfBuffer(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfArray(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfStream(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfDate(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfRegexp(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn arrayOfUuid(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfBool(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfFunc(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfString(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfObject(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfNumber(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfFinite(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfBuffer(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfArray(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfStream(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfDate(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfRegexp(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
    fn optionalArrayOfUuid(_: auto, arg: Value, msg: &[]u8): bool ! AssertError;
}

export fn setExports(ndebug: bool): AssertPlus;
export fn ok(arg: bool, msg: &[]u8): bool ! AssertError;
export fn equal(a: Value, b: Value, msg: &[]u8): bool ! AssertError;
export fn notEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;
export fn strictEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;
export fn notStrictEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;
export fn fail(msg: &[]u8): bool ! AssertError;
export fn assertBool(arg: Value, msg: &[]u8): bool ! AssertError;
export fn func(arg: Value, msg: &[]u8): bool ! AssertError;
export fn assertString(arg: Value, msg: &[]u8): bool ! AssertError;
export fn object(arg: Value, msg: &[]u8): bool ! AssertError;
export fn number(arg: Value, msg: &[]u8): bool ! AssertError;
export fn finite(arg: Value, msg: &[]u8): bool ! AssertError;
export fn buffer(arg: Value, msg: &[]u8): bool ! AssertError;
export fn array(arg: Value, msg: &[]u8): bool ! AssertError;
export fn stream(arg: Value, msg: &[]u8): bool ! AssertError;
export fn date(arg: Value, msg: &[]u8): bool ! AssertError;
export fn regexp(arg: Value, msg: &[]u8): bool ! AssertError;
export fn uuid(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalBool(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalFunc(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalString(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalObject(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalNumber(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalFinite(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalBuffer(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArray(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalStream(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalDate(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalRegexp(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalUuid(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfBool(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfFunc(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfString(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfObject(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfNumber(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfFinite(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfBuffer(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfArray(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfStream(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfDate(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfRegexp(arg: Value, msg: &[]u8): bool ! AssertError;
export fn arrayOfUuid(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfBool(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfFunc(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfString(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfObject(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfNumber(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfFinite(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfBuffer(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfArray(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfStream(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfDate(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfRegexp(arg: Value, msg: &[]u8): bool ! AssertError;
export fn optionalArrayOfUuid(arg: Value, msg: &[]u8): bool ! AssertError;
