// packages/numpy/src/npyffi.cp — NumPy C-API Constants, Flags, ABI Types, Descriptors & Type Promotion

const std = @import("std");

pub const NPY_ABI_VERSION: u32 = 0x01000009;
pub const NPY_2_0_ABI_VERSION: u32 = 0x02000000;
pub const NPY_1_7_API_VERSION: u32 = 0x00000007;
pub const NPY_1_19_API_VERSION: u32 = 0x0000000D;
pub const NPY_2_0_API_VERSION: u32 = 0x00000012;
pub const NPY_MAXDIMS: usize = 64;
pub const NPY_MAXDIMS_LEGACY_ITERS: usize = 32;
pub const NPY_MAXARGS: usize = 64;
pub const NPY_NTYPES_LEGACY: usize = 21;
pub const NPY_NTYPES_ABI_COMPATIBLE: usize = 21;

// Array flags (npyffi/flags.rs)
pub const NPY_ARRAY_C_CONTIGUOUS: i32 = 0x0001;
pub const NPY_ARRAY_F_CONTIGUOUS: i32 = 0x0002;
pub const NPY_ARRAY_OWNDATA: i32 = 0x0004;
pub const NPY_ARRAY_FORCECAST: i32 = 0x0010;
pub const NPY_ARRAY_ENSURECOPY: i32 = 0x0020;
pub const NPY_ARRAY_ENSUREARRAY: i32 = 0x0040;
pub const NPY_ARRAY_ELEMENTSTRIDES: i32 = 0x0080;
pub const NPY_ARRAY_ALIGNED: i32 = 0x0100;
pub const NPY_ARRAY_NOTSWAPPED: i32 = 0x0200;
pub const NPY_ARRAY_WRITEABLE: i32 = 0x0400;
pub const NPY_ARRAY_WRITEBACKIFCOPY: i32 = 0x2000;
pub const NPY_ARRAY_BEHAVED: i32 = NPY_ARRAY_ALIGNED | NPY_ARRAY_WRITEABLE;
pub const NPY_ARRAY_BEHAVED_NS: i32 = NPY_ARRAY_ALIGNED | NPY_ARRAY_WRITEABLE | NPY_ARRAY_NOTSWAPPED;
pub const NPY_ARRAY_CARRAY: i32 = NPY_ARRAY_C_CONTIGUOUS | NPY_ARRAY_BEHAVED;
pub const NPY_ARRAY_CARRAY_RO: i32 = NPY_ARRAY_C_CONTIGUOUS | NPY_ARRAY_ALIGNED;
pub const NPY_ARRAY_FARRAY: i32 = NPY_ARRAY_F_CONTIGUOUS | NPY_ARRAY_BEHAVED;
pub const NPY_ARRAY_FARRAY_RO: i32 = NPY_ARRAY_F_CONTIGUOUS | NPY_ARRAY_ALIGNED;
pub const NPY_ARRAY_DEFAULT: i32 = NPY_ARRAY_CARRAY;
pub const NPY_ARRAY_IN_ARRAY: i32 = NPY_ARRAY_CARRAY_RO;
pub const NPY_ARRAY_OUT_ARRAY: i32 = NPY_ARRAY_CARRAY;
pub const NPY_ARRAY_INOUT_ARRAY: i32 = NPY_ARRAY_CARRAY | NPY_ARRAY_WRITEBACKIFCOPY;
pub const NPY_ARRAY_IN_FARRAY: i32 = NPY_ARRAY_FARRAY_RO;
pub const NPY_ARRAY_OUT_FARRAY: i32 = NPY_ARRAY_FARRAY;
pub const NPY_ARRAY_INOUT_FARRAY: i32 = NPY_ARRAY_FARRAY | NPY_ARRAY_WRITEBACKIFCOPY;

// Descriptor flags
pub const NPY_ITEM_REFCOUNT: u64 = 0x01;
pub const NPY_ITEM_HASOBJECT: u64 = 0x01;
pub const NPY_LIST_PICKLE: u64 = 0x02;
pub const NPY_ITEM_IS_POINTER: u64 = 0x04;
pub const NPY_NEEDS_INIT: u64 = 0x08;
pub const NPY_NEEDS_PYAPI: u64 = 0x10;
pub const NPY_USE_GETITEM: u64 = 0x20;
pub const NPY_USE_SETITEM: u64 = 0x40;
pub const NPY_ALIGNED_STRUCT: u64 = 0x80;
pub const NPY_FROM_FIELDS: u64 = NPY_NEEDS_INIT | NPY_LIST_PICKLE | NPY_ITEM_REFCOUNT | NPY_NEEDS_PYAPI;
pub const NPY_OBJECT_DTYPE_FLAGS: u64 = NPY_LIST_PICKLE | NPY_USE_GETITEM | NPY_ITEM_IS_POINTER | NPY_ITEM_REFCOUNT | NPY_NEEDS_INIT | NPY_NEEDS_PYAPI;

// UFunc constants
pub const NPY_UFUNC_ERR_IGNORE: i32 = 0;
pub const NPY_UFUNC_ERR_WARN: i32 = 1;
pub const NPY_UFUNC_ERR_RAISE: i32 = 2;
pub const NPY_UFUNC_ERR_CALL: i32 = 3;
pub const NPY_UFUNC_ERR_PRINT: i32 = 4;
pub const NPY_UFUNC_ERR_LOG: i32 = 5;

pub const NPY_SHIFT_DIVIDEBYZERO: u5 = 0;
pub const NPY_SHIFT_OVERFLOW: u5 = 3;
pub const NPY_SHIFT_UNDERFLOW: u5 = 6;
pub const NPY_SHIFT_INVALID: u5 = 9;

// Core C-compatible scalar typedefs
pub type NpyIntp = isize;
pub type NpyUintp = usize;
pub type NpyBool = u8;
pub type NpyByte = i8;
pub type NpyUbyte = u8;
pub type NpyShort = i16;
pub type NpyUshort = u16;
pub type NpyInt = i32;
pub type NpyUint = u32;
pub type NpyLongLong = i64;
pub type NpyULongLong = u64;
pub type NpyHalf = u16;
pub type NpyFloat16 = u16;
pub type NpyFloat32 = f32;
pub type NpyFloat64 = f64;
pub type NpyDatetime = i64;
pub type NpyTimedelta = i64;

pub enum NpyOrder: i32 {
    AnyOrder = -1,
    COrder = 0,
    FortranOrder = 1,
    KeepOrder = 2,
}

pub enum NpyScalarKind: i32 {
    NoScalar = -1,
    BoolScalar = 0,
    IntPosScalar = 1,
    IntNegScalar = 2,
    FloatScalar = 3,
    ComplexScalar = 4,
    ObjectScalar = 5,
}

pub enum NpySortKind: i32 {
    QuickSort = 0,
    HeapSort = 1,
    MergeSort = 2,
    StableSort = 3,
}

pub const NPY_NSORTS: usize = 3;

pub enum NpySearchSide: i32 {
    Left = 0,
    Right = 1,
}

pub enum NpyDatetimeUnit: i32 {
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
    FrError = -1,
}

pub enum NpyTypes: i32 {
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
    NpyUserDef = 256,
}

pub enum NpySelectKind: i32 {
    IntroSelect = 0,
}

pub enum NpyCasting: i32 {
    NoCasting = 0,
    EquivCasting = 1,
    SafeCasting = 2,
    SameKindCasting = 3,
    UnsafeCasting = 4,
}

pub enum NpyClipMode: i32 {
    Clip = 0,
    Wrap = 1,
    Raise = 2,
}

pub enum NpyTypeChar: u8 {
    BoolLtr = '?',
    ByteLtr = 'b',
    UbyteLtr = 'B',
    ShortLtr = 'h',
    UshortLtr = 'H',
    IntLtr = 'i',
    UintLtr = 'I',
    LongLtr = 'l',
    UlongLtr = 'L',
    LongLongLtr = 'q',
    ULongLongLtr = 'Q',
    HalfLtr = 'e',
    FloatLtr = 'f',
    DoubleLtr = 'd',
    LongDoubleLtr = 'g',
    CFloatLtr = 'F',
    CDoubleLtr = 'D',
    CLongDoubleLtr = 'G',
    ObjectLtr = 'O',
    StringLtr = 'S',
    UnicodeLtr = 'U',
    VoidLtr = 'V',
    DatetimeLtr = 'M',
    TimedeltaLtr = 'm',
}

pub enum NpyTypeKindChar: u8 {
    GenBoolLtr = 'b',
    SignedLtr = 'i',
    UnsignedLtr = 'u',
    FloatingLtr = 'f',
    ComplexLtr = 'c',
    ObjectLtr = 'O',
    StringLtr = 'S',
    UnicodeLtr = 'U',
    VoidLtr = 'V',
    DatetimeLtr = 'M',
    TimedeltaLtr = 'm',
}

pub enum NpyByteOrderChar: u8 {
    Little = '<',
    Big = '>',
    Native = '=',
    Swap = 's',
    Ignore = '|',
}

pub enum NpyArrayMethodFlags: u32 {
    None = 0,
    RequiresPyApi = 1,
    NoFloatingPointErrors = 2,
    SupportsUnaligned = 4,
    IsReorderable = 8,
}

pub struct NpyComplex64 {
    pub real: f32;
    pub imag: f32;

    pub static fn init(real: f32, imag: f32): NpyComplex64 {
        return NpyComplex64 { real: real, imag: imag };
    }

    pub static fn zero(): NpyComplex64 {
        return NpyComplex64 { real: 0.0, imag: 0.0 };
    }

    pub fn add(other: NpyComplex64): NpyComplex64 {
        return NpyComplex64 { real: _.real + other.real, imag: _.imag + other.imag };
    }

    pub fn sub(other: NpyComplex64): NpyComplex64 {
        return NpyComplex64 { real: _.real - other.real, imag: _.imag - other.imag };
    }

    pub fn mul(other: NpyComplex64): NpyComplex64 {
        return NpyComplex64 {
            real: _.real * other.real - _.imag * other.imag,
            imag: _.real * other.imag + _.imag * other.real,
        };
    }

    pub fn conj(): NpyComplex64 {
        return NpyComplex64 { real: _.real, imag: -_.imag };
    }

    pub fn normSq(): f32 {
        return _.real * _.real + _.imag * _.imag;
    }

    pub fn abs(): f32 {
        return @sqrt(_.normSq());
    }

    pub fn equals(other: NpyComplex64): bool {
        return _.real == other.real && _.imag == other.imag;
    }
}

pub struct NpyComplex128 {
    pub real: f64;
    pub imag: f64;

    pub static fn init(real: f64, imag: f64): NpyComplex128 {
        return NpyComplex128 { real: real, imag: imag };
    }

    pub static fn zero(): NpyComplex128 {
        return NpyComplex128 { real: 0.0, imag: 0.0 };
    }

    pub fn add(other: NpyComplex128): NpyComplex128 {
        return NpyComplex128 { real: _.real + other.real, imag: _.imag + other.imag };
    }

    pub fn sub(other: NpyComplex128): NpyComplex128 {
        return NpyComplex128 { real: _.real - other.real, imag: _.imag - other.imag };
    }

    pub fn mul(other: NpyComplex128): NpyComplex128 {
        return NpyComplex128 {
            real: _.real * other.real - _.imag * other.imag,
            imag: _.real * other.imag + _.imag * other.real,
        };
    }

    pub fn div(other: NpyComplex128): NpyComplex128 {
        const denom = other.real * other.real + other.imag * other.imag;
        return NpyComplex128 {
            real: (_.real * other.real + _.imag * other.imag) / denom,
            imag: (_.imag * other.real - _.real * other.imag) / denom,
        };
    }

    pub fn conj(): NpyComplex128 {
        return NpyComplex128 { real: _.real, imag: -_.imag };
    }

    pub fn normSq(): f64 {
        return _.real * _.real + _.imag * _.imag;
    }

    pub fn abs(): f64 {
        return @sqrt(_.normSq());
    }

    pub fn equals(other: NpyComplex128): bool {
        return _.real == other.real && _.imag == other.imag;
    }
}

pub struct NpyDatetimeStruct {
    pub year: i64;
    pub month: i32;
    pub day: i32;
    pub hour: i32;
    pub min: i32;
    pub sec: i32;
    pub us: i32;
    pub ps: i32;
    pub as_val: i32;

    pub static fn init(year: i64, month: i32, day: i32, hour: i32, min: i32, sec: i32): NpyDatetimeStruct {
        return NpyDatetimeStruct {
            year: year,
            month: month,
            day: day,
            hour: hour,
            min: min,
            sec: sec,
            us: 0,
            ps: 0,
            as_val: 0,
        };
    }

    pub static fn epoch(): NpyDatetimeStruct {
        return NpyDatetimeStruct.init(1970, 1, 1, 0, 0, 0);
    }

    pub fn equals(other: NpyDatetimeStruct): bool {
        return _.year == other.year && _.month == other.month && _.day == other.day
            && _.hour == other.hour && _.min == other.min && _.sec == other.sec
            && _.us == other.us && _.ps == other.ps && _.as_val == other.as_val;
    }
}

pub struct NpyTimedeltaStruct {
    pub day: i64;
    pub sec: i32;
    pub us: i32;
    pub ps: i32;
    pub as_val: i32;

    pub static fn init(day: i64, sec: i32, us: i32): NpyTimedeltaStruct {
        return NpyTimedeltaStruct { day: day, sec: sec, us: us, ps: 0, as_val: 0 };
    }

    pub fn equals(other: NpyTimedeltaStruct): bool {
        return _.day == other.day && _.sec == other.sec && _.us == other.us
            && _.ps == other.ps && _.as_val == other.as_val;
    }
}

pub struct NpyStrideSortItem {
    pub perm: isize;
    pub stride: isize;

    pub static fn init(perm: isize, stride: isize): NpyStrideSortItem {
        return NpyStrideSortItem { perm: perm, stride: stride };
    }
}

pub struct PyArrayFlags {
    pub bits: i32;

    pub static fn init(bits: i32): PyArrayFlags {
        return PyArrayFlags { bits: bits };
    }

    pub static fn defaultC(): PyArrayFlags {
        return PyArrayFlags { bits: NPY_ARRAY_CARRAY | NPY_ARRAY_OWNDATA };
    }

    pub static fn defaultF(): PyArrayFlags {
        return PyArrayFlags { bits: NPY_ARRAY_FARRAY | NPY_ARRAY_OWNDATA };
    }

    pub fn isCContiguous(): bool { return (_.bits & NPY_ARRAY_C_CONTIGUOUS) != 0; }
    pub fn isFContiguous(): bool { return (_.bits & NPY_ARRAY_F_CONTIGUOUS) != 0; }
    pub fn ownsData(): bool { return (_.bits & NPY_ARRAY_OWNDATA) != 0; }
    pub fn isWriteable(): bool { return (_.bits & NPY_ARRAY_WRITEABLE) != 0; }
    pub fn isAligned(): bool { return (_.bits & NPY_ARRAY_ALIGNED) != 0; }
    pub fn isBehaved(): bool { return (_.bits & NPY_ARRAY_BEHAVED) == NPY_ARRAY_BEHAVED; }
    pub fn isWritebackIfCopy(): bool { return (_.bits & NPY_ARRAY_WRITEBACKIFCOPY) != 0; }

    pub fn withFlag(flag: i32): PyArrayFlags {
        return PyArrayFlags { bits: _.bits | flag };
    }

    pub fn withoutFlag(flag: i32): PyArrayFlags {
        return PyArrayFlags { bits: _.bits & (~flag) };
    }
}

pub struct PyArrayDescr {
    pub kind: u8;
    pub type_char: u8;
    pub byteorder: u8;
    pub flags: u64;
    pub type_num: NpyTypes;
    pub elsize: usize;
    pub alignment: usize;

    pub static fn fromTypeNum(tn: NpyTypes): PyArrayDescr {
        return PyArrayDescr {
            kind: npyTypeKind(tn),
            type_char: npyTypeChar(tn),
            byteorder: npyDefaultByteorder(tn),
            flags: if (tn == NpyTypes.NpyObject) NPY_OBJECT_DTYPE_FLAGS else 0,
            type_num: tn,
            elsize: npyTypeItemSize(tn),
            alignment: npyTypeAlignment(tn),
        };
    }

    pub fn isNativeByteorder(): bool {
        return _.byteorder == '=' || _.byteorder == '|' || _.byteorder == '<';
    }

    pub fn hasObject(): bool {
        return (_.flags & NPY_ITEM_HASOBJECT) != 0;
    }

    pub fn isAlignedStruct(): bool {
        return (_.flags & NPY_ALIGNED_STRUCT) != 0;
    }
}

pub struct PyArrayObjectHeader {
    pub nd: i32;
    pub descr: PyArrayDescr;
    pub flags: PyArrayFlags;
    pub data_addr: usize;
    pub base_addr: usize;

    pub static fn init(nd: i32, descr: PyArrayDescr, flags: PyArrayFlags, data_addr: usize): PyArrayObjectHeader {
        return PyArrayObjectHeader {
            nd: nd,
            descr: descr,
            flags: flags,
            data_addr: data_addr,
            base_addr: 0,
        };
    }

    pub fn isView(): bool {
        return !_.flags.ownsData() && _.base_addr != 0;
    }
}

pub fn npyTypeItemSize(tn: NpyTypes): usize {
    switch (tn) {
        NpyTypes.NpyBool, NpyTypes.NpyByte, NpyTypes.NpyUbyte => return 1,
        NpyTypes.NpyShort, NpyTypes.NpyUshort, NpyTypes.NpyHalf => return 2,
        NpyTypes.NpyInt, NpyTypes.NpyUint, NpyTypes.NpyFloat, NpyTypes.NpyUnicode => return 4,
        NpyTypes.NpyLong, NpyTypes.NpyUlong, NpyTypes.NpyLongLong, NpyTypes.NpyULongLong,
        NpyTypes.NpyDouble, NpyTypes.NpyCFloat, NpyTypes.NpyObject,
        NpyTypes.NpyDatetime, NpyTypes.NpyTimedelta => return 8,
        NpyTypes.NpyLongDouble, NpyTypes.NpyCDouble => return 16,
        NpyTypes.NpyCLongDouble => return 32,
        NpyTypes.NpyString, NpyTypes.NpyVoid => return 0,
        else => return 0,
    }
}

pub fn npyTypeAlignment(tn: NpyTypes): usize {
    switch (tn) {
        NpyTypes.NpyBool, NpyTypes.NpyByte, NpyTypes.NpyUbyte, NpyTypes.NpyString, NpyTypes.NpyVoid => return 1,
        NpyTypes.NpyShort, NpyTypes.NpyUshort, NpyTypes.NpyHalf => return 2,
        NpyTypes.NpyInt, NpyTypes.NpyUint, NpyTypes.NpyFloat, NpyTypes.NpyCFloat, NpyTypes.NpyUnicode => return 4,
        NpyTypes.NpyLong, NpyTypes.NpyUlong, NpyTypes.NpyLongLong, NpyTypes.NpyULongLong,
        NpyTypes.NpyDouble, NpyTypes.NpyCDouble, NpyTypes.NpyObject,
        NpyTypes.NpyDatetime, NpyTypes.NpyTimedelta => return 8,
        NpyTypes.NpyLongDouble, NpyTypes.NpyCLongDouble => return 16,
        else => return 1,
    }
}

pub fn npyTypeKind(tn: NpyTypes): u8 {
    switch (tn) {
        NpyTypes.NpyBool => return 'b',
        NpyTypes.NpyByte, NpyTypes.NpyShort, NpyTypes.NpyInt, NpyTypes.NpyLong, NpyTypes.NpyLongLong => return 'i',
        NpyTypes.NpyUbyte, NpyTypes.NpyUshort, NpyTypes.NpyUint, NpyTypes.NpyUlong, NpyTypes.NpyULongLong => return 'u',
        NpyTypes.NpyHalf, NpyTypes.NpyFloat, NpyTypes.NpyDouble, NpyTypes.NpyLongDouble => return 'f',
        NpyTypes.NpyCFloat, NpyTypes.NpyCDouble, NpyTypes.NpyCLongDouble => return 'c',
        NpyTypes.NpyObject => return 'O',
        NpyTypes.NpyString => return 'S',
        NpyTypes.NpyUnicode => return 'U',
        NpyTypes.NpyVoid => return 'V',
        NpyTypes.NpyDatetime => return 'M',
        NpyTypes.NpyTimedelta => return 'm',
        else => return 'V',
    }
}

pub fn npyTypeChar(tn: NpyTypes): u8 {
    switch (tn) {
        NpyTypes.NpyBool => return '?',
        NpyTypes.NpyByte => return 'b',
        NpyTypes.NpyUbyte => return 'B',
        NpyTypes.NpyShort => return 'h',
        NpyTypes.NpyUshort => return 'H',
        NpyTypes.NpyInt => return 'i',
        NpyTypes.NpyUint => return 'I',
        NpyTypes.NpyLong => return 'l',
        NpyTypes.NpyUlong => return 'L',
        NpyTypes.NpyLongLong => return 'q',
        NpyTypes.NpyULongLong => return 'Q',
        NpyTypes.NpyHalf => return 'e',
        NpyTypes.NpyFloat => return 'f',
        NpyTypes.NpyDouble => return 'd',
        NpyTypes.NpyLongDouble => return 'g',
        NpyTypes.NpyCFloat => return 'F',
        NpyTypes.NpyCDouble => return 'D',
        NpyTypes.NpyCLongDouble => return 'G',
        NpyTypes.NpyObject => return 'O',
        NpyTypes.NpyString => return 'S',
        NpyTypes.NpyUnicode => return 'U',
        NpyTypes.NpyVoid => return 'V',
        NpyTypes.NpyDatetime => return 'M',
        NpyTypes.NpyTimedelta => return 'm',
        else => return 'V',
    }
}

pub fn npyDefaultByteorder(tn: NpyTypes): u8 {
    if (npyTypeItemSize(tn) <= 1 || tn == NpyTypes.NpyString || tn == NpyTypes.NpyVoid || tn == NpyTypes.NpyObject) {
        return '|';
    }
    return '=';
}

pub fn npyTypeName(tn: NpyTypes): []const u8 {
    switch (tn) {
        NpyTypes.NpyBool => return "bool",
        NpyTypes.NpyByte => return "int8",
        NpyTypes.NpyUbyte => return "uint8",
        NpyTypes.NpyShort => return "int16",
        NpyTypes.NpyUshort => return "uint16",
        NpyTypes.NpyInt => return "int32",
        NpyTypes.NpyUint => return "uint32",
        NpyTypes.NpyLong => return "int64",
        NpyTypes.NpyUlong => return "uint64",
        NpyTypes.NpyLongLong => return "int64",
        NpyTypes.NpyULongLong => return "uint64",
        NpyTypes.NpyHalf => return "float16",
        NpyTypes.NpyFloat => return "float32",
        NpyTypes.NpyDouble => return "float64",
        NpyTypes.NpyLongDouble => return "float128",
        NpyTypes.NpyCFloat => return "complex64",
        NpyTypes.NpyCDouble => return "complex128",
        NpyTypes.NpyCLongDouble => return "complex256",
        NpyTypes.NpyObject => return "object",
        NpyTypes.NpyString => return "bytes",
        NpyTypes.NpyUnicode => return "str",
        NpyTypes.NpyVoid => return "void",
        NpyTypes.NpyDatetime => return "datetime64",
        NpyTypes.NpyTimedelta => return "timedelta64",
        else => return "unknown",
    }
}

pub fn npyIsSignedInt(tn: NpyTypes): bool {
    return npyTypeKind(tn) == 'i';
}

pub fn npyIsUnsignedInt(tn: NpyTypes): bool {
    return npyTypeKind(tn) == 'u';
}

pub fn npyIsInteger(tn: NpyTypes): bool {
    const k = npyTypeKind(tn);
    return k == 'i' || k == 'u';
}

pub fn npyIsFloating(tn: NpyTypes): bool {
    return npyTypeKind(tn) == 'f';
}

pub fn npyIsComplex(tn: NpyTypes): bool {
    return npyTypeKind(tn) == 'c';
}

pub fn npyIsNumeric(tn: NpyTypes): bool {
    const k = npyTypeKind(tn);
    return k == 'b' || k == 'i' || k == 'u' || k == 'f' || k == 'c';
}

pub fn npyCanCastSafe(src: NpyTypes, dst: NpyTypes): bool {
    if (src == dst) { return true; }
    const sk = npyTypeKind(src);
    const dk = npyTypeKind(dst);
    const ss = npyTypeItemSize(src);
    const ds = npyTypeItemSize(dst);
    if (sk == 'b') {
        return dk == 'i' || dk == 'u' || dk == 'f' || dk == 'c';
    }
    if (sk == 'u') {
        if (dk == 'u') { return ds >= ss; }
        if (dk == 'i') { return ds > ss; }
        if (dk == 'f') { return (ss <= 1 && ds >= 2) || (ss <= 2 && ds >= 4) || (ss <= 4 && ds >= 8) || ds >= 16; }
        if (dk == 'c') { return (ss <= 2 && ds >= 8) || (ss <= 4 && ds >= 16) || ds >= 32; }
        return false;
    }
    if (sk == 'i') {
        if (dk == 'i') { return ds >= ss; }
        if (dk == 'f') { return (ss <= 1 && ds >= 2) || (ss <= 2 && ds >= 4) || (ss <= 4 && ds >= 8) || ds >= 16; }
        if (dk == 'c') { return (ss <= 2 && ds >= 8) || (ss <= 4 && ds >= 16) || ds >= 32; }
        return false;
    }
    if (sk == 'f') {
        if (dk == 'f') { return ds >= ss; }
        if (dk == 'c') { return (ss <= 4 && ds >= 8) || (ss <= 8 && ds >= 16) || ds >= 32; }
        return false;
    }
    if (sk == 'c') {
        return dk == 'c' && ds >= ss;
    }
    return false;
}

pub fn npyCanCast(src: NpyTypes, dst: NpyTypes, casting: NpyCasting): bool {
    switch (casting) {
        NpyCasting.NoCasting => return src == dst,
        NpyCasting.EquivCasting => return src == dst || (npyTypeKind(src) == npyTypeKind(dst) && npyTypeItemSize(src) == npyTypeItemSize(dst)),
        NpyCasting.SafeCasting => return npyCanCastSafe(src, dst),
        NpyCasting.SameKindCasting => {
            if (npyCanCastSafe(src, dst)) { return true; }
            return npyTypeKind(src) == npyTypeKind(dst);
        },
        NpyCasting.UnsafeCasting => return true,
    }
}

pub fn npyPromoteTypes(a: NpyTypes, b: NpyTypes): NpyTypes {
    if (a == b) { return a; }
    if (npyCanCastSafe(a, b)) { return b; }
    if (npyCanCastSafe(b, a)) { return a; }
    const ak = npyTypeKind(a);
    const bk = npyTypeKind(b);
    const asz = npyTypeItemSize(a);
    const bsz = npyTypeItemSize(b);
    if (ak == 'c' || bk == 'c') {
        if (asz >= 8 || bsz >= 8) { return NpyTypes.NpyCDouble; }
        return NpyTypes.NpyCFloat;
    }
    if (ak == 'f' || bk == 'f') {
        if (asz >= 8 || bsz >= 8 || (ak == 'i' && asz >= 4) || (bk == 'i' && bsz >= 4)
            || (ak == 'u' && asz >= 4) || (bk == 'u' && bsz >= 4))
        {
            return NpyTypes.NpyDouble;
        }
        return NpyTypes.NpyFloat;
    }
    if ((ak == 'i' && bk == 'u') || (ak == 'u' && bk == 'i')) {
        const mx = if (asz > bsz) asz else bsz;
        if (mx < 2) { return NpyTypes.NpyShort; }
        if (mx < 4) { return NpyTypes.NpyInt; }
        if (mx < 8) { return NpyTypes.NpyLongLong; }
        return NpyTypes.NpyDouble;
    }
    return NpyTypes.NpyObject;
}

pub fn npyIsValidAbiVersion(abi: u32): bool {
    return abi == NPY_ABI_VERSION || abi == NPY_2_0_ABI_VERSION;
}

pub fn npyStrideSortCompare(a: NpyStrideSortItem, b: NpyStrideSortItem): i32 {
    const abs_a: usize = if (a.stride < 0) @intCast(-a.stride) else @intCast(a.stride);
    const abs_b: usize = if (b.stride < 0) @intCast(-b.stride) else @intCast(b.stride);
    if (abs_a > abs_b) { return -1; }
    if (abs_a < abs_b) { return 1; }
    return 0;
}

pub fn npySortStridesDesc(items: []NpyStrideSortItem) {
    if (items.len <= 1) { return; }
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && npyStrideSortCompare(items[j - 1], key) > 0) {
            items[j] = items[j - 1];
            j = j - 1;
        }
        items[j] = key;
        i = i + 1;
    }
}
