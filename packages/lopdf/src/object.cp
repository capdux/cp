// Core PDF Object model: ObjectId, Object, Dictionary, Stream, StringFormat, PdfErr
// Ported from crates.io/lopdf@0.48.0 src/object.rs & src/error.rs
const std = @import("std");

pub err PdfErr {
    InvalidHeader,
    InvalidTrailer,
    InvalidXref,
    InvalidObject,
    InvalidStream,
    InvalidFilter,
    InvalidEncoding,
    InvalidDateTime,
    InvalidCMap,
    ObjectNotFound,
    DictKeyNotFound,
    TypeMismatch,
    DecryptionFailed,
    IncorrectPassword,
    UnsupportedEncryption,
    UnexpectedEof,
    SyntaxError,
    DecompressionFailed,
    CompressionFailed,
    OutOfBounds,
    OutOfMemory,
}

pub struct ObjectId {
    pub num: u32 = 0;
    pub gen: u16 = 0;

    pub static fn init(num: u32, gen: u16): ObjectId {
        return ObjectId{ num: num, gen: gen };
    }

    pub fn eql(other: ObjectId): bool {
        return _.num == other.num && _.gen == other.gen;
    }

    pub fn pack(): u64 {
        return ((_.num as u64) << 16) | (_.gen as u64);
    }

    pub static fn unpack(v: u64): ObjectId {
        return ObjectId{
            num: (v >> 16) as u32,
            gen: (v & 0xffff) as u16,
        };
    }
}

pub enum StringFormat {
    Literal,
    Hexadecimal,
}

pub enum ObjectKind {
    Null,
    Boolean,
    Integer,
    Real,
    Name,
    String,
    Array,
    Dictionary,
    Stream,
    Reference,
}

pub struct DictEntry {
    pub key: []u8;
    pub value: *Object;
}

pub struct Dictionary {
    pub alloc: std.mem.Allocator;
    pub entries: std.ArrayListUnmanaged(DictEntry);

    pub static fn init(alloc: std.mem.Allocator): Dictionary {
        return Dictionary{
            alloc: alloc,
            entries: std.ArrayListUnmanaged(DictEntry).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i].key); }
            _.entries.items[i].value.deinit(_.alloc);
            unsafe { _.alloc.destroy(_.entries.items[i].value); }
            i += 1;
        }
        _.entries.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn has(key: string): bool {
        return _.get(key) != null;
    }

    pub fn get(key: string): (*Object)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn set(*_, key: string, val: Object): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value.deinit(_.alloc);
                _.entries.items[i].value.* = val;
                return;
            }
            i += 1;
        }
        const kdup = unsafe { _.alloc.dupe(u8, key) }?;
        errdefer { unsafe { _.alloc.free(kdup); } }
        let obj_ptr = unsafe { _.alloc.create(Object) }?;
        obj_ptr.* = val;
        _.entries.append(_.alloc, DictEntry{ key: kdup, value: obj_ptr })?;
    }

    pub fn remove(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                unsafe { _.alloc.free(_.entries.items[i].key); }
                _.entries.items[i].value.deinit(_.alloc);
                unsafe { _.alloc.destroy(_.entries.items[i].value); }
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getInteger(key: string): !i64 {
        const o = _.get(key) orelse return PdfErr.DictKeyNotFound;
        return o.asI64();
    }

    pub fn getName(key: string): !string {
        const o = _.get(key) orelse return PdfErr.DictKeyNotFound;
        return o.asName();
    }

    pub fn getReference(key: string): !ObjectId {
        const o = _.get(key) orelse return PdfErr.DictKeyNotFound;
        return o.asReference();
    }

    pub fn clone(alloc: std.mem.Allocator): !Dictionary {
        let out = Dictionary.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const cval = _.entries.items[i].value.clone(alloc)?;
            out.set(_.entries.items[i].key, cval)?;
            i += 1;
        }
        return out;
    }
}

pub struct Stream {
    pub dict: Dictionary;
    pub content: []u8;
    pub allows_compression: bool = true;
    pub start_position: usize? = null;

    pub static fn init(alloc: std.mem.Allocator, dict: Dictionary, content: []const u8): !Stream {
        const cdup = unsafe { alloc.dupe(u8, content) }?;
        let st = Stream{
            dict: dict,
            content: cdup,
            allows_compression: true,
        };
        st.dict.set("Length", Object.integer(content.len as i64))?;
        return st;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.dict.deinit();
        if (_.content.len > 0) {
            unsafe { alloc.free(_.content); }
        }
        _.content = &.{};
    }

    pub fn setContent(*_, alloc: std.mem.Allocator, new_content: []const u8): !void {
        const dup = unsafe { alloc.dupe(u8, new_content) }?;
        if (_.content.len > 0) {
            unsafe { alloc.free(_.content); }
        }
        _.content = dup;
        _.dict.set("Length", Object.integer(new_content.len as i64))?;
    }

    pub fn isCompressed(): bool {
        return _.dict.has("Filter");
    }

    pub fn clone(alloc: std.mem.Allocator): !Stream {
        let d = _.dict.clone(alloc)?;
        errdefer d.deinit();
        const c = unsafe { alloc.dupe(u8, _.content) }?;
        return Stream{
            dict: d,
            content: c,
            allows_compression: _.allows_compression,
            start_position: _.start_position,
        };
    }
}

pub struct Object {
    pub kind: ObjectKind = .Null;
    pub bool_val: bool = false;
    pub int_val: i64 = 0;
    pub real_val: f64 = 0.0;
    pub bytes_val: []u8 = &.{},
    pub str_format: StringFormat = .Literal,
    pub array_val: std.ArrayListUnmanaged(*Object) = std.ArrayListUnmanaged(*Object).empty,
    pub dict_val: Dictionary? = null,
    pub stream_val: Stream? = null,
    pub ref_val: ObjectId = ObjectId{},

    pub static fn nullObj(): Object {
        return Object{ kind: .Null };
    }

    pub static fn boolean(v: bool): Object {
        return Object{ kind: .Boolean, bool_val: v };
    }

    pub static fn integer(v: i64): Object {
        return Object{ kind: .Integer, int_val: v };
    }

    pub static fn real(v: f64): Object {
        return Object{ kind: .Real, real_val: v };
    }

    pub static fn name(alloc: std.mem.Allocator, s: string): !Object {
        return Object{ kind: .Name, bytes_val: unsafe { alloc.dupe(u8, s) }? };
    }

    pub static fn stringLiteral(alloc: std.mem.Allocator, s: []const u8): !Object {
        return Object{ kind: .String, bytes_val: unsafe { alloc.dupe(u8, s) }?, str_format: .Literal };
    }

    pub static fn stringHex(alloc: std.mem.Allocator, s: []const u8): !Object {
        return Object{ kind: .String, bytes_val: unsafe { alloc.dupe(u8, s) }?, str_format: .Hexadecimal };
    }

    pub static fn array(): Object {
        return Object{
            kind: .Array,
            array_val: std.ArrayListUnmanaged(*Object).empty,
        };
    }

    pub static fn dictionary(d: Dictionary): Object {
        return Object{ kind: .Dictionary, dict_val: d };
    }

    pub static fn stream(s: Stream): Object {
        return Object{ kind: .Stream, stream_val: s };
    }

    pub static fn reference(id: ObjectId): Object {
        return Object{ kind: .Reference, ref_val: id };
    }

    pub fn arrayPush(*_, alloc: std.mem.Allocator, item: Object): !void {
        if (_.kind != .Array) {
            return PdfErr.TypeMismatch;
        }
        let ptr = unsafe { alloc.create(Object) }?;
        ptr.* = item;
        _.array_val.append(alloc, ptr)?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Name, .String => {
                if (_.bytes_val.len > 0) {
                    unsafe { alloc.free(_.bytes_val); }
                }
                _.bytes_val = &.{};
            },
            .Array => {
                let i: usize = 0;
                while (i < _.array_val.items.len) {
                    _.array_val.items[i].deinit(alloc);
                    unsafe { alloc.destroy(_.array_val.items[i]); }
                    i += 1;
                }
                _.array_val.deinit(alloc);
            },
            .Dictionary => {
                if (d := _.dict_val) {
                    let dm = d;
                    dm.deinit();
                    _.dict_val = null;
                }
            },
            .Stream => {
                if (s := _.stream_val) {
                    let sm = s;
                    sm.deinit(alloc);
                    _.stream_val = null;
                }
            },
            else => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Object {
        return switch (_.kind) {
            .Null => Object.nullObj(),
            .Boolean => Object.boolean(_.bool_val),
            .Integer => Object.integer(_.int_val),
            .Real => Object.real(_.real_val),
            .Name => Object.name(alloc, _.bytes_val),
            .String => Object{
                kind: .String,
                bytes_val: unsafe { alloc.dupe(u8, _.bytes_val) }?,
                str_format: _.str_format,
            },
            .Reference => Object.reference(_.ref_val),
            .Array => {
                let arr = Object.array();
                errdefer arr.deinit(alloc);
                let i: usize = 0;
                while (i < _.array_val.items.len) {
                    const ci = _.array_val.items[i].clone(alloc)?;
                    arr.arrayPush(alloc, ci)?;
                    i += 1;
                }
                return arr;
            },
            .Dictionary => {
                if (d := _.dict_val) {
                    return Object.dictionary(d.clone(alloc)?);
                }
                return Object.dictionary(Dictionary.init(alloc));
            },
            .Stream => {
                if (s := _.stream_val) {
                    return Object.stream(s.clone(alloc)?);
                }
                return PdfErr.InvalidStream;
            },
        };
    }

    pub fn isNull(): bool { return _.kind == .Null; }
    pub fn asBool(): !bool {
        if (_.kind != .Boolean) { return PdfErr.TypeMismatch; }
        return _.bool_val;
    }
    pub fn asI64(): !i64 {
        if (_.kind != .Integer) { return PdfErr.TypeMismatch; }
        return _.int_val;
    }
    pub fn asF64(): !f64 {
        if (_.kind == .Real) { return _.real_val; }
        if (_.kind == .Integer) { return _.int_val as f64; }
        return PdfErr.TypeMismatch;
    }
    pub fn asName(): !string {
        if (_.kind != .Name) { return PdfErr.TypeMismatch; }
        return _.bytes_val;
    }
    pub fn asStr(): ![]const u8 {
        if (_.kind != .String) { return PdfErr.TypeMismatch; }
        return _.bytes_val;
    }
    pub fn asReference(): !ObjectId {
        if (_.kind != .Reference) { return PdfErr.TypeMismatch; }
        return _.ref_val;
    }
    pub fn typeName(): string {
        return switch (_.kind) {
            .Null => "Null",
            .Boolean => "Boolean",
            .Integer => "Integer",
            .Real => "Real",
            .Name => "Name",
            .String => "String",
            .Array => "Array",
            .Dictionary => "Dictionary",
            .Stream => "Stream",
            .Reference => "Reference",
        };
    }
}
