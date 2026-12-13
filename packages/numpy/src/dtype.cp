// packages/numpy/src/dtype.cp — NumPy Data Type (DType), Structured Record Descriptors & Typestring Parser

const std = @import("std");
import {
    NpyTypes,
    NpyCasting,
    NpyDatetimeUnit,
    PyArrayDescr,
    npyTypeItemSize,
    npyTypeAlignment,
    npyTypeKind,
    npyTypeChar,
    npyTypeName,
    npyCanCast,
    npyPromoteTypes,
} from "./npyffi.cp";

pub enum ByteOrder: u8 {
    Little = '<',
    Big = '>',
    Native = '=',
    NotApplicable = '|',
}

pub enum DTypeKind: u8 {
    Bool = 'b',
    SignedInt = 'i',
    UnsignedInt = 'u',
    Float = 'f',
    Complex = 'c',
    Timedelta = 'm',
    Datetime = 'M',
    Object = 'O',
    Bytes = 'S',
    Unicode = 'U',
    Void = 'V',
}

pub struct DType {
    pub type_num: NpyTypes;
    pub kind: DTypeKind;
    pub byteorder: ByteOrder;
    pub itemsize: usize;
    pub alignment: usize;
    pub has_object: bool;
    pub time_unit: NpyDatetimeUnit;
    pub time_count: i32;

    pub static fn fromTypeNum(tn: NpyTypes): DType {
        const sz = npyTypeItemSize(tn);
        const bo: ByteOrder = if (sz <= 1 || tn == NpyTypes.NpyString || tn == NpyTypes.NpyVoid || tn == NpyTypes.NpyObject)
            ByteOrder.NotApplicable
        else
            ByteOrder.Native;
        return DType {
            type_num: tn,
            kind: kindFromChar(npyTypeKind(tn)),
            byteorder: bo,
            itemsize: sz,
            alignment: npyTypeAlignment(tn),
            has_object: tn == NpyTypes.NpyObject,
            time_unit: NpyDatetimeUnit.FrGeneric,
            time_count: 1,
        };
    }

    pub static fn boolType(): DType { return DType.fromTypeNum(NpyTypes.NpyBool); }
    pub static fn int8(): DType { return DType.fromTypeNum(NpyTypes.NpyByte); }
    pub static fn uint8(): DType { return DType.fromTypeNum(NpyTypes.NpyUbyte); }
    pub static fn int16(): DType { return DType.fromTypeNum(NpyTypes.NpyShort); }
    pub static fn uint16(): DType { return DType.fromTypeNum(NpyTypes.NpyUshort); }
    pub static fn int32(): DType { return DType.fromTypeNum(NpyTypes.NpyInt); }
    pub static fn uint32(): DType { return DType.fromTypeNum(NpyTypes.NpyUint); }
    pub static fn int64(): DType { return DType.fromTypeNum(NpyTypes.NpyLongLong); }
    pub static fn uint64(): DType { return DType.fromTypeNum(NpyTypes.NpyULongLong); }
    pub static fn float16(): DType { return DType.fromTypeNum(NpyTypes.NpyHalf); }
    pub static fn float32(): DType { return DType.fromTypeNum(NpyTypes.NpyFloat); }
    pub static fn float64(): DType { return DType.fromTypeNum(NpyTypes.NpyDouble); }
    pub static fn complex64(): DType { return DType.fromTypeNum(NpyTypes.NpyCFloat); }
    pub static fn complex128(): DType { return DType.fromTypeNum(NpyTypes.NpyCDouble); }
    pub static fn objectType(): DType { return DType.fromTypeNum(NpyTypes.NpyObject); }

    pub static fn fixedString(len_bytes: usize): DType {
        return DType {
            type_num: NpyTypes.NpyString,
            kind: DTypeKind.Bytes,
            byteorder: ByteOrder.NotApplicable,
            itemsize: len_bytes,
            alignment: 1,
            has_object: false,
            time_unit: NpyDatetimeUnit.FrGeneric,
            time_count: 1,
        };
    }

    pub static fn fixedUnicode(len_chars: usize): DType {
        return DType {
            type_num: NpyTypes.NpyUnicode,
            kind: DTypeKind.Unicode,
            byteorder: ByteOrder.Native,
            itemsize: len_chars * 4,
            alignment: 4,
            has_object: false,
            time_unit: NpyDatetimeUnit.FrGeneric,
            time_count: 1,
        };
    }

    pub static fn voidBytes(size_bytes: usize): DType {
        return DType {
            type_num: NpyTypes.NpyVoid,
            kind: DTypeKind.Void,
            byteorder: ByteOrder.NotApplicable,
            itemsize: size_bytes,
            alignment: 1,
            has_object: false,
            time_unit: NpyDatetimeUnit.FrGeneric,
            time_count: 1,
        };
    }

    pub static fn datetime64(unit: NpyDatetimeUnit, count: i32): DType {
        return DType {
            type_num: NpyTypes.NpyDatetime,
            kind: DTypeKind.Datetime,
            byteorder: ByteOrder.Native,
            itemsize: 8,
            alignment: 8,
            has_object: false,
            time_unit: unit,
            time_count: if (count <= 0) 1 else count,
        };
    }

    pub static fn timedelta64(unit: NpyDatetimeUnit, count: i32): DType {
        return DType {
            type_num: NpyTypes.NpyTimedelta,
            kind: DTypeKind.Timedelta,
            byteorder: ByteOrder.Native,
            itemsize: 8,
            alignment: 8,
            has_object: false,
            time_unit: unit,
            time_count: if (count <= 0) 1 else count,
        };
    }

    pub fn withByteOrder(bo: ByteOrder): DType {
        return DType {
            type_num: _.type_num,
            kind: _.kind,
            byteorder: bo,
            itemsize: _.itemsize,
            alignment: _.alignment,
            has_object: _.has_object,
            time_unit: _.time_unit,
            time_count: _.time_count,
        };
    }

    pub fn isNativeEndian(): bool {
        return _.byteorder == ByteOrder.Native
            || _.byteorder == ByteOrder.NotApplicable
            || _.byteorder == ByteOrder.Little;
    }

    pub fn isEquivTo(other: DType): bool {
        if (_.kind != other.kind || _.itemsize != other.itemsize) {
            return false;
        }
        if (_.kind == DTypeKind.Datetime || _.kind == DTypeKind.Timedelta) {
            return _.time_unit == other.time_unit && _.time_count == other.time_count;
        }
        return true;
    }

    pub fn isEqualTo(other: DType): bool {
        return _.isEquivTo(other) && _.byteorder == other.byteorder;
    }

    pub fn canCastTo(other: DType, casting: NpyCasting): bool {
        if (_.kind == DTypeKind.Bytes && other.kind == DTypeKind.Bytes) {
            if (casting == NpyCasting.SafeCasting) {
                return other.itemsize >= _.itemsize;
            }
            return casting == NpyCasting.SameKindCasting || casting == NpyCasting.UnsafeCasting || _.itemsize == other.itemsize;
        }
        if (_.kind == DTypeKind.Unicode && other.kind == DTypeKind.Unicode) {
            if (casting == NpyCasting.SafeCasting) {
                return other.itemsize >= _.itemsize;
            }
            return casting == NpyCasting.SameKindCasting || casting == NpyCasting.UnsafeCasting || _.itemsize == other.itemsize;
        }
        return npyCanCast(_.type_num, other.type_num, casting);
    }

    pub fn promoteWith(other: DType): DType {
        if (_.kind == DTypeKind.Bytes && other.kind == DTypeKind.Bytes) {
            const mx = if (_.itemsize > other.itemsize) _.itemsize else other.itemsize;
            return DType.fixedString(mx);
        }
        if (_.kind == DTypeKind.Unicode && other.kind == DTypeKind.Unicode) {
            const mx = if (_.itemsize > other.itemsize) _.itemsize else other.itemsize;
            return DType.fixedUnicode(mx / 4);
        }
        return DType.fromTypeNum(npyPromoteTypes(_.type_num, other.type_num));
    }

    pub fn toDescr(): PyArrayDescr {
        return PyArrayDescr {
            kind: @intFromEnum(_.kind),
            type_char: npyTypeChar(_.type_num),
            byteorder: @intFromEnum(_.byteorder),
            flags: if (_.has_object) 0x7F else 0,
            type_num: _.type_num,
            elsize: _.itemsize,
            alignment: _.alignment,
        };
    }

    pub fn name(): []const u8 {
        return npyTypeName(_.type_num);
    }

    pub fn isInteger(): bool {
        return _.kind == DTypeKind.SignedInt || _.kind == DTypeKind.UnsignedInt;
    }

    pub fn isFloating(): bool {
        return _.kind == DTypeKind.Float;
    }

    pub fn isComplex(): bool {
        return _.kind == DTypeKind.Complex;
    }

    pub fn isNumeric(): bool {
        return _.kind == DTypeKind.Bool || _.isInteger() || _.isFloating() || _.isComplex();
    }

    pub fn formatTypestr(buf: []u8): []const u8 {
        if (buf.len < 4) { return ""; }
        buf[0] = @intFromEnum(_.byteorder);
        buf[1] = @intFromEnum(_.kind);
        const sz_val: usize = if (_.kind == DTypeKind.Unicode) _.itemsize / 4 else _.itemsize;
        const written = std.fmt.bufPrint(buf[2..], "{d}", .{sz_val}) catch return buf[0..2];
        return buf[0..(2 + written.len)];
    }
}

pub fn kindFromChar(ch: u8): DTypeKind {
    switch (ch) {
        'b' => return DTypeKind.Bool,
        'i' => return DTypeKind.SignedInt,
        'u' => return DTypeKind.UnsignedInt,
        'f' => return DTypeKind.Float,
        'c' => return DTypeKind.Complex,
        'm' => return DTypeKind.Timedelta,
        'M' => return DTypeKind.Datetime,
        'O' => return DTypeKind.Object,
        'S' => return DTypeKind.Bytes,
        'U' => return DTypeKind.Unicode,
        else => return DTypeKind.Void,
    }
}

pub fn parseTimeUnitStr(s: []const u8): (NpyDatetimeUnit)? {
    if (std.mem.eql(u8, s, "Y")) { return NpyDatetimeUnit.FrY; }
    if (std.mem.eql(u8, s, "M")) { return NpyDatetimeUnit.FrM; }
    if (std.mem.eql(u8, s, "W")) { return NpyDatetimeUnit.FrW; }
    if (std.mem.eql(u8, s, "D")) { return NpyDatetimeUnit.FrD; }
    if (std.mem.eql(u8, s, "h")) { return NpyDatetimeUnit.FrH; }
    if (std.mem.eql(u8, s, "m")) { return NpyDatetimeUnit.FrMin; }
    if (std.mem.eql(u8, s, "s")) { return NpyDatetimeUnit.FrS; }
    if (std.mem.eql(u8, s, "ms")) { return NpyDatetimeUnit.FrMs; }
    if (std.mem.eql(u8, s, "us")) { return NpyDatetimeUnit.FrUs; }
    if (std.mem.eql(u8, s, "ns")) { return NpyDatetimeUnit.FrNs; }
    if (std.mem.eql(u8, s, "ps")) { return NpyDatetimeUnit.FrPs; }
    if (std.mem.eql(u8, s, "fs")) { return NpyDatetimeUnit.FrFs; }
    if (std.mem.eql(u8, s, "as")) { return NpyDatetimeUnit.FrAs; }
    if (std.mem.eql(u8, s, "generic") || s.len == 0) { return NpyDatetimeUnit.FrGeneric; }
    return null;
}

pub fn parseDType(spec_in: []const u8): (DType)? {
    const spec = std.mem.trim(u8, spec_in, " \t\r\n");
    if (spec.len == 0) { return null; }

    // Named aliases
    if (std.mem.eql(u8, spec, "bool") || std.mem.eql(u8, spec, "?")) { return DType.boolType(); }
    if (std.mem.eql(u8, spec, "int8") || std.mem.eql(u8, spec, "i1") || std.mem.eql(u8, spec, "b")) { return DType.int8(); }
    if (std.mem.eql(u8, spec, "uint8") || std.mem.eql(u8, spec, "u1") || std.mem.eql(u8, spec, "B")) { return DType.uint8(); }
    if (std.mem.eql(u8, spec, "int16") || std.mem.eql(u8, spec, "i2") || std.mem.eql(u8, spec, "h")) { return DType.int16(); }
    if (std.mem.eql(u8, spec, "uint16") || std.mem.eql(u8, spec, "u2") || std.mem.eql(u8, spec, "H")) { return DType.uint16(); }
    if (std.mem.eql(u8, spec, "int32") || std.mem.eql(u8, spec, "i4") || std.mem.eql(u8, spec, "i")) { return DType.int32(); }
    if (std.mem.eql(u8, spec, "uint32") || std.mem.eql(u8, spec, "u4") || std.mem.eql(u8, spec, "I")) { return DType.uint32(); }
    if (std.mem.eql(u8, spec, "int64") || std.mem.eql(u8, spec, "i8") || std.mem.eql(u8, spec, "q") || std.mem.eql(u8, spec, "int")) { return DType.int64(); }
    if (std.mem.eql(u8, spec, "uint64") || std.mem.eql(u8, spec, "u8") || std.mem.eql(u8, spec, "Q") || std.mem.eql(u8, spec, "uint")) { return DType.uint64(); }
    if (std.mem.eql(u8, spec, "float16") || std.mem.eql(u8, spec, "f2") || std.mem.eql(u8, spec, "e")) { return DType.float16(); }
    if (std.mem.eql(u8, spec, "float32") || std.mem.eql(u8, spec, "f4") || std.mem.eql(u8, spec, "f")) { return DType.float32(); }
    if (std.mem.eql(u8, spec, "float64") || std.mem.eql(u8, spec, "f8") || std.mem.eql(u8, spec, "d") || std.mem.eql(u8, spec, "float")) { return DType.float64(); }
    if (std.mem.eql(u8, spec, "complex64") || std.mem.eql(u8, spec, "c8") || std.mem.eql(u8, spec, "F")) { return DType.complex64(); }
    if (std.mem.eql(u8, spec, "complex128") || std.mem.eql(u8, spec, "c16") || std.mem.eql(u8, spec, "D") || std.mem.eql(u8, spec, "complex")) { return DType.complex128(); }
    if (std.mem.eql(u8, spec, "object") || std.mem.eql(u8, spec, "O")) { return DType.objectType(); }

    let bo: ByteOrder = ByteOrder.Native;
    let idx: usize = 0;
    const first = spec[0];
    if (first == '<') {
        bo = ByteOrder.Little;
        idx = 1;
    } else if (first == '>') {
        bo = ByteOrder.Big;
        idx = 1;
    } else if (first == '=') {
        bo = ByteOrder.Native;
        idx = 1;
    } else if (first == '|') {
        bo = ByteOrder.NotApplicable;
        idx = 1;
    }
    if (idx >= spec.len) { return null; }

    const kch = spec[idx];
    const rest = spec[(idx + 1)..];

    if (kch == 'b' && (rest.len == 0 || std.mem.eql(u8, rest, "1"))) {
        return DType.boolType().withByteOrder(ByteOrder.NotApplicable);
    }
    if (kch == 'S') {
        const n = std.fmt.parseInt(usize, rest, 10) catch return null;
        return DType.fixedString(n);
    }
    if (kch == 'U') {
        const n = std.fmt.parseInt(usize, rest, 10) catch return null;
        return DType.fixedUnicode(n).withByteOrder(bo);
    }
    if (kch == 'V') {
        const n = std.fmt.parseInt(usize, rest, 10) catch return null;
        return DType.voidBytes(n);
    }
    if (kch == 'M' || kch == 'm') {
        let unit: NpyDatetimeUnit = NpyDatetimeUnit.FrGeneric;
        if (lb := std.mem.indexOfScalar(u8, rest, '[')) {
            if (rb_rel := std.mem.indexOfScalar(u8, rest[lb..], ']')) {
                const ustr = rest[(lb + 1)..(lb + rb_rel)];
                if (u := parseTimeUnitStr(ustr)) {
                    unit = u;
                } else {
                    return null;
                }
            }
        }
        if (kch == 'M') { return DType.datetime64(unit, 1).withByteOrder(bo); }
        return DType.timedelta64(unit, 1).withByteOrder(bo);
    }

    const sz = std.fmt.parseInt(usize, rest, 10) catch return null;
    if (kch == 'i') {
        if (sz == 1) { return DType.int8().withByteOrder(ByteOrder.NotApplicable); }
        if (sz == 2) { return DType.int16().withByteOrder(bo); }
        if (sz == 4) { return DType.int32().withByteOrder(bo); }
        if (sz == 8) { return DType.int64().withByteOrder(bo); }
    } else if (kch == 'u') {
        if (sz == 1) { return DType.uint8().withByteOrder(ByteOrder.NotApplicable); }
        if (sz == 2) { return DType.uint16().withByteOrder(bo); }
        if (sz == 4) { return DType.uint32().withByteOrder(bo); }
        if (sz == 8) { return DType.uint64().withByteOrder(bo); }
    } else if (kch == 'f') {
        if (sz == 2) { return DType.float16().withByteOrder(bo); }
        if (sz == 4) { return DType.float32().withByteOrder(bo); }
        if (sz == 8) { return DType.float64().withByteOrder(bo); }
    } else if (kch == 'c') {
        if (sz == 8) { return DType.complex64().withByteOrder(bo); }
        if (sz == 16) { return DType.complex128().withByteOrder(bo); }
    }
    return null;
}

pub const MAX_STRUCT_FIELDS: usize = 32;

pub struct FieldDescr {
    pub name: []const u8;
    pub dtype: DType;
    pub offset: usize;

    pub static fn init(name: []const u8, dtype: DType, offset: usize): FieldDescr {
        return FieldDescr { name: name, dtype: dtype, offset: offset };
    }
}

pub struct StructuredDType {
    pub fields: [MAX_STRUCT_FIELDS]FieldDescr;
    pub field_count: usize;
    pub itemsize: usize;
    pub alignment: usize;
    pub aligned: bool;

    pub static fn init(aligned: bool): StructuredDType {
        let sdt = StructuredDType {
            fields: undefined,
            field_count: 0,
            itemsize: 0,
            alignment: 1,
            aligned: aligned,
        };
        let i: usize = 0;
        while (i < MAX_STRUCT_FIELDS) {
            sdt.fields[i] = FieldDescr.init("", DType.uint8(), 0);
            i = i + 1;
        }
        return sdt;
    }

    pub fn addField(*_, name: []const u8, dt: DType): bool {
        if (_.field_count >= MAX_STRUCT_FIELDS) { return false; }
        let offset = _.itemsize;
        if (_.aligned && dt.alignment > 1) {
            const rem = offset % dt.alignment;
            if (rem != 0) {
                offset = offset + (dt.alignment - rem);
            }
            if (dt.alignment > _.alignment) {
                _.alignment = dt.alignment;
            }
        }
        _.fields[_.field_count] = FieldDescr.init(name, dt, offset);
        _.field_count = _.field_count + 1;
        let next_end = offset + dt.itemsize;
        if (_.aligned && _.alignment > 1) {
            const rem2 = next_end % _.alignment;
            if (rem2 != 0) {
                next_end = next_end + (_.alignment - rem2);
            }
        }
        _.itemsize = next_end;
        return true;
    }

    pub fn fieldByName(name: []const u8): (FieldDescr)? {
        let i: usize = 0;
        while (i < _.field_count) {
            if (std.mem.eql(u8, _.fields[i].name, name)) {
                return _.fields[i];
            }
            i = i + 1;
        }
        return null;
    }

    pub fn toVoidDType(): DType {
        return DType {
            type_num: NpyTypes.NpyVoid,
            kind: DTypeKind.Void,
            byteorder: ByteOrder.NotApplicable,
            itemsize: _.itemsize,
            alignment: _.alignment,
            has_object: false,
            time_unit: NpyDatetimeUnit.FrGeneric,
            time_count: 1,
        };
    }
}
