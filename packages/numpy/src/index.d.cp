// Type definitions for CP

export enum NpyOrder {
    AnyOrder = -1,
    COrder = 0,
    FortranOrder = 1,
    KeepOrder = 2
}

export enum NpyScalarKind {
    NoScalar = -1,
    BoolScalar = 0,
    IntPosScalar = 1,
    IntNegScalar = 2,
    FloatScalar = 3,
    ComplexScalar = 4,
    ObjectScalar = 5
}

export enum NpySortKind {
    QuickSort = 0,
    HeapSort = 1,
    MergeSort = 2,
    StableSort = 3
}

export enum NpySearchSide {
    Left = 0,
    Right = 1
}

export enum NpyDatetimeUnit {
    FrGeneric = 0,
    FrY = 1,
    FrM = 2,
    FrW = 3,
    FrD = 4,
    FrH = 5,
    FrMin = 6,
    FrS = 7,
    FrMs = 8,
    FrUs = 9,
    FrNs = 10,
    FrPs = 11,
    FrFs = 12,
    FrAs = 13,
    FrError = -1
}

export enum NpyTypes {
    NpyBool = 0,
    NpyByte = 1,
    NpyUbyte = 2,
    NpyShort = 3,
    NpyUshort = 4,
    NpyInt = 5,
    NpyUint = 6,
    NpyLong = 7,
    NpyUlong = 8,
    NpyLongLong = 9,
    NpyULongLong = 10,
    NpyFloat = 11,
    NpyDouble = 12,
    NpyLongDouble = 13,
    NpyCFloat = 14,
    NpyCDouble = 15,
    NpyCLongDouble = 16,
    NpyObject = 17,
    NpyString = 18,
    NpyUnicode = 19,
    NpyVoid = 20,
    NpyDatetime = 21,
    NpyTimedelta = 22,
    NpyHalf = 23,
    NpyNTypes = 24,
    NpyNotype = 25,
    NpyUserDef = 256
}

export enum NpySelectKind {
    IntroSelect = 0
}

export enum NpyCasting {
    NoCasting = 0,
    EquivCasting = 1,
    SafeCasting = 2,
    SameKindCasting = 3,
    UnsafeCasting = 4
}

export enum NpyClipMode {
    Clip = 0,
    Wrap = 1,
    Raise = 2
}

export enum NpyTypeChar {
    BoolLtr = 63,
    ByteLtr = 98,
    UbyteLtr = 66,
    ShortLtr = 104,
    UshortLtr = 72,
    IntLtr = 105,
    UintLtr = 73,
    LongLtr = 108,
    UlongLtr = 76,
    LongLongLtr = 113,
    ULongLongLtr = 81,
    HalfLtr = 101,
    FloatLtr = 102,
    DoubleLtr = 100,
    LongDoubleLtr = 103,
    CFloatLtr = 70,
    CDoubleLtr = 68,
    CLongDoubleLtr = 71,
    ObjectLtr = 79,
    StringLtr = 83,
    UnicodeLtr = 85,
    VoidLtr = 86,
    DatetimeLtr = 77,
    TimedeltaLtr = 109
}

export enum NpyTypeKindChar {
    GenBoolLtr = 98,
    SignedLtr = 105,
    UnsignedLtr = 117,
    FloatingLtr = 102,
    ComplexLtr = 99,
    ObjectLtr = 79,
    StringLtr = 83,
    UnicodeLtr = 85,
    VoidLtr = 86,
    DatetimeLtr = 77,
    TimedeltaLtr = 109
}

export enum NpyByteOrderChar {
    Little = 60,
    Big = 62,
    Native = 61,
    Swap = 115,
    Ignore = 124
}

export enum NpyArrayMethodFlags {
    None = 0,
    RequiresPyApi = 1,
    NoFloatingPointErrors = 2,
    SupportsUnaligned = 4,
    IsReorderable = 8
}

export class NpyComplex64 {
    real: f32,
    imag: f32,
    fn init(real: f32, imag: f32): NpyComplex64;
    fn zero(): NpyComplex64;
    fn add(other: NpyComplex64): NpyComplex64;
    fn sub(other: NpyComplex64): NpyComplex64;
    fn mul(other: NpyComplex64): NpyComplex64;
    fn conj(): NpyComplex64;
    fn normSq(): f32;
    fn abs(): f32;
    fn equals(other: NpyComplex64): bool;
}

export class NpyComplex128 {
    real: f64,
    imag: f64,
    fn init(real: f64, imag: f64): NpyComplex128;
    fn zero(): NpyComplex128;
    fn add(other: NpyComplex128): NpyComplex128;
    fn sub(other: NpyComplex128): NpyComplex128;
    fn mul(other: NpyComplex128): NpyComplex128;
    fn div(other: NpyComplex128): NpyComplex128;
    fn conj(): NpyComplex128;
    fn normSq(): f64;
    fn abs(): f64;
    fn equals(other: NpyComplex128): bool;
}

export class NpyDatetimeStruct {
    year: i64,
    month: i32,
    day: i32,
    hour: i32,
    min: i32,
    sec: i32,
    us: i32,
    ps: i32,
    as_val: i32,
    fn init(year: i64, month: i32, day: i32, hour: i32, min: i32, sec: i32): NpyDatetimeStruct;
    fn epoch(): NpyDatetimeStruct;
    fn equals(other: NpyDatetimeStruct): bool;
}

export class NpyTimedeltaStruct {
    day: i64,
    sec: i32,
    us: i32,
    ps: i32,
    as_val: i32,
    fn init(day: i64, sec: i32, us: i32): NpyTimedeltaStruct;
    fn equals(other: NpyTimedeltaStruct): bool;
}

export class NpyStrideSortItem {
    perm: isize,
    stride: isize,
    fn init(perm: isize, stride: isize): NpyStrideSortItem;
}

export class PyArrayFlags {
    bits: i32,
    fn init(bits: i32): PyArrayFlags;
    fn defaultC(): PyArrayFlags;
    fn defaultF(): PyArrayFlags;
    fn isCContiguous(): bool;
    fn isFContiguous(): bool;
    fn ownsData(): bool;
    fn isWriteable(): bool;
    fn isAligned(): bool;
    fn isBehaved(): bool;
    fn isWritebackIfCopy(): bool;
    fn withFlag(flag: i32): PyArrayFlags;
    fn withoutFlag(flag: i32): PyArrayFlags;
}

export class PyArrayDescr {
    kind: u8,
    type_char: u8,
    byteorder: u8,
    flags: u64,
    type_num: NpyTypes,
    elsize: usize,
    alignment: usize,
    fn fromTypeNum(tn: NpyTypes): PyArrayDescr;
    fn isNativeByteorder(): bool;
    fn hasObject(): bool;
    fn isAlignedStruct(): bool;
}

export class PyArrayObjectHeader {
    nd: i32,
    descr: PyArrayDescr,
    flags: PyArrayFlags,
    data_addr: usize,
    base_addr: usize,
    fn init(nd: i32, descr: PyArrayDescr, flags: PyArrayFlags, data_addr: usize): PyArrayObjectHeader;
    fn isView(): bool;
}

export fn npyTypeItemSize(tn: NpyTypes): usize;
export fn npyTypeAlignment(tn: NpyTypes): usize;
export fn npyTypeKind(tn: NpyTypes): u8;
export fn npyTypeChar(tn: NpyTypes): u8;
export fn npyDefaultByteorder(tn: NpyTypes): u8;
export fn npyTypeName(tn: NpyTypes): &[]u8;
export fn npyIsSignedInt(tn: NpyTypes): bool;
export fn npyIsUnsignedInt(tn: NpyTypes): bool;
export fn npyIsInteger(tn: NpyTypes): bool;
export fn npyIsFloating(tn: NpyTypes): bool;
export fn npyIsComplex(tn: NpyTypes): bool;
export fn npyIsNumeric(tn: NpyTypes): bool;
export fn npyCanCastSafe(src: NpyTypes, dst: NpyTypes): bool;
export fn npyCanCast(src: NpyTypes, dst: NpyTypes, casting: NpyCasting): bool;
export fn npyPromoteTypes(a: NpyTypes, b: NpyTypes): NpyTypes;
export fn npyIsValidAbiVersion(abi: u32): bool;
export fn npyStrideSortCompare(a: NpyStrideSortItem, b: NpyStrideSortItem): i32;
export fn npySortStridesDesc(items: []NpyStrideSortItem);
export enum ByteOrder {
    Little = 60,
    Big = 62,
    Native = 61,
    NotApplicable = 124
}

export enum DTypeKind {
    Bool = 98,
    SignedInt = 105,
    UnsignedInt = 117,
    Float = 102,
    Complex = 99,
    Timedelta = 109,
    Datetime = 77,
    Object = 79,
    Bytes = 83,
    Unicode = 85,
    Void = 86
}

export class DType {
    type_num: NpyTypes,
    kind: DTypeKind,
    byteorder: ByteOrder,
    itemsize: usize,
    alignment: usize,
    has_object: bool,
    time_unit: NpyDatetimeUnit,
    time_count: i32,
    fn fromTypeNum(tn: NpyTypes): DType;
    fn boolType(): DType;
    fn int8(): DType;
    fn uint8(): DType;
    fn int16(): DType;
    fn uint16(): DType;
    fn int32(): DType;
    fn uint32(): DType;
    fn int64(): DType;
    fn uint64(): DType;
    fn float16(): DType;
    fn float32(): DType;
    fn float64(): DType;
    fn complex64(): DType;
    fn complex128(): DType;
    fn objectType(): DType;
    fn fixedString(len_bytes: usize): DType;
    fn fixedUnicode(len_chars: usize): DType;
    fn voidBytes(size_bytes: usize): DType;
    fn datetime64(unit: NpyDatetimeUnit, count: i32): DType;
    fn timedelta64(unit: NpyDatetimeUnit, count: i32): DType;
    fn withByteOrder(bo: ByteOrder): DType;
    fn isNativeEndian(): bool;
    fn isEquivTo(other: DType): bool;
    fn isEqualTo(other: DType): bool;
    fn canCastTo(other: DType, casting: NpyCasting): bool;
    fn promoteWith(other: DType): DType;
    fn toDescr(): PyArrayDescr;
    fn name(): &[]u8;
    fn isInteger(): bool;
    fn isFloating(): bool;
    fn isComplex(): bool;
    fn isNumeric(): bool;
    fn formatTypestr(buf: []u8): &[]u8;
}

export fn kindFromChar(ch: u8): DTypeKind;
export fn parseTimeUnitStr(s: &[]u8): NpyDatetimeUnit?;
export fn parseDType(spec_in: &[]u8): DType?;
export class FieldDescr {
    name: &[]u8,
    dtype: DType,
    offset: usize,
    fn init(name: &[]u8, dtype: DType, offset: usize): FieldDescr;
}

export class StructuredDType {
    fields: [MAX_STRUCT_FIELDS]FieldDescr,
    field_count: usize,
    itemsize: usize,
    alignment: usize,
    aligned: bool,
    fn init(aligned: bool): StructuredDType;
    fn addField(_: auto, name: &[]u8, dt: DType): bool;
    fn fieldByName(name: &[]u8): FieldDescr?;
    fn toVoidDType(): DType;
}

export enum NumpyErrorKind {
    None = 0,
    NotContiguous = 1,
    FromVecLengthMismatch = 2,
    BorrowAlreadyBorrowed = 3,
    BorrowAlreadyBorrowedMut = 4,
    BorrowNotWriteable = 5,
    BorrowTableFull = 6,
    ShapeMismatch = 7,
    DimensionMismatch = 8,
    BroadcastFailed = 9,
    IndexOutOfBounds = 10,
    InvalidAxis = 11,
    DTypeMismatch = 12,
    InvalidCast = 13,
    InvalidEinsumSubscripts = 14,
    SingularMatrix = 15,
    OutOfMemory = 16,
    InvalidValue = 17
}

export enum BorrowErrorKind {
    AlreadyBorrowed = 0,
    AlreadyBorrowedMut = 1,
    NotWriteable = 2,
    TableFull = 3
}

export class BorrowError {
    kind: BorrowErrorKind,
    address: usize,
    fn alreadyBorrowed(addr: usize): BorrowError;
    fn alreadyBorrowedMut(addr: usize): BorrowError;
    fn notWriteable(addr: usize): BorrowError;
    fn tableFull(addr: usize): BorrowError;
    fn message(): &[]u8;
}

export class NotContiguousError {
    ndim: usize,
    required_order: u8,
    fn init(ndim: usize, order_char: u8): NotContiguousError;
    fn message(): &[]u8;
}

export class FromVecError {
    expected_len: usize,
    actual_len: usize,
    fn init(expected_len: usize, actual_len: usize): FromVecError;
    fn format(buf: []u8): &[]u8;
}

export class ShapeError {
    expected_size: usize,
    actual_size: usize,
    axis: isize,
    fn sizeMismatch(expected: usize, actual: usize): ShapeError;
    fn invalidAxis(axis: isize, ndim: usize): ShapeError;
    fn format(buf: []u8): &[]u8;
}

export class NumpyError {
    kind: NumpyErrorKind,
    detail: &[]u8,
    code: i32,
    fn ok(): NumpyError;
    fn init(kind: NumpyErrorKind, detail: &[]u8): NumpyError;
    fn fromBorrow(err: BorrowError): NumpyError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class BorrowKey {
    data_start: usize,
    data_end: usize,
    itemsize: usize,
    gcd_stride: usize,
    base_addr: usize,
    fn init(data_addr: usize, nbytes: usize, itemsize: usize, gcd_stride: usize, base_addr: usize): BorrowKey;
    fn fromStrided(data_addr: usize, dims: &[]usize, strides: &[]isize, itemsize: usize, base_addr: usize): BorrowKey;
    fn isEmpty(): bool;
    fn overlaps(other: BorrowKey): bool;
    fn equals(other: BorrowKey): bool;
}

export fn usizeGcd(a_in: usize, b_in: usize): usize;
export enum BorrowMode {
    Shared = 0,
    Exclusive = 1
}

export class BorrowEntry {
    active: bool,
    key: BorrowKey,
    shared_count: usize,
    exclusive: bool,
    fn empty(): BorrowEntry;
}

export class BorrowGuard {
    slot: usize,
    mode: BorrowMode,
    key: BorrowKey,
    active: bool,
    fn init(slot: usize, mode: BorrowMode, key: BorrowKey): BorrowGuard;
}

export class AcquireResult {
    ok: bool,
    guard: BorrowGuard,
    err: BorrowError,
    fn success(guard: BorrowGuard): AcquireResult;
    fn failure(err: BorrowError): AcquireResult;
}

export class SharedBorrowTable {
    entries: [MAX_BORROW_SLOTS]BorrowEntry,
    active_count: usize,
    fn init(): SharedBorrowTable;
    fn acquireShared(_: auto, key: BorrowKey): AcquireResult;
    fn acquireExclusive(_: auto, key: BorrowKey, writeable: bool): AcquireResult;
    fn release(_: auto, guard: BorrowGuard): bool;
    fn isBorrowed(key: BorrowKey): bool;
    fn isBorrowedMut(key: BorrowKey): bool;
    fn sharedCount(key: BorrowKey): usize;
    fn clear(_: auto);
}

export enum TimeUnit {
    Years = 0,
    Months = 1,
    Weeks = 2,
    Days = 3,
    Hours = 4,
    Minutes = 5,
    Seconds = 6,
    Milliseconds = 7,
    Microseconds = 8,
    Nanoseconds = 9,
    Picoseconds = 10,
    Femtoseconds = 11,
    Attoseconds = 12,
    Generic = 13
}

export fn timeUnitToNpy(u: TimeUnit): NpyDatetimeUnit;
export fn timeUnitStr(u: TimeUnit): &[]u8;
export fn timeUnitNanos(u: TimeUnit): i64?;
export fn isLeapYear(year: i64): bool;
export fn daysInMonth(year: i64, month: i32): i32;
export fn daysFromCivil(year_in: i64, month: i32, day: i32): i64;
export fn civilFromDays(z_in: i64): NpyDatetimeStruct;
export class Timedelta64 {
    value: i64,
    unit: TimeUnit,
    fn init(value: i64, unit: TimeUnit): Timedelta64;
    fn nat(unit: TimeUnit): Timedelta64;
    fn fromSeconds(secs: i64): Timedelta64;
    fn fromMillis(ms: i64): Timedelta64;
    fn fromMicros(us: i64): Timedelta64;
    fn fromNanos(ns: i64): Timedelta64;
    fn isNat(): bool;
    fn toUnit(target: TimeUnit): Timedelta64?;
    fn add(other: Timedelta64): Timedelta64?;
    fn sub(other: Timedelta64): Timedelta64?;
    fn neg(): Timedelta64;
    fn scale(factor: i64): Timedelta64;
    fn equals(other: Timedelta64): bool;
}

export class Datetime64 {
    value: i64,
    unit: TimeUnit,
    fn init(value: i64, unit: TimeUnit): Datetime64;
    fn nat(unit: TimeUnit): Datetime64;
    fn fromYmd(year: i64, month: i32, day: i32): Datetime64;
    fn fromYmdHms(year: i64, month: i32, day: i32, hour: i32, min: i32, sec: i32): Datetime64;
    fn isNat(): bool;
    fn toUnit(target: TimeUnit): Datetime64?;
    fn toCalendar(): NpyDatetimeStruct?;
    fn addDelta(delta: Timedelta64): Datetime64?;
    fn diff(other: Datetime64): Timedelta64?;
    fn equals(other: Datetime64): bool;
}

export class FixedString {
    buf: [FIXED_STR_CAP]u8,
    capacity: usize,
    fn init(cap_in: usize): FixedString;
    fn fromSlice(s: &[]u8, cap_in: usize): FixedString;
    fn trimmedLen(): usize;
    fn asBytes(): &[]u8;
    fn equals(other: FixedString): bool;
}

export class FixedUnicode {
    codepoints: [FIXED_UNI_CAP]u32,
    capacity: usize,
    fn init(cap_in: usize): FixedUnicode;
    fn fromUtf8(s: &[]u8, cap_in: usize): FixedUnicode;
    fn trimmedLen(): usize;
    fn toUtf8(out_buf: []u8): &[]u8;
    fn equals(other: FixedUnicode): bool;
}

export class Shape {
    dims: [MAX_NDIM]usize,
    ndim: usize,
    fn scalar(): Shape;
    fn d1(n0: usize): Shape;
    fn d2(n0: usize, n1: usize): Shape;
    fn d3(n0: usize, n1: usize, n2: usize): Shape;
    fn d4(n0: usize, n1: usize, n2: usize, n3: usize): Shape;
    fn fromSlice(slice: &[]usize): !Shape;
    fn asSlice(): &[]usize;
    fn size(): usize;
    fn isEmpty(): bool;
    fn equals(other: Shape): bool;
    fn normalizeAxis(axis: isize): !usize;
    fn cStrides(itemsize: usize): Strides;
    fn fStrides(itemsize: usize): Strides;
    fn stridesForOrder(itemsize: usize, order: NpyOrder): Strides;
    fn squeeze(): Shape;
    fn expandDims(axis: usize): !Shape;
    fn reversed(): Shape;
    fn swapAxes(a: usize, b: usize): !Shape;
    fn permute(axes: &[]usize): !Shape;
    fn ravelIndex(indices: &[]usize): !usize;
    fn unravelIndex(flat_in: usize, out_indices: []usize): !void;
    fn broadcastWith(other: Shape): !Shape;
    fn isBroadcastableTo(target: Shape): bool;
}

export class Strides {
    strides: [MAX_NDIM]isize,
    ndim: usize,
    fn empty(ndim: usize): Strides;
    fn fromSlice(slice: &[]isize): !Strides;
    fn asSlice(): &[]isize;
    fn byteOffset(indices: &[]usize): !isize;
    fn isCContiguous(shape: Shape, itemsize: usize): bool;
    fn isFContiguous(shape: Shape, itemsize: usize): bool;
    fn reversed(): Strides;
    fn swapAxes(a: usize, b: usize): !Strides;
    fn broadcastTo(src_shape: Shape, target_shape: Shape): !Strides;
}

export class SliceSpec {
    start: isize,
    stop: isize,
    step: isize,
    has_start: bool,
    has_stop: bool,
    fn full(): SliceSpec;
    fn range(start: isize, stop: isize): SliceSpec;
    fn stepped(start: isize, stop: isize, step: isize): SliceSpec;
    fn every(step: isize): SliceSpec;
    fn resolve(dim_len: usize): !ResolvedSlice;
}

export class ResolvedSlice {
    start: isize,
    step: isize,
    len: usize,
    fn indexAt(k: usize): usize;
}

export class NdIndexIter {
    shape: Shape,
    current: [MAX_NDIM]usize,
    done: bool,
    fn init(shape: Shape): NdIndexIter;
    fn next(_: auto): (&[]usize)?;
    fn advance(_: auto): bool;
}

export fn resolveReshape(total_size: usize, new_dims: &[]isize): !Shape;
export class UntypedArray {
    data: []u8,
    allocator: std.mem.Allocator,
    dtype: DType,
    shape: Shape,
    strides: Strides,
    flags: PyArrayFlags,
    owns_data: bool,
    fn zeros(allocator: std.mem.Allocator, shape: Shape, dt: DType, order: NpyOrder): !UntypedArray;
    fn fromRawBytes(allocator: std.mem.Allocator, raw: &[]u8, shape: Shape, dt: DType): !UntypedArray;
    fn deinit(_: auto);
    fn ndim(): usize;
    fn len(): usize;
    fn size(): usize;
    fn isEmpty(): bool;
    fn itemsize(): usize;
    fn nbytes(): usize;
    fn isCContiguous(): bool;
    fn isFContiguous(): bool;
    fn isWriteable(): bool;
    fn setWriteable(_: auto, writeable: bool);
    fn borrowKey(): BorrowKey;
    fn elementOffset(indices: &[]usize): !usize;
    fn getElementBytes(indices: &[]usize): !&[]u8;
    fn setElementBytes(_: auto, indices: &[]usize, elem: &[]u8): !void;
    fn readF64(indices: &[]usize): !f64;
    fn writeF64(_: auto, indices: &[]usize, val: f64): !void;
    fn readI64(indices: &[]usize): !i64;
    fn writeI64(_: auto, indices: &[]usize, val: i64): !void;
    fn clone(allocator: std.mem.Allocator): !UntypedArray;
    fn reshape(_: auto, new_dims: &[]isize): !void;
    fn transposeInPlace(_: auto);
    fn swapAxesInPlace(_: auto, a: usize, b: usize): !void;
    fn astype(allocator: std.mem.Allocator, target_dt: DType, casting: NpyCasting): !UntypedArray;
    fn fillBytes(_: auto, elem: &[]u8): !void;
}

export fn decodeScalarAsF64(raw: &[]u8, dt: DType): !f64;
export fn encodeF64ToScalar(dst: []u8, dt: DType, val: f64): !void;
export fn decodeScalarAsI64(raw: &[]u8, dt: DType): !i64;
export fn encodeI64ToScalar(dst: []u8, dt: DType, val: i64): !void;
export class NdArrayF64 {
    data: []f64,
    allocator: std.mem.Allocator,
    shape: Shape,
    flags: PyArrayFlags,
    owns_data: bool,
    fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayF64;
    fn ones(allocator: std.mem.Allocator, shape: Shape): !NdArrayF64;
    fn full(allocator: std.mem.Allocator, shape: Shape, fill_val: f64): !NdArrayF64;
    fn fromSlice(allocator: std.mem.Allocator, vals: &[]f64, shape: Shape): !NdArrayF64;
    fn fromSlice1D(allocator: std.mem.Allocator, vals: &[]f64): !NdArrayF64;
    fn arange(allocator: std.mem.Allocator, start: f64, stop: f64, step: f64): !NdArrayF64;
    fn linspace(allocator: std.mem.Allocator, start: f64, stop: f64, num: usize, endpoint: bool): !NdArrayF64;
    fn logspace(allocator: std.mem.Allocator, start: f64, stop: f64, num: usize, base: f64): !NdArrayF64;
    fn eye(allocator: std.mem.Allocator, rows: usize, cols: usize, k: isize): !NdArrayF64;
    fn identity(allocator: std.mem.Allocator, n: usize): !NdArrayF64;
    fn diagFrom1D(allocator: std.mem.Allocator, vec: &[]f64, k: isize): !NdArrayF64;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !NdArrayF64;
    fn ndim(): usize;
    fn size(): usize;
    fn isEmpty(): bool;
    fn dtype(): DType;
    fn nbytes(): usize;
    fn borrowKey(): BorrowKey;
    fn get1D(i: usize): !f64;
    fn set1D(_: auto, i: usize, v: f64): !void;
    fn get2D(r: usize, c: usize): !f64;
    fn set2D(_: auto, r: usize, c: usize, v: f64): !void;
    fn getND(indices: &[]usize): !f64;
    fn setND(_: auto, indices: &[]usize, v: f64): !void;
    fn reshape(_: auto, new_dims: &[]isize): !void;
    fn reshaped(allocator: std.mem.Allocator, new_dims: &[]isize): !NdArrayF64;
    fn flatten(allocator: std.mem.Allocator): !NdArrayF64;
    fn transpose2D(allocator: std.mem.Allocator): !NdArrayF64;
    fn slice1D(allocator: std.mem.Allocator, spec: SliceSpec): !NdArrayF64;
    fn slice2D(allocator: std.mem.Allocator, row_spec: SliceSpec, col_spec: SliceSpec): !NdArrayF64;
    fn tril(allocator: std.mem.Allocator, k: isize): !NdArrayF64;
    fn triu(allocator: std.mem.Allocator, k: isize): !NdArrayF64;
    fn extractDiag(allocator: std.mem.Allocator, k: isize): !NdArrayF64;
    fn broadcastBinary(allocator: std.mem.Allocator, other: NdArrayF64, op: u8): !NdArrayF64;
    fn add(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn sub(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn mul(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn div(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn pow(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn maximum(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn minimum(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn addScalar(allocator: std.mem.Allocator, s: f64): !NdArrayF64;
    fn scale(allocator: std.mem.Allocator, s: f64): !NdArrayF64;
    fn neg(allocator: std.mem.Allocator): !NdArrayF64;
    fn abs(allocator: std.mem.Allocator): !NdArrayF64;
    fn sqrt(allocator: std.mem.Allocator): !NdArrayF64;
    fn exp(allocator: std.mem.Allocator): !NdArrayF64;
    fn log(allocator: std.mem.Allocator): !NdArrayF64;
    fn sin(allocator: std.mem.Allocator): !NdArrayF64;
    fn cos(allocator: std.mem.Allocator): !NdArrayF64;
    fn tanh(allocator: std.mem.Allocator): !NdArrayF64;
    fn clip(allocator: std.mem.Allocator, lo: f64, hi: f64): !NdArrayF64;
    fn sum(): f64;
    fn prod(): f64;
    fn mean(): f64;
    fn variance(ddof: usize): f64;
    fn stdDev(ddof: usize): f64;
    fn min(): !f64;
    fn max(): !f64;
    fn argmin(): !usize;
    fn argmax(): !usize;
    fn ptp(): !f64;
    fn cumsum(allocator: std.mem.Allocator): !NdArrayF64;
    fn diff1D(allocator: std.mem.Allocator): !NdArrayF64;
    fn sumAxis0(allocator: std.mem.Allocator): !NdArrayF64;
    fn sumAxis1(allocator: std.mem.Allocator): !NdArrayF64;
    fn meanAxis0(allocator: std.mem.Allocator): !NdArrayF64;
    fn meanAxis1(allocator: std.mem.Allocator): !NdArrayF64;
    fn sorted(allocator: std.mem.Allocator): !NdArrayF64;
    fn argsort(allocator: std.mem.Allocator): ![]usize;
    fn searchsorted(val: f64, side: NpySearchSide): usize;
    fn median(allocator: std.mem.Allocator): !f64;
    fn percentile(allocator: std.mem.Allocator, q: f64): !f64;
    fn allClose(other: NdArrayF64, rtol: f64, atol: f64): bool;
    fn concatenate1D(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn vstack(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
    fn hstack(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64;
}

export class NdArrayBool {
    data: []bool,
    allocator: std.mem.Allocator,
    shape: Shape,
    fn full(allocator: std.mem.Allocator, shape: Shape, val: bool): !NdArrayBool;
    fn fromSlice(allocator: std.mem.Allocator, vals: &[]bool, shape: Shape): !NdArrayBool;
    fn deinit(_: auto);
    fn any(): bool;
    fn all(): bool;
    fn countTrue(): usize;
    fn logicalNot(allocator: std.mem.Allocator): !NdArrayBool;
    fn logicalAnd(allocator: std.mem.Allocator, other: NdArrayBool): !NdArrayBool;
    fn logicalOr(allocator: std.mem.Allocator, other: NdArrayBool): !NdArrayBool;
    fn nonzeroFlat(allocator: std.mem.Allocator): ![]usize;
}

export class NdArrayI64 {
    data: []i64,
    allocator: std.mem.Allocator,
    shape: Shape,
    flags: PyArrayFlags,
    fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayI64;
    fn ones(allocator: std.mem.Allocator, shape: Shape): !NdArrayI64;
    fn full(allocator: std.mem.Allocator, shape: Shape, val: i64): !NdArrayI64;
    fn fromSlice(allocator: std.mem.Allocator, vals: &[]i64, shape: Shape): !NdArrayI64;
    fn arange(allocator: std.mem.Allocator, start: i64, stop: i64, step: i64): !NdArrayI64;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !NdArrayI64;
    fn ndim(): usize;
    fn size(): usize;
    fn dtype(): DType;
    fn get1D(i: usize): !i64;
    fn set1D(_: auto, i: usize, v: i64): !void;
    fn get2D(r: usize, c: usize): !i64;
    fn set2D(_: auto, r: usize, c: usize, v: i64): !void;
    fn reshape(_: auto, new_dims: &[]isize): !void;
    fn transpose2D(allocator: std.mem.Allocator): !NdArrayI64;
    fn add(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayI64;
    fn sub(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayI64;
    fn mul(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayI64;
    fn sum(): i64;
    fn min(): !i64;
    fn max(): !i64;
    fn sorted(allocator: std.mem.Allocator): !NdArrayI64;
    fn searchsorted(val: i64, side: NpySearchSide): usize;
    fn bincount(allocator: std.mem.Allocator, minlength: usize): !NdArrayI64;
    fn greaterScalar(allocator: std.mem.Allocator, threshold: i64): !NdArrayBool;
    fn equal(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayBool;
    fn equals(other: NdArrayI64): bool;
}

export class NdArrayF32 {
    data: []f32,
    allocator: std.mem.Allocator,
    shape: Shape,
    flags: PyArrayFlags,
    fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayF32;
    fn ones(allocator: std.mem.Allocator, shape: Shape): !NdArrayF32;
    fn full(allocator: std.mem.Allocator, shape: Shape, val: f32): !NdArrayF32;
    fn fromSlice(allocator: std.mem.Allocator, vals: &[]f32, shape: Shape): !NdArrayF32;
    fn fromF64(allocator: std.mem.Allocator, src: NdArrayF64): !NdArrayF32;
    fn toF64(allocator: std.mem.Allocator): !NdArrayF64;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !NdArrayF32;
    fn ndim(): usize;
    fn size(): usize;
    fn dtype(): DType;
    fn nbytes(): usize;
    fn get1D(i: usize): !f32;
    fn set1D(_: auto, i: usize, v: f32): !void;
    fn get2D(r: usize, c: usize): !f32;
    fn set2D(_: auto, r: usize, c: usize, v: f32): !void;
    fn reshape(_: auto, new_dims: &[]isize): !void;
    fn add(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32;
    fn sub(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32;
    fn mul(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32;
    fn scale(allocator: std.mem.Allocator, s: f32): !NdArrayF32;
    fn relu(allocator: std.mem.Allocator): !NdArrayF32;
    fn sigmoid(allocator: std.mem.Allocator): !NdArrayF32;
    fn softmax1D(allocator: std.mem.Allocator): !NdArrayF32;
    fn dot1D(other: NdArrayF32): !f32;
    fn matmul2D(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32;
    fn sum(): f32;
    fn mean(): f32;
    fn normL2(): f32;
    fn argmax(): !usize;
}

export class NdArrayComplex128 {
    data: []NpyComplex128,
    allocator: std.mem.Allocator,
    shape: Shape,
    fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayComplex128;
    fn fromRealImag(allocator: std.mem.Allocator, re: &[]f64, im: &[]f64, shape: Shape): !NdArrayComplex128;
    fn fromReal(allocator: std.mem.Allocator, re: &[]f64, shape: Shape): !NdArrayComplex128;
    fn deinit(_: auto);
    fn size(): usize;
    fn dtype(): DType;
    fn realPart(allocator: std.mem.Allocator): !NdArrayF64;
    fn imagPart(allocator: std.mem.Allocator): !NdArrayF64;
    fn magnitude(allocator: std.mem.Allocator): !NdArrayF64;
    fn conj(allocator: std.mem.Allocator): !NdArrayComplex128;
    fn add(allocator: std.mem.Allocator, other: NdArrayComplex128): !NdArrayComplex128;
    fn mul(allocator: std.mem.Allocator, other: NdArrayComplex128): !NdArrayComplex128;
    fn vdot(other: NdArrayComplex128): !NpyComplex128;
    fn dft1D(allocator: std.mem.Allocator): !NdArrayComplex128;
    fn idft1D(allocator: std.mem.Allocator): !NdArrayComplex128;
}

export fn dot1D(a: NdArrayF64, b: NdArrayF64): !f64;
export fn inner1D(a: NdArrayF64, b: NdArrayF64): !f64;
export fn outer1D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64;
export fn matvec2D(allocator: std.mem.Allocator, mat: NdArrayF64, vec: NdArrayF64): !NdArrayF64;
export fn vecmat2D(allocator: std.mem.Allocator, vec: NdArrayF64, mat: NdArrayF64): !NdArrayF64;
export fn matmul2D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64;
export fn kron2D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64;
export fn trace2D(a: NdArrayF64): !f64;
export fn einsum(allocator: std.mem.Allocator, subscripts: &[]u8, a: NdArrayF64, b_opt: NdArrayF64?): !NdArrayF64;
export fn det2x2(a: NdArrayF64): !f64;
export fn det3x3(a: NdArrayF64): !f64;
export fn inv2x2(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64;
export fn solveLinear(allocator: std.mem.Allocator, a_in: NdArrayF64, b_in: NdArrayF64): !NdArrayF64;
export fn cholesky2D(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64;
export fn normL1(a: NdArrayF64): f64;
export fn normL2(a: NdArrayF64): f64;
export fn normInf(a: NdArrayF64): f64;
export fn cosineSimilarity(a: NdArrayF64, b: NdArrayF64): !f64;
export fn cross3D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64;
export fn convolve1DFull(allocator: std.mem.Allocator, a: NdArrayF64, v: NdArrayF64): !NdArrayF64;
export enum BitGeneratorKind {
    PCG64 = 0,
    PCG64DXSM = 1,
    SFC64 = 2,
    SplitMix64 = 3
}

export fn rotl64(x: u64, k: u6): u64;
export fn rotr64(x: u64, k: u6): u64;
export class SplitMix64 {
    state: u64,
    fn init(seed: u64): SplitMix64;
    fn nextU64(_: auto): u64;
}

export class Pcg64 {
    state: u128,
    inc: u128,
    dxsm: bool,
    fn init(seed: u64, stream: u64, dxsm: bool): Pcg64;
    fn step(_: auto): u128;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
}

export class Sfc64 {
    a: u64,
    b: u64,
    c: u64,
    counter: u64,
    fn init(seed: u64): Sfc64;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
}

export class BitGenerator {
    kind: BitGeneratorKind,
    pcg: Pcg64,
    sfc: Sfc64,
    sm: SplitMix64,
    fn pcg64(seed: u64): BitGenerator;
    fn pcg64Dxsm(seed: u64): BitGenerator;
    fn sfc64(seed: u64): BitGenerator;
    fn splitMix64(seed: u64): BitGenerator;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
    fn nextDouble(_: auto): f64;
}

export class RandomGenerator {
    bg: BitGenerator,
    has_gauss: bool,
    cached_gauss: f64,
    fn defaultRng(seed: u64): RandomGenerator;
    fn fromBitGenerator(bg: BitGenerator): RandomGenerator;
    fn random(_: auto): f64;
    fn uniform(_: auto, low: f64, high: f64): f64;
    fn standardNormal(_: auto): f64;
    fn normal(_: auto, loc: f64, scale: f64): f64;
    fn exponential(_: auto, scale: f64): f64;
    fn bernoulli(_: auto, p: f64): bool;
    fn binomial(_: auto, n: u64, p: f64): u64;
    fn poisson(_: auto, lam: f64): u64;
    fn integers(_: auto, low: i64, high: i64): !i64;
    fn randomArray(_: auto, allocator: std.mem.Allocator, shape: Shape): !NdArrayF64;
    fn normalArray(_: auto, allocator: std.mem.Allocator, loc: f64, scale: f64, shape: Shape): !NdArrayF64;
    fn integersArray(_: auto, allocator: std.mem.Allocator, low: i64, high: i64, shape: Shape): !NdArrayI64;
    fn shuffleSlice(_: auto, items: []i64);
    fn permutation(_: auto, allocator: std.mem.Allocator, n: usize): !NdArrayI64;
}

export class HistogramResult {
    counts: NdArrayI64,
    bin_edges: NdArrayF64,
    fn deinit(_: auto);
}

export fn histogram1D(allocator: std.mem.Allocator, a: NdArrayF64, bins: usize): !HistogramResult;
export fn covariance1D(a: NdArrayF64, b: NdArrayF64, ddof: usize): !f64;
export fn corrcoef1D(a: NdArrayF64, b: NdArrayF64): !f64;
export fn zscore1D(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64;
export fn minMaxNormalize1D(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64;
export fn movingAverage1D(allocator: std.mem.Allocator, a: NdArrayF64, window: usize): !NdArrayF64;
export fn polyval(coeffs: &[]f64, x: f64): f64;
export fn polyder(allocator: std.mem.Allocator, coeffs: &[]f64): !NdArrayF64;
export fn polyint(allocator: std.mem.Allocator, coeffs: &[]f64, constant: f64): !NdArrayF64;
export fn polymul(allocator: std.mem.Allocator, a: &[]f64, b: &[]f64): !NdArrayF64;
export class LinearFit {
    slope: f64,
    intercept: f64,
    r_squared: f64,
    fn predict(x: f64): f64;
}

export fn polyfitLinear(x: NdArrayF64, y: NdArrayF64): !LinearFit;
export fn trapz1D(y: NdArrayF64, dx: f64): f64;
export fn interp1D(xp: &[]f64, fp: &[]f64, x: f64): !f64;
export fn serializeNpyF64(allocator: std.mem.Allocator, arr: NdArrayF64): ![]u8;
export fn deserializeNpyF64(allocator: std.mem.Allocator, bytes: &[]u8): !NdArrayF64;
export class LuResult {
    l: NdArrayF64,
    u: NdArrayF64,
    perm: []usize,
    sign: f64,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn determinant(): f64;
}

export fn luDecompose(allocator: std.mem.Allocator, a: NdArrayF64): !LuResult;
export class QrResult {
    q: NdArrayF64,
    r: NdArrayF64,
    fn deinit(_: auto);
}

export fn qrDecompose(allocator: std.mem.Allocator, a: NdArrayF64): !QrResult;
export fn invNxN(allocator: std.mem.Allocator, a_in: NdArrayF64): !NdArrayF64;
export fn matrixPower(allocator: std.mem.Allocator, a: NdArrayF64, power: usize): !NdArrayF64;
export class EigenSymResult {
    eigenvalues: NdArrayF64,
    eigenvectors: NdArrayF64,
    fn deinit(_: auto);
}

export fn eighSymmetric(allocator: std.mem.Allocator, a_in: NdArrayF64, max_iters: usize): !EigenSymResult;
export fn vander(allocator: std.mem.Allocator, x: &[]f64, n_cols: usize, increasing: bool): !NdArrayF64;
export fn hilbert(allocator: std.mem.Allocator, n: usize): !NdArrayF64;
export fn toeplitz(allocator: std.mem.Allocator, col: &[]f64, row: &[]f64): !NdArrayF64;
export fn matrixRank(allocator: std.mem.Allocator, a: NdArrayF64, tol: f64): !usize;
export fn outerProductSum(a: NdArrayF64, b: NdArrayF64): !f64;
export fn frobeniusNorm(a: NdArrayF64): f64;
export fn isSymmetric(a: NdArrayF64, tol: f64): bool;
export fn isOrthogonal(allocator: std.mem.Allocator, a: NdArrayF64, tol: f64): !bool;
export fn traceProduct(a: NdArrayF64, b: NdArrayF64): !f64;
export fn isPositiveDefinite(allocator: std.mem.Allocator, a: NdArrayF64): !bool;
export fn conditionNumberEstimate(allocator: std.mem.Allocator, a: NdArrayF64): !f64;
export fn spectralRadius(allocator: std.mem.Allocator, a: NdArrayF64): !f64;
export fn gramMatrix(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64;
export fn traceOfSquare(a: NdArrayF64): !f64;
export fn diagDominant(a: NdArrayF64): bool;
export fn nuclearNormEstimate(allocator: std.mem.Allocator, a: NdArrayF64): !f64;
