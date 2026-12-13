// Type definitions for CP

export enum ErrorKind {
    None,
    Validation,
    NotFound,
    Overflow,
    OutOfRange,
    InvalidUtf8
}

export class ConfigValueError {
    kind: ErrorKind,
    message: &[]u8,
    input: (&[]u8)?,
    fn none(): ConfigValueError;
    fn validation(msg: &[]u8, input: (&[]u8)?): ConfigValueError;
    fn notFound(msg: &[]u8, input: (&[]u8)?): ConfigValueError;
    fn overflow(msg: &[]u8, input: (&[]u8)?): ConfigValueError;
    fn outOfRange(msg: &[]u8, input: (&[]u8)?): ConfigValueError;
    fn invalidUtf8(msg: &[]u8, input: (&[]u8)?): ConfigValueError;
    fn isNone(): bool;
    fn isValidation(): bool;
    fn isNotFound(): bool;
    fn isOverflow(): bool;
    fn isOutOfRange(): bool;
    fn isInvalidUtf8(): bool;
    fn eql(other: ConfigValueError): bool;
}

export enum Suffix {
    Kibi,
    Mebi,
    Gibi
}

export class IntegerResult {
    value: Integer,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class I64Result {
    value: i64,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class U64Result {
    value: u64,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class I32Result {
    value: i32,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class U32Result {
    value: u32,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class UsizeResult {
    value: usize,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class IsizeResult {
    value: isize,
    err: ConfigValueError,
    fn isOk(): bool;
}

export fn parseLikeGit(input: &[]u8): i64?;
export class Integer {
    value: i64,
    suffix: Suffix?,
    fn defaultVal(): Integer;
    fn init(val: i64, suf: Suffix?): Integer;
    fn tryFromBytes(input: &[]u8): IntegerResult;
    fn tryFromStr(s: &[]u8): IntegerResult;
    fn toDecimal(): i64?;
    fn fromBytesI64(input: &[]u8): I64Result;
    fn fromBytesU64(input: &[]u8): U64Result;
    fn fromBytesI32(input: &[]u8): I32Result;
    fn fromBytesU32(input: &[]u8): U32Result;
    fn fromBytesUsize(input: &[]u8): UsizeResult;
    fn fromBytesIsize(input: &[]u8): IsizeResult;
    fn formatInto(buf: []u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): ([]u8)?;
    fn eql(other: Integer): bool;
    fn cmp(other: Integer): i8;
}

export class BooleanResult {
    value: Boolean,
    err: ConfigValueError,
    fn isOk(): bool;
}

export fn parseTrue(val: &[]u8): bool;
export fn parseFalse(val: &[]u8): bool;
export class Boolean {
    value: bool,
    fn defaultVal(): Boolean;
    fn fromBool(val: bool): Boolean;
    fn tryFromBytes(input: &[]u8): BooleanResult;
    fn tryFromStr(s: &[]u8): BooleanResult;
    fn isTrue(): bool;
    fn toBool(): bool;
    fn asStr(): &[]u8;
    fn eql(other: Boolean): bool;
    fn cmp(other: Boolean): i8;
}

export class Rgb {
    r: u8,
    g: u8,
    b: u8,
    fn eql(other: Rgb): bool;
}

export enum ColorNameKind {
    Normal,
    Default,
    Black,
    BrightBlack,
    Red,
    BrightRed,
    Green,
    BrightGreen,
    Yellow,
    BrightYellow,
    Blue,
    BrightBlue,
    Magenta,
    BrightMagenta,
    Cyan,
    BrightCyan,
    White,
    BrightWhite,
    Ansi,
    Rgb
}

export class ColorName {
    kind: ColorNameKind,
    ansi: u8,
    rgb: Rgb,
    fn normal(): ColorName;
    fn defaultColor(): ColorName;
    fn black(): ColorName;
    fn brightBlack(): ColorName;
    fn red(): ColorName;
    fn brightRed(): ColorName;
    fn green(): ColorName;
    fn brightGreen(): ColorName;
    fn yellow(): ColorName;
    fn brightYellow(): ColorName;
    fn blue(): ColorName;
    fn brightBlue(): ColorName;
    fn magenta(): ColorName;
    fn brightMagenta(): ColorName;
    fn cyan(): ColorName;
    fn brightCyan(): ColorName;
    fn white(): ColorName;
    fn brightWhite(): ColorName;
    fn fromAnsi(idx: u8): ColorName;
    fn fromRgb(r: u8, g: u8, b: u8): ColorName;
    fn eql(other: ColorName): bool;
    fn formatInto(buf: []u8): &[]u8;
    fn fromStr(s: &[]u8): ColorNameResult;
    fn tryFromBytes(input: &[]u8): ColorNameResult;
}

export class ColorNameResult {
    value: ColorName,
    err: ConfigValueError,
    fn isOk(): bool;
}

export fn parseHexColor(hex: &[]u8): Rgb?;
export class Attribute {
    bits: u32,
    fn empty(): Attribute;
    fn fromBits(raw: u32): Attribute?;
    fn isEmpty(): bool;
    fn contains(other: Attribute): bool;
    fn bitor(other: Attribute): Attribute;
    fn bitand(other: Attribute): Attribute;
    fn eql(other: Attribute): bool;
    fn fromStr(input: &[]u8): AttributeResult;
    fn tryFromBytes(input: &[]u8): AttributeResult;
    fn toString(alloc: std.mem.Allocator): ([]u8)?;
}

export class AttributeResult {
    value: Attribute,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class ColorResult {
    value: Color,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class Color {
    foreground: ColorName?,
    background: ColorName?,
    attributes: Attribute,
    fn defaultVal(): Color;
    fn tryFromBytes(input: &[]u8): ColorResult;
    fn tryFromStr(s: &[]u8): ColorResult;
    fn eql(other: Color): bool;
    fn toString(alloc: std.mem.Allocator): ([]u8)?;
}

export class InterpolateContext {
    git_install_dir: (&[]u8)?,
    home_dir: (&[]u8)?,
    home_for_user: HomeForUserFn?,
    fn defaultVal(): InterpolateContext;
}

export fn homeForUser(username: &[]u8, alloc: std.mem.Allocator): ([]u8)?;
export class PathInterpolateResult {
    path: ([]u8)?,
    err: ConfigValueError,
    fn isOk(): bool;
}

export class Path {
    value: &[]u8,
    is_optional: bool,
    fn fromBytes(input: &[]u8): Path;
    fn fromStr(input: &[]u8): Path;
    fn asBytes(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: Path): bool;
    fn interpolate(alloc: std.mem.Allocator, ctx: InterpolateContext): PathInterpolateResult;
}

