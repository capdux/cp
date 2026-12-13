// Type definitions for CP

export enum CaseOrder {
    Less,
    Equal,
    Greater
}

export fn uncasedEq(a: &[]u8, b: &[]u8): bool;
export fn uncasedCmp(a: &[]u8, b: &[]u8): CaseOrder;
export fn uncasedStartsWith(haystack: &[]u8, prefix: &[]u8): bool;
export fn uncasedEndsWith(haystack: &[]u8, suffix: &[]u8): bool;
export fn uncasedHash(s: &[]u8): u64;
export fn toLowerAlloc(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperAlloc(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export class UncasedStr {
    inner: &[]u8,
    fn new(s: &[]u8): UncasedStr;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eq(other: UncasedStr): bool;
    fn eqStr(other: &[]u8): bool;
    fn cmp(other: UncasedStr): CaseOrder;
    fn hasPrefix(prefix: &[]u8): bool;
    fn hasSuffix(suffix: &[]u8): bool;
    fn trimmed(): UncasedStr;
    fn slice(start: usize, end: usize): UncasedStr;
    fn sliceFrom(start: usize): UncasedStr;
    fn hash(): u64;
    fn toOwned(alloc: std.mem.Allocator): !Uncased;
    fn toBorrowed(): Uncased;
}

export class Uncased {
    inner: &[]u8,
    owned: bool,
    fn fromBorrowed(s: &[]u8): Uncased;
    fn fromOwned(alloc: std.mem.Allocator, s: &[]u8): !Uncased;
    fn adopt(buf: &[]u8): Uncased;
    fn empty(): Uncased;
    fn asStr(): &[]u8;
    fn asUncasedStr(): UncasedStr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isOwned(): bool;
    fn eq(other: Uncased): bool;
    fn eqStr(other: &[]u8): bool;
    fn cmp(other: Uncased): CaseOrder;
    fn hasPrefix(prefix: &[]u8): bool;
    fn hasSuffix(suffix: &[]u8): bool;
    fn hash(): u64;
    fn clone(alloc: std.mem.Allocator): !Uncased;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ProfileTag {
    Default = 0,
    Global = 1,
    Custom = 3
}

export class Profile {
    inner: Uncased,
    fn Default(): Profile;
    fn Global(): Profile;
    fn constNew(name: &[]u8): Profile;
    fn new(alloc: std.mem.Allocator, name: &[]u8): !Profile;
    fn fromUncased(u: Uncased): Profile;
    fn custom(name: &[]u8): Profile;
    fn fromEnvSlice(alloc: std.mem.Allocator, key: &[]u8, env_keys: &[]&[]u8, env_vals: &[]&[]u8): !Profile?;
    fn fromEnv(alloc: std.mem.Allocator, key: &[]u8): !Profile?;
    fn fromEnvOr(alloc: std.mem.Allocator, var_name: &[]u8, fallback: Profile): !Profile;
    fn asStr(): &[]u8;
    fn asUncasedStr(): UncasedStr;
    fn hasPrefix(prefix: &[]u8): bool;
    fn isDefault(): bool;
    fn isGlobal(): bool;
    fn isCustom(): bool;
    fn profileTag(): ProfileTag;
    fn eq(other: Profile): bool;
    fn eqStr(other: &[]u8): bool;
    fn cmp(other: Profile): CaseOrder;
    fn hash(): u64;
    fn clone(alloc: std.mem.Allocator): !Profile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SourceLocation {
    file: &[]u8,
    line: u32,
    column: u32,
    owned: bool,
    fn init(file: &[]u8, line: u32, column: u32): SourceLocation;
    fn initOwned(alloc: std.mem.Allocator, file: &[]u8, line: u32, column: u32): !SourceLocation;
    fn eq(other: SourceLocation): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !SourceLocation;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SourceKind {
    File,
    Code,
    Custom
}

export class Source {
    kind: SourceKind,
    path_str: &[]u8,
    code_loc: SourceLocation,
    custom_str: &[]u8,
    owned: bool,
    fn file(path: &[]u8): Source;
    fn fileOwned(alloc: std.mem.Allocator, path: &[]u8): !Source;
    fn code(loc: SourceLocation): Source;
    fn custom(text: &[]u8): Source;
    fn customOwned(alloc: std.mem.Allocator, text: &[]u8): !Source;
    fn filePath(): (&[]u8)?;
    fn codeLocation(): SourceLocation?;
    fn customStr(): (&[]u8)?;
    fn eq(other: Source): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !Source;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum InterpolaterKind {
    Default,
    Env,
    Custom
}

export fn defaultInterpolater(alloc: std.mem.Allocator, profile: Profile, keys: &[]&[]u8): ![]u8;
export fn envInterpolater(alloc: std.mem.Allocator, profile: Profile, keys: &[]&[]u8): ![]u8;
export class Metadata {
    name: &[]u8,
    name_owned: bool,
    source: Source?,
    provide_location: SourceLocation?,
    interp_kind: InterpolaterKind,
    custom_interp: InterpolaterFn?,
    fn Default(): Metadata;
    fn named(name: &[]u8): Metadata;
    fn namedOwned(alloc: std.mem.Allocator, name: &[]u8): !Metadata;
    fn from(name: &[]u8, source: Source): Metadata;
    fn fromOwned(alloc: std.mem.Allocator, name: &[]u8, source: Source): !Metadata;
    fn copySelf(): Metadata;
    fn withSource(source: Source): Metadata;
    fn withProvideLocation(loc: SourceLocation): Metadata;
    fn withEnvInterpolater(): Metadata;
    fn withInterpolater(f: InterpolaterFn): Metadata;
    fn interpolate(alloc: std.mem.Allocator, profile: Profile, keys: &[]&[]u8): ![]u8;
    fn eq(other: Metadata): bool;
    fn clone(alloc: std.mem.Allocator): !Metadata;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Tag {
    raw: u64,
    fn Default(): Tag;
    fn fromParts(metadata_id: u64, ptag: ProfileTag): Tag;
    fn fromRaw(raw: u64): Tag;
    fn next(): Tag;
    fn toRaw(): u64;
    fn metadataId(): u64;
    fn profileTag(): ProfileTag;
    fn forProfile(prof: Profile): Tag;
    fn isDefault(): bool;
    fn profile(): Profile?;
    fn eq(other: Tag): bool;
    fn eqExact(other: Tag): bool;
    fn cmp(other: Tag): CaseOrder;
    fn hash(): u64;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class TagMapEntry {
    tag: Tag,
    value: V,
}

export class TagMap {
    entries: std.ArrayList(TagMapEntry<V>),
    fn init(): TagMap<V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn items(): &[]TagMapEntry<V>;
    fn findIndex(tag: Tag): usize?;
    fn lowerBound(tag: Tag): usize;
    fn insert(_: auto, alloc: std.mem.Allocator, tag: Tag, value: V): !V?;
    fn get(tag: Tag): V?;
    fn getPtr(_: auto, tag: Tag): *V!?;
    fn contains(tag: Tag): bool;
    fn remove(_: auto, tag: Tag): V?;
    fn clear(_: auto);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum EscapeErrorKind {
    InvalidCharInString,
    InvalidEscape,
    InvalidHexEscape,
    InvalidEscapeValue,
    UnterminatedString
}

export class EscapeError {
    kind: EscapeErrorKind,
    pos: usize,
    ch: u21,
    code_val: u32,
    fn invalidChar(pos: usize, ch: u21): EscapeError;
    fn invalidEscape(pos: usize, ch: u21): EscapeError;
    fn invalidHexEscape(pos: usize, ch: u21): EscapeError;
    fn invalidEscapeValue(pos: usize, val: u32): EscapeError;
    fn unterminated(pos: usize): EscapeError;
    fn eq(other: EscapeError): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class EscapeResult {
    ok: bool,
    text: &[]u8,
    owned: bool,
    err: EscapeError,
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn escape(alloc: std.mem.Allocator, input: &[]u8): !EscapeResult;
export fn quoteString(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn needsEscaping(input: &[]u8): bool;
export enum ActualKind {
    Bool,
    Unsigned,
    Signed,
    Float,
    Char,
    Str,
    Bytes,
    Unit,
    Option,
    NewtypeStruct,
    Seq,
    Map,
    Enum,
    UnitVariant,
    NewtypeVariant,
    TupleVariant,
    StructVariant,
    Other
}

export class Actual {
    kind: ActualKind,
    bool_val: bool,
    u128_val: u128,
    i128_val: i128,
    f64_val: f64,
    char_val: u21,
    str_val: &[]u8,
    bytes_val: &[]u8,
    owned: bool,
    fn fromBool(v: bool): Actual;
    fn fromUnsigned(v: u128): Actual;
    fn fromSigned(v: i128): Actual;
    fn fromFloat(v: f64): Actual;
    fn fromChar(v: u21): Actual;
    fn fromStr(v: &[]u8): Actual;
    fn fromStrOwned(alloc: std.mem.Allocator, v: &[]u8): !Actual;
    fn fromBytes(v: &[]u8): Actual;
    fn unit(): Actual;
    fn option(): Actual;
    fn newtypeStruct(): Actual;
    fn seq(): Actual;
    fn map(): Actual;
    fn enumKind(): Actual;
    fn unitVariant(): Actual;
    fn newtypeVariant(): Actual;
    fn tupleVariant(): Actual;
    fn structVariant(): Actual;
    fn other(name: &[]u8): Actual;
    fn eq(o: Actual): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !Actual;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OneOf {
    items: &[]&[]u8,
    fn init(items: &[]&[]u8): OneOf;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum ErrorKindTag {
    Message,
    InvalidType,
    InvalidValue,
    InvalidLength,
    UnknownVariant,
    UnknownField,
    MissingField,
    DuplicateField,
    ISizeOutOfRange,
    USizeOutOfRange,
    Unsupported,
    UnsupportedKey
}

export class Kind {
    tag: ErrorKindTag,
    actual: Actual,
    text: &[]u8,
    text_owned: bool,
    expected: &[]u8,
    expected_owned: bool,
    expected_list: &[]&[]u8,
    length_val: usize,
    isize_val: isize,
    usize_val: usize,
    fn message(msg: &[]u8): Kind;
    fn messageOwned(alloc: std.mem.Allocator, msg: &[]u8): !Kind;
    fn invalidType(actual: Actual, expected: &[]u8): Kind;
    fn invalidValue(actual: Actual, expected: &[]u8): Kind;
    fn invalidLength(len: usize, expected: &[]u8): Kind;
    fn unknownVariant(variant: &[]u8, expected: &[]&[]u8): Kind;
    fn unknownField(field: &[]u8, expected: &[]&[]u8): Kind;
    fn missingField(field: &[]u8): Kind;
    fn missingFieldOwned(alloc: std.mem.Allocator, field: &[]u8): !Kind;
    fn duplicateField(field: &[]u8): Kind;
    fn isizeOutOfRange(v: isize): Kind;
    fn usizeOutOfRange(v: usize): Kind;
    fn unsupported(actual: Actual): Kind;
    fn unsupportedKey(actual: Actual, expected: &[]u8): Kind;
    fn eq(other: Kind): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !Kind;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FigmentDiagnostic {
    tag: Tag,
    profile: Profile?,
    metadata: Metadata?,
    path: std.ArrayList([]const u8),
    path_owned: bool,
    kind: Kind,
    prev: *FigmentDiagnostic!?,
    fn fromKind(kind: Kind): FigmentDiagnostic;
    fn fromMessage(msg: &[]u8): FigmentDiagnostic;
    fn fromMessageOwned(alloc: std.mem.Allocator, msg: &[]u8): !FigmentDiagnostic;
    fn missingField(field: &[]u8): FigmentDiagnostic;
    fn missingFieldOwned(alloc: std.mem.Allocator, field: &[]u8): !FigmentDiagnostic;
    fn invalidType(actual: Actual, expected: &[]u8): FigmentDiagnostic;
    fn invalidValue(actual: Actual, expected: &[]u8): FigmentDiagnostic;
    fn invalidLength(len: usize, expected: &[]u8): FigmentDiagnostic;
    fn unknownField(field: &[]u8, expected: &[]&[]u8): FigmentDiagnostic;
    fn unknownVariant(variant: &[]u8, expected: &[]&[]u8): FigmentDiagnostic;
    fn duplicateField(field: &[]u8): FigmentDiagnostic;
    fn missing(): bool;
    fn prefixInPlace(_: auto, alloc: std.mem.Allocator, key: &[]u8): !void;
    fn appendPath(_: auto, alloc: std.mem.Allocator, dot_path: &[]u8): !void;
    fn retag(_: auto, tag: Tag);
    fn resolve(_: auto, alloc: std.mem.Allocator, metadata_map: TagMap<Metadata>, selected_profile: Profile): !void;
    fn chain(alloc: std.mem.Allocator, next_err: FigmentDiagnostic): !FigmentDiagnostic;
    fn count(): usize;
    fn iter(_: auto): ErrorIter;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !FigmentDiagnostic;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorIter {
    current: *&FigmentDiagnostic!?,
    fn next(_: auto): *&FigmentDiagnostic!?;
}

export enum Empty {
    None,
    Unit
}

export enum NumKind {
    U8,
    U16,
    U32,
    U64,
    U128,
    USize,
    I8,
    I16,
    I32,
    I64,
    I128,
    ISize,
    F32,
    F64
}

export class Num {
    kind: NumKind,
    u_val: u128,
    i_val: i128,
    f_val: f64,
    fn u8Val(v: u8): Num;
    fn u16Val(v: u16): Num;
    fn u32Val(v: u32): Num;
    fn u64Val(v: u64): Num;
    fn u128Val(v: u128): Num;
    fn usizeVal(v: usize): Num;
    fn i8Val(v: i8): Num;
    fn i16Val(v: i16): Num;
    fn i32Val(v: i32): Num;
    fn i64Val(v: i64): Num;
    fn i128Val(v: i128): Num;
    fn isizeVal(v: isize): Num;
    fn f32Val(v: f32): Num;
    fn f64Val(v: f64): Num;
    fn fromStr(raw: &[]u8): Num?;
    fn isUnsigned(): bool;
    fn isSigned(): bool;
    fn isFloat(): bool;
    fn toU32(): u32?;
    fn toU64(): u64?;
    fn toU128(): u128?;
    fn toU128Lossy(): u128?;
    fn toI64(): i64?;
    fn toI128(): i128?;
    fn toI128Lossy(): i128?;
    fn toF64(): f64?;
    fn toF64Lossy(): f64;
    fn toActual(): Actual;
    fn eq(other: Num): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class DictEntry {
    key: &[]u8,
    key_owned: bool,
    value: Value,
}

export class ProfileMapEntry {
    profile: Profile,
    dict: FigmentDict,
}

export class ProfileMap {
    entries: std.ArrayList(ProfileMapEntry),
    fn init(): ProfileMap;
    fn single(alloc: std.mem.Allocator, profile: Profile, dict: FigmentDict): !ProfileMap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn items(): &[]ProfileMapEntry;
    fn findIndex(profile: Profile): usize?;
    fn lowerBound(profile: Profile): usize;
    fn insert(_: auto, alloc: std.mem.Allocator, profile: Profile, dict: FigmentDict): !void;
    fn get(profile: Profile): FigmentDict?;
    fn getPtr(_: auto, profile: Profile): *FigmentDict!?;
    fn contains(profile: Profile): bool;
    fn remove(_: auto, alloc: std.mem.Allocator, profile: Profile): FigmentDict?;
    fn tagAll(_: auto, base_tag: Tag);
    fn clone(alloc: std.mem.Allocator): !ProfileMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ValueKind {
    String,
    Char,
    Bool,
    Num,
    Empty,
    Dict,
    Array
}

export class Value {
    kind: ValueKind,
    tag_val: Tag,
    str_val: &[]u8,
    str_owned: bool,
    char_val: u21,
    bool_val: bool,
    num_val: Num,
    empty_val: Empty,
    dict_val: FigmentDict,
    array_val: std.ArrayList(Value),
    fn fromStr(s: &[]u8): Value;
    fn fromStrOwned(alloc: std.mem.Allocator, s: &[]u8): !Value;
    fn adoptStr(buf: &[]u8): Value;
    fn fromChar(c: u21): Value;
    fn fromBool(b: bool): Value;
    fn fromNum(n: Num): Value;
    fn fromU8(v: u8): Value;
    fn fromU16(v: u16): Value;
    fn fromU32(v: u32): Value;
    fn fromU64(v: u64): Value;
    fn fromU128(v: u128): Value;
    fn fromUsize(v: usize): Value;
    fn fromI8(v: i8): Value;
    fn fromI16(v: i16): Value;
    fn fromI32(v: i32): Value;
    fn fromI64(v: i64): Value;
    fn fromI128(v: i128): Value;
    fn fromIsize(v: isize): Value;
    fn fromF32(v: f32): Value;
    fn fromF64(v: f64): Value;
    fn fromEmpty(e: Empty): Value;
    fn none(): Value;
    fn unit(): Value;
    fn fromDict(d: FigmentDict): Value;
    fn fromArray(arr: std.ArrayList(Value)): Value;
    fn emptyArray(): Value;
    fn tag(): Tag;
    fn setTag(_: auto, t: Tag);
    fn applyTagIfDefault(_: auto, t: Tag);
    fn find(alloc: std.mem.Allocator, path: &[]u8): !Value?;
    fn findRef(path: &[]u8): Value?;
    fn asStr(): (&[]u8)?;
    fn toChar(): u21?;
    fn toBool(): bool?;
    fn toNum(): Num?;
    fn toEmpty(): Empty?;
    fn asDict(): FigmentDict?;
    fn asArray(): (&[]Value)?;
    fn toU128(): u128?;
    fn toI128(): i128?;
    fn toF64(): f64?;
    fn toBoolLossy(): bool?;
    fn toNumLossy(): Num?;
    fn toActual(): Actual;
    fn eq(other: Value): bool;
    fn clone(alloc: std.mem.Allocator): !Value;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValueParser {
    input: &[]u8,
    pos: usize,
    depth: usize,
    fn init(input: &[]u8): ValueParser;
    fn isEof(): bool;
    fn peek(): u8?;
    fn remaining(): &[]u8;
    fn skipWhitespace(_: auto);
    fn eatByte(_: auto, expected: u8): bool;
    fn eatSlice(_: auto, lit: &[]u8): bool;
    fn parseQuotedString(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn parseCharLiteral(_: auto): u21?;
    fn parseKey(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn parseArray(_: auto, alloc: std.mem.Allocator): !Value?;
    fn parseDict(_: auto, alloc: std.mem.Allocator): !Value?;
    fn parseValueInner(_: auto, alloc: std.mem.Allocator): !Value?;
}

export fn parseValue(alloc: std.mem.Allocator, input: &[]u8): !Value;
export fn parseValueStrict(alloc: std.mem.Allocator, input: &[]u8): !Value?;
export class RelativePathBuf {
    orig: &[]u8,
    orig_owned: bool,
    meta_path: (&[]u8)?,
    meta_owned: bool,
    tag_val: Tag,
    fn fromPath(path: &[]u8): RelativePathBuf;
    fn fromPathOwned(alloc: std.mem.Allocator, path: &[]u8): !RelativePathBuf;
    fn fromValueAndMetadata(alloc: std.mem.Allocator, path: &[]u8, t: Tag, metadata: Metadata?): !RelativePathBuf;
    fn original(): &[]u8;
    fn metadataPath(): (&[]u8)?;
    fn tag(): Tag;
    fn relative(alloc: std.mem.Allocator): ![]u8;
    fn eq(other: RelativePathBuf): bool;
    fn clone(alloc: std.mem.Allocator): !RelativePathBuf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Tagged {
    tag_val: Tag,
    inner: T,
    fn init(t: Tag, val: T): Tagged<T>;
    fn tag(): Tag;
    fn intoInner(): T;
    fn value(): T;
    fn profile(): Profile?;
}

export enum EitherKind {
    Left,
    Right
}

export class Either {
    kind: EitherKind,
    left_val: A,
    right_val: B,
    fn left(v: A): Either<A, B>;
    fn right(v: B): Either<A, B>;
    fn isLeft(): bool;
    fn isRight(): bool;
    fn asLeft(): A?;
    fn asRight(): B?;
    fn unwrapLeft(): A;
    fn unwrapRight(): B;
}

export class SelectedProfile {
    profile: Profile,
    fn init(profile: Profile): SelectedProfile;
    fn asStr(): &[]u8;
    fn isDefault(): bool;
    fn isGlobal(): bool;
    fn isCustom(): bool;
    fn eq(other: SelectedProfile): bool;
    fn eqStr(name: &[]u8): bool;
    fn clone(alloc: std.mem.Allocator): !SelectedProfile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum InterpreterMode {
    Default,
    Lossy
}

export class ExtractResult {
    ok: bool,
    value: T,
    err: FigmentDiagnostic,
    fn fromOk(v: T): ExtractResult<T>;
    fn fromErr(e: FigmentDiagnostic): ExtractResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): T;
    fn unwrapOr(default_val: T): T;
    fn deinitErr(_: auto, alloc: std.mem.Allocator);
}

export class DefaultInterpreter {
    fn toBool(val: Value): bool?;
    fn toNum(val: Value): Num?;
    fn toI64(val: Value): i64?;
    fn toI128(val: Value): i128?;
    fn toU64(val: Value): u64?;
    fn toU128(val: Value): u128?;
    fn toUsize(val: Value): usize?;
    fn toF64(val: Value): f64?;
}

export class LossyInterpreter {
    fn toBool(val: Value): bool?;
    fn toNum(val: Value): Num?;
    fn toI64(val: Value): i64?;
    fn toI128(val: Value): i128?;
    fn toU64(val: Value): u64?;
    fn toU128(val: Value): u128?;
    fn toUsize(val: Value): usize?;
    fn toF64(val: Value): f64?;
}

export class ConfiguredValueDe {
    value: Value,
    mode: InterpreterMode,
    profile: Profile,
    metadata_map: *&MetadataMap!?,
    fn init(value: Value, mode: InterpreterMode, profile: Profile, metadata_map: *&MetadataMap!?): ConfiguredValueDe;
    fn makeTypeError(alloc: std.mem.Allocator, expected: &[]u8): !FigmentDiagnostic;
    fn extractBool(alloc: std.mem.Allocator): !ExtractResult<bool>;
    fn extractI64(alloc: std.mem.Allocator): !ExtractResult<i64>;
    fn extractI128(alloc: std.mem.Allocator): !ExtractResult<i128>;
    fn extractU64(alloc: std.mem.Allocator): !ExtractResult<u64>;
    fn extractU128(alloc: std.mem.Allocator): !ExtractResult<u128>;
    fn extractUsize(alloc: std.mem.Allocator): !ExtractResult<usize>;
    fn extractF64(alloc: std.mem.Allocator): !ExtractResult<f64>;
    fn extractString(alloc: std.mem.Allocator): !ExtractResult<[]u8>;
    fn extractChar(alloc: std.mem.Allocator): !ExtractResult<u21>;
    fn extractDict(alloc: std.mem.Allocator): !ExtractResult<FigmentDict>;
    fn extractUsizeList(alloc: std.mem.Allocator): !ExtractResult<std.ArrayList(usize)>;
    fn extractI64List(alloc: std.mem.Allocator): !ExtractResult<std.ArrayList(i64)>;
    fn extractStringList(alloc: std.mem.Allocator): !ExtractResult<std.ArrayList([]u8)>;
    fn extractRelativePath(alloc: std.mem.Allocator): !ExtractResult<RelativePathBuf>;
    fn extractTaggedValue(alloc: std.mem.Allocator): !ExtractResult<TaggedValue>;
    fn extractSelectedProfile(alloc: std.mem.Allocator): !ExtractResult<SelectedProfile>;
}

export class SeqSerializer {
    items: std.ArrayList(Value),
    fn init(): SeqSerializer;
    fn push(_: auto, alloc: std.mem.Allocator, val: Value): !void;
    fn pushStr(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn pushInt(_: auto, alloc: std.mem.Allocator, n: i64): !void;
    fn pushUint(_: auto, alloc: std.mem.Allocator, n: u64): !void;
    fn pushFloat(_: auto, alloc: std.mem.Allocator, f: f64): !void;
    fn pushBool(_: auto, alloc: std.mem.Allocator, b: bool): !void;
    fn len(): usize;
    fn finish(_: auto): Value;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MapSerializer {
    dict: FigmentDict,
    fn init(): MapSerializer;
    fn insert(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: Value): !void;
    fn insertStr(_: auto, alloc: std.mem.Allocator, key: &[]u8, s: &[]u8): !void;
    fn insertInt(_: auto, alloc: std.mem.Allocator, key: &[]u8, n: i64): !void;
    fn insertUint(_: auto, alloc: std.mem.Allocator, key: &[]u8, n: u64): !void;
    fn insertFloat(_: auto, alloc: std.mem.Allocator, key: &[]u8, f: f64): !void;
    fn insertBool(_: auto, alloc: std.mem.Allocator, key: &[]u8, b: bool): !void;
    fn len(): usize;
    fn finishDict(_: auto): FigmentDict;
    fn finish(_: auto): Value;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ValueSerializer {
    fn serializeBool(v: bool): Value;
    fn serializeChar(c: u21): Value;
    fn serializeI8(v: i8): Value;
    fn serializeI16(v: i16): Value;
    fn serializeI32(v: i32): Value;
    fn serializeI64(v: i64): Value;
    fn serializeI128(v: i128): Value;
    fn serializeIsize(v: isize): Value;
    fn serializeU8(v: u8): Value;
    fn serializeU16(v: u16): Value;
    fn serializeU32(v: u32): Value;
    fn serializeU64(v: u64): Value;
    fn serializeU128(v: u128): Value;
    fn serializeUsize(v: usize): Value;
    fn serializeF32(v: f32): Value;
    fn serializeF64(v: f64): Value;
    fn serializeStr(alloc: std.mem.Allocator, s: &[]u8): !Value;
    fn serializeNone(): Value;
    fn serializeUnit(): Value;
    fn beginSeq(): SeqSerializer;
    fn beginMap(): MapSerializer;
    fn toJsonString(alloc: std.mem.Allocator, val: Value): ![]u8;
}

export enum Order {
    Merge,
    Join,
    Adjoin,
    Admerge
}

export fn coalesceProfile(alloc: std.mem.Allocator, existing: Profile, incoming: Profile, order: Order): !Profile;
export fn coalesceValue(alloc: std.mem.Allocator, existing: Value, incoming: Value, order: Order): !Value;
export fn coalesceDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict, order: Order): !FigmentDict;
export fn coalesceProfileMap(alloc: std.mem.Allocator, existing: ProfileMap, incoming: ProfileMap, order: Order): !ProfileMap;
export fn mergeDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): !FigmentDict;
export fn joinDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): !FigmentDict;
export fn admergeDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): !FigmentDict;
export fn adjoinDict(alloc: std.mem.Allocator, existing: FigmentDict, incoming: FigmentDict): !FigmentDict;
export fn nest(alloc: std.mem.Allocator, key: &[]u8, value: Value): !Value;
export class KeyValuePair {
    key: &[]u8,
    value: Value,
}

export fn dictFromPairs(alloc: std.mem.Allocator, pairs: &[]KeyValuePair): !FigmentDict;
export fn dictToTuples(alloc: std.mem.Allocator, dict: FigmentDict): !std.ArrayList(KeyValuePair);
export fn tuplesToDict(alloc: std.mem.Allocator, tuples: &[]KeyValuePair): !FigmentDict;
export fn boolFromStrOrInt(val: Value): bool?;
export fn diffPaths(alloc: std.mem.Allocator, path: &[]u8, base: &[]u8): !([]u8)?;
export fn relativePath(alloc: std.mem.Allocator, path: &[]u8, base: &[]u8): !([]u8)?;
export fn dedotPath(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn splitDotPath(alloc: std.mem.Allocator, dot_path: &[]u8): !std.ArrayList([]const u8);
export fn joinDotPath(alloc: std.mem.Allocator, segs: &[]&[]u8): ![]u8;
export class ProviderData {
    ok: bool,
    profiles: ProfileMap,
    err: FigmentDiagnostic,
    fn fromOk(profiles: ProfileMap): ProviderData;
    fn fromErr(err: FigmentDiagnostic): ProviderData;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ProviderBundle {
    metadata: Metadata,
    data: ProviderData,
    selected_profile: Profile?,
    metadata_map: TagMap<Metadata>?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export trait Provider {
    fn metadata(alloc: std.mem.Allocator): !Metadata;
    fn data(alloc: std.mem.Allocator): !ProviderData;
    fn profile(): Profile?;
}

export class PairProvider {
    key: &[]u8,
    value: Value,
    fn init(key: &[]u8, value: Value): PairProvider;
    fn metadata(alloc: std.mem.Allocator): !Metadata;
    fn data(alloc: std.mem.Allocator): !ProviderData;
    fn profile(): Profile?;
}

export class Serialized {
    value: Value,
    key_path: (&[]u8)?,
    key_owned: bool,
    target_profile: Profile,
    type_name: &[]u8,
    loc: SourceLocation?,
    fn from(value: Value, prof: Profile): Serialized;
    fn defaults(dict: FigmentDict): Serialized;
    fn globals(dict: FigmentDict): Serialized;
    fn default(k: &[]u8, value: Value): Serialized;
    fn global(k: &[]u8, value: Value): Serialized;
    fn defaultStr(k: &[]u8, s: &[]u8): Serialized;
    fn defaultInt(k: &[]u8, n: i64): Serialized;
    fn defaultUint(k: &[]u8, n: u64): Serialized;
    fn defaultFloat(k: &[]u8, f: f64): Serialized;
    fn defaultBool(k: &[]u8, b: bool): Serialized;
    fn globalStr(k: &[]u8, s: &[]u8): Serialized;
    fn globalInt(k: &[]u8, n: i64): Serialized;
    fn globalUint(k: &[]u8, n: u64): Serialized;
    fn globalFloat(k: &[]u8, f: f64): Serialized;
    fn globalBool(k: &[]u8, b: bool): Serialized;
    fn copySelf(): Serialized;
    fn profile(p: Profile): Serialized;
    fn profileName(name: &[]u8): Serialized;
    fn key(k: &[]u8): Serialized;
    fn withTypeName(name: &[]u8): Serialized;
    fn withLocation(loc: SourceLocation): Serialized;
    fn metadata(alloc: std.mem.Allocator): !Metadata;
    fn data(alloc: std.mem.Allocator): !ProviderData;
    fn toBundle(alloc: std.mem.Allocator): !ProviderBundle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnvEntry {
    key: Uncased,
    value: &[]u8,
    value_owned: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnvOverlayEntry {
    key: &[]u8,
    value: &[]u8,
}

export fn activateEnvOverlay();
export fn deactivateEnvOverlay();
export fn clearEnvOverlay();
export fn setEnvOverlay(key: &[]u8, val: &[]u8);
export fn removeEnvOverlay(key: &[]u8);
export fn isEnvOverlayActive(): bool;
export fn envOverlayCount(): usize;
export enum EnvStepKind {
    Prefix,
    Split,
    Ignore,
    Only,
    FilterFn,
    MapFn,
    FilterMapFn
}

export class EnvStep {
    kind: EnvStepKind,
    pattern: &[]u8,
    keys: &[]&[]u8,
    filter_fn: EnvFilterFn?,
    map_fn: EnvMapFn?,
    filter_map_fn: EnvFilterMapFn?,
}

export class Env {
    steps: [16]EnvStep,
    step_count: usize,
    target_profile: Profile,
    prefix_name: (&[]u8)?,
    do_lowercase: bool,
    custom_entries: (&[]EnvOverlayEntry)?,
    fn raw(): Env;
    fn prefixed(prefix: &[]u8): Env;
    fn copySelf(): Env;
    fn pushStep(step: EnvStep): Env;
    fn filter(f: EnvFilterFn): Env;
    fn map(f: EnvMapFn): Env;
    fn filterMap(f: EnvFilterMapFn): Env;
    fn split(pattern: &[]u8): Env;
    fn ignore(keys: &[]&[]u8): Env;
    fn only(keys: &[]&[]u8): Env;
    fn lowercase(enabled: bool): Env;
    fn profile(p: Profile): Env;
    fn profileName(name: &[]u8): Env;
    fn global(): Env;
    fn withEntries(entries: &[]EnvOverlayEntry): Env;
    fn transformKey(alloc: std.mem.Allocator, raw_key: &[]u8): !Uncased?;
    fn iter(alloc: std.mem.Allocator): !std.ArrayList(EnvEntry);
    fn getVar(alloc: std.mem.Allocator, name: &[]u8): !([]u8)?;
    fn getVarOr(alloc: std.mem.Allocator, name: &[]u8, fallback: &[]u8): ![]u8;
    fn metadata(alloc: std.mem.Allocator): !Metadata;
    fn data(alloc: std.mem.Allocator): !ProviderData;
    fn toBundle(alloc: std.mem.Allocator): !ProviderBundle;
}

export enum FormatKind {
    Json,
    Toml,
    Yaml,
    YamlExtended
}

export enum DataSourceKind {
    FileFound,
    FileMissing,
    StringSource
}

export fn jsonToFigmentValue(alloc: std.mem.Allocator, jv: JsonValue): !Value;
export fn tomlTableToDict(alloc: std.mem.Allocator, tbl: TomlTable): !FigmentDict;
export fn tomlToFigmentValue(alloc: std.mem.Allocator, tv: TomlValue): !Value;
export fn yamlToFigmentValue(alloc: std.mem.Allocator, yv: YamlValue, apply_merge: bool): !Value;
export fn searchFileUpward(alloc: std.mem.Allocator, start_dir: &[]u8, rel_path: &[]u8): !([]u8)?;
export fn searchFileFromCwd(alloc: std.mem.Allocator, path: &[]u8): !([]u8)?;
export class Data {
    format: FormatKind,
    source_kind: DataSourceKind,
    payload: &[]u8,
    payload_owned: bool,
    target_profile: Profile?,
    exact_file: bool,
    fn string(format: FormatKind, src: &[]u8): Data;
    fn file(alloc: std.mem.Allocator, format: FormatKind, path: &[]u8): !Data;
    fn fileExact(format: FormatKind, path: &[]u8): Data;
    fn copySelf(): Data;
    fn nested(): Data;
    fn profile(p: Profile): Data;
    fn profileName(name: &[]u8): Data;
    fn isNested(): bool;
    fn parseSourceDict(alloc: std.mem.Allocator, src: &[]u8): !ProviderData;
    fn metadata(alloc: std.mem.Allocator): !Metadata;
    fn data(alloc: std.mem.Allocator): !ProviderData;
    fn toBundle(alloc: std.mem.Allocator): !ProviderBundle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Json {
    fn file(alloc: std.mem.Allocator, path: &[]u8): !Data;
    fn fileExact(path: &[]u8): Data;
    fn string(src: &[]u8): Data;
    fn parseValue(alloc: std.mem.Allocator, src: &[]u8): !Value;
}

export class Toml {
    fn file(alloc: std.mem.Allocator, path: &[]u8): !Data;
    fn fileExact(path: &[]u8): Data;
    fn string(src: &[]u8): Data;
    fn parseValue(alloc: std.mem.Allocator, src: &[]u8): !Value;
}

export class Yaml {
    fn file(alloc: std.mem.Allocator, path: &[]u8): !Data;
    fn fileExact(path: &[]u8): Data;
    fn string(src: &[]u8): Data;
    fn parseValue(alloc: std.mem.Allocator, src: &[]u8): !Value;
}

export class YamlExtended {
    fn file(alloc: std.mem.Allocator, path: &[]u8): !Data;
    fn fileExact(path: &[]u8): Data;
    fn string(src: &[]u8): Data;
    fn parseValue(alloc: std.mem.Allocator, src: &[]u8): !Value;
}

export class ZippedValue {
    value: Value,
    metadata: Metadata?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Figment {
    selected_profile: Profile,
    metadata_map: TagMap<Metadata>,
    value_ok: bool,
    profiles_map: ProfileMap,
    err_val: FigmentDiagnostic,
    fn new(): Figment;
    fn raw(pm: ProfileMap): Figment;
    fn fromBundle(alloc: std.mem.Allocator, bundle: ProviderBundle): !Figment;
    fn fromSerialized(alloc: std.mem.Allocator, provider: Serialized): !Figment;
    fn fromEnv(alloc: std.mem.Allocator, provider: Env): !Figment;
    fn fromData(alloc: std.mem.Allocator, provider: Data): !Figment;
    fn fromPair(alloc: std.mem.Allocator, key: &[]u8, value: Value): !Figment;
    fn provideBundle(_: auto, alloc: std.mem.Allocator, bundle: ProviderBundle, order: Order): !void;
    fn mergeSerialized(_: auto, alloc: std.mem.Allocator, provider: Serialized): !void;
    fn mergeEnv(_: auto, alloc: std.mem.Allocator, provider: Env): !void;
    fn mergeData(_: auto, alloc: std.mem.Allocator, provider: Data): !void;
    fn mergePair(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: Value): !void;
    fn mergeFigment(_: auto, alloc: std.mem.Allocator, other: Figment): !void;
    fn joinSerialized(_: auto, alloc: std.mem.Allocator, provider: Serialized): !void;
    fn joinEnv(_: auto, alloc: std.mem.Allocator, provider: Env): !void;
    fn joinData(_: auto, alloc: std.mem.Allocator, provider: Data): !void;
    fn joinPair(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: Value): !void;
    fn joinFigment(_: auto, alloc: std.mem.Allocator, other: Figment): !void;
    fn admergeSerialized(_: auto, alloc: std.mem.Allocator, provider: Serialized): !void;
    fn admergeEnv(_: auto, alloc: std.mem.Allocator, provider: Env): !void;
    fn admergeData(_: auto, alloc: std.mem.Allocator, provider: Data): !void;
    fn admergePair(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: Value): !void;
    fn admergeFigment(_: auto, alloc: std.mem.Allocator, other: Figment): !void;
    fn adjoinSerialized(_: auto, alloc: std.mem.Allocator, provider: Serialized): !void;
    fn adjoinEnv(_: auto, alloc: std.mem.Allocator, provider: Env): !void;
    fn adjoinData(_: auto, alloc: std.mem.Allocator, provider: Data): !void;
    fn adjoinPair(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: Value): !void;
    fn adjoinFigment(_: auto, alloc: std.mem.Allocator, other: Figment): !void;
    fn select(_: auto, alloc: std.mem.Allocator, p: Profile): !void;
    fn selectName(_: auto, alloc: std.mem.Allocator, name: &[]u8): !void;
    fn profile(): Profile;
    fn profiles(alloc: std.mem.Allocator): !std.ArrayList(Profile);
    fn metadata(alloc: std.mem.Allocator): !std.ArrayList(Metadata);
    fn metadataCount(): usize;
    fn focus(alloc: std.mem.Allocator, key: &[]u8): !Figment;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn hasError(): bool;
    fn resolvedError(alloc: std.mem.Allocator): !FigmentDiagnostic;
    fn merged(alloc: std.mem.Allocator): !ExtractResult<Value>;
    fn findValue(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<Value>;
    fn contains(alloc: std.mem.Allocator, path: &[]u8): bool;
    fn getMetadata(tag: Tag): Metadata?;
    fn findMetadata(alloc: std.mem.Allocator, path: &[]u8): !Metadata?;
    fn zipValue(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<ZippedValue>;
    fn extract(alloc: std.mem.Allocator): !ExtractResult<Value>;
    fn extractInner(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<Value>;
    fn deForPath(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<Value>;
    fn extractInnerBool(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<bool>;
    fn extractInnerBoolLossy(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<bool>;
    fn extractInnerBoolMode(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<bool>;
    fn extractInnerI64(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<i64>;
    fn extractInnerI64Lossy(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<i64>;
    fn extractInnerI64Mode(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<i64>;
    fn extractInnerU64(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<u64>;
    fn extractInnerU64Lossy(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<u64>;
    fn extractInnerU64Mode(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<u64>;
    fn extractInnerUsize(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<usize>;
    fn extractInnerUsizeLossy(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<usize>;
    fn extractInnerUsizeMode(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<usize>;
    fn extractInnerF64(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<f64>;
    fn extractInnerF64Lossy(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<f64>;
    fn extractInnerF64Mode(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<f64>;
    fn extractInnerString(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<[]u8>;
    fn extractInnerDict(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<FigmentDict>;
    fn extractInnerUsizeList(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<std.ArrayList(usize)>;
    fn extractInnerUsizeListLossy(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<std.ArrayList(usize)>;
    fn extractInnerUsizeListMode(alloc: std.mem.Allocator, path: &[]u8, mode: InterpreterMode): !ExtractResult<std.ArrayList(usize)>;
    fn extractInnerStringList(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<std.ArrayList([]u8)>;
    fn extractInnerRelativePath(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<RelativePathBuf>;
    fn extractInnerTagged(alloc: std.mem.Allocator, path: &[]u8): !ExtractResult<TaggedValue>;
    fn extractSelectedProfile(alloc: std.mem.Allocator): !SelectedProfile;
    fn toProviderBundle(alloc: std.mem.Allocator): !ProviderBundle;
    fn clone(alloc: std.mem.Allocator): !Figment;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Jail {
    alloc: std.mem.Allocator,
    canonical_dir: []u8,
    saved_cwd: []u8,
    env_keys: std.ArrayList([]u8),
    env_vals: std.ArrayList([]u8),
    active: bool,
    fn init(alloc: std.mem.Allocator): !Jail;
    fn directory(): &[]u8;
    fn safeJailedPath(input_path: &[]u8): !([]u8)?;
    fn createFile(rel_path: &[]u8, contents: &[]u8): !bool;
    fn createBinary(rel_path: &[]u8, bytes: &[]u8): !bool;
    fn createDir(rel_path: &[]u8): !([]u8)?;
    fn changeDir(rel_path: &[]u8): !bool;
    fn readFile(rel_path: &[]u8): !([]u8)?;
    fn fileExists(rel_path: &[]u8): !bool;
    fn clearEnv(_: auto);
    fn setEnv(_: auto, k: &[]u8, v: &[]u8): !void;
    fn setEnvInt(_: auto, k: &[]u8, n: i64): !void;
    fn removeEnv(_: auto, k: &[]u8);
    fn getEnv(k: &[]u8): !([]u8)?;
    fn deinit(_: auto);
}

