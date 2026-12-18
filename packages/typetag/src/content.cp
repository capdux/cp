// typetag/src/content.cp — Content IR, Arena store, ContentDeserializer, Seq/Map/Enum deserializers, and JSON codec.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/content.rs`).

import { CpVec } from "cap:col";
import {
    TypetagError,
    Unexpected,
    bytesEq,
    appendBytes,
    appendU64,
    appendI64,
    appendF64,
    appendJsonEscapedStr,
} from "./error.cp";

pub enum ContentKind {
    Bool,
    U8,
    U16,
    U32,
    U64,
    I8,
    I16,
    I32,
    I64,
    F32,
    F64,
    Char,
    Str,
    Bytes,
    None,
    Some,
    Unit,
    Newtype,
    Seq,
    Map,
    Enum,
}

pub struct Content {
    kind: ContentKind = ContentKind.Unit;
    bool_val: bool = false;
    u64_val: u64 = 0;
    i64_val: i64 = 0;
    f64_val: f64 = 0.0;
    char_val: u32 = 0;
    str_start: usize = 0;
    str_len: usize = 0;
    child_id: usize = 0;
    // For Seq: items stored in store.children[start .. start + len]
    // For Map: key ids in store.map_keys[start .. start + len], val ids in store.map_vals[start .. start + len]
    start: usize = 0;
    len: usize = 0;
    has_child: bool = false;

    pub fn isUnit(): bool {
        return _.kind == ContentKind.Unit;
    }

    pub fn isNone(): bool {
        return _.kind == ContentKind.None;
    }

    pub fn isSome(): bool {
        return _.kind == ContentKind.Some;
    }

    pub fn isBool(): bool {
        return _.kind == ContentKind.Bool;
    }

    pub fn isStr(): bool {
        return _.kind == ContentKind.Str;
    }

    pub fn isBytes(): bool {
        return _.kind == ContentKind.Bytes;
    }

    pub fn isSeq(): bool {
        return _.kind == ContentKind.Seq;
    }

    pub fn isMap(): bool {
        return _.kind == ContentKind.Map;
    }

    pub fn isEnum(): bool {
        return _.kind == ContentKind.Enum;
    }

    pub fn isNewtype(): bool {
        return _.kind == ContentKind.Newtype;
    }

    pub fn isUnsigned(): bool {
        return _.kind == ContentKind.U8 || _.kind == ContentKind.U16 ||
            _.kind == ContentKind.U32 || _.kind == ContentKind.U64;
    }

    pub fn isSigned(): bool {
        return _.kind == ContentKind.I8 || _.kind == ContentKind.I16 ||
            _.kind == ContentKind.I32 || _.kind == ContentKind.I64;
    }

    pub fn isFloat(): bool {
        return _.kind == ContentKind.F32 || _.kind == ContentKind.F64;
    }

    pub fn unexpected(store: *const ContentStore, id: usize): Unexpected {
        match (_.kind) {
            ContentKind.Bool => return Unexpected.fromBool(_.bool_val),
            ContentKind.U8 => return Unexpected.fromUnsigned(_.u64_val),
            ContentKind.U16 => return Unexpected.fromUnsigned(_.u64_val),
            ContentKind.U32 => return Unexpected.fromUnsigned(_.u64_val),
            ContentKind.U64 => return Unexpected.fromUnsigned(_.u64_val),
            ContentKind.I8 => return Unexpected.fromSigned(_.i64_val),
            ContentKind.I16 => return Unexpected.fromSigned(_.i64_val),
            ContentKind.I32 => return Unexpected.fromSigned(_.i64_val),
            ContentKind.I64 => return Unexpected.fromSigned(_.i64_val),
            ContentKind.F32 => return Unexpected.fromFloat(_.f64_val),
            ContentKind.F64 => return Unexpected.fromFloat(_.f64_val),
            ContentKind.Char => return Unexpected.fromChar(_.char_val),
            ContentKind.Str => return Unexpected.fromStr(store.getStr(id)),
            ContentKind.Bytes => return Unexpected.fromBytes(),
            ContentKind.None => return Unexpected.fromOption(),
            ContentKind.Some => return Unexpected.fromOption(),
            ContentKind.Unit => return Unexpected.fromUnit(),
            ContentKind.Newtype => return Unexpected.fromNewtypeStruct(),
            ContentKind.Seq => return Unexpected.fromSeq(),
            ContentKind.Map => return Unexpected.fromMap(),
            ContentKind.Enum => return Unexpected.fromEnum(),
        }
    }
}

pub struct ContentStore {
    nodes: CpVec<Content> = CpVec<Content>.new();
    strings: CpVec<u8> = CpVec<u8>.new();
    children: CpVec<usize> = CpVec<usize>.new();
    map_keys: CpVec<usize> = CpVec<usize>.new();
    map_vals: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(): ContentStore {
        return ContentStore{
            nodes: CpVec<Content>.new(),
            strings: CpVec<u8>.new(),
            children: CpVec<usize>.new(),
            map_keys: CpVec<usize>.new(),
            map_vals: CpVec<usize>.new(),
        };
    }

    pub fn nodeCount(): usize {
        return _.nodes.len;
    }

    pub fn get(id: usize): Content {
        if (id >= _.nodes.len) {
            return Content{};
        }
        return _.nodes.get(id).?;
    }

    pub fn pushNode(*_, node: Content): usize {
        const id = _.nodes.len;
        _.nodes.push(node);
        return id;
    }

    pub fn allocBytes(*_, data: []const u8): [usize, usize] {
        const start = _.strings.len;
        let i: usize = 0;
        while (i < data.len) {
            _.strings.push(data[i]);
            i += 1;
        }
        return [start, data.len];
    }

    pub fn getStr(id: usize): []const u8 {
        if (id >= _.nodes.len) {
            return "";
        }
        const n = _.nodes.get(id).?;
        if (n.str_start + n.str_len > _.strings.len) {
            return "";
        }
        return _.strings.asSlice()[n.str_start .. n.str_start + n.str_len];
    }

    pub fn getBytes(id: usize): []const u8 {
        return _.getStr(id);
    }

    pub fn addBool(*_, v: bool): usize {
        return _.pushNode(Content{ kind: ContentKind.Bool, bool_val: v });
    }

    pub fn addU8(*_, v: u8): usize {
        return _.pushNode(Content{ kind: ContentKind.U8, u64_val: u64(v) });
    }

    pub fn addU16(*_, v: u16): usize {
        return _.pushNode(Content{ kind: ContentKind.U16, u64_val: u64(v) });
    }

    pub fn addU32(*_, v: u32): usize {
        return _.pushNode(Content{ kind: ContentKind.U32, u64_val: u64(v) });
    }

    pub fn addU64(*_, v: u64): usize {
        return _.pushNode(Content{ kind: ContentKind.U64, u64_val: v });
    }

    pub fn addI8(*_, v: i8): usize {
        return _.pushNode(Content{ kind: ContentKind.I8, i64_val: i64(v) });
    }

    pub fn addI16(*_, v: i16): usize {
        return _.pushNode(Content{ kind: ContentKind.I16, i64_val: i64(v) });
    }

    pub fn addI32(*_, v: i32): usize {
        return _.pushNode(Content{ kind: ContentKind.I32, i64_val: i64(v) });
    }

    pub fn addI64(*_, v: i64): usize {
        return _.pushNode(Content{ kind: ContentKind.I64, i64_val: v });
    }

    pub fn addF32(*_, v: f32): usize {
        return _.pushNode(Content{ kind: ContentKind.F32, f64_val: f64(v) });
    }

    pub fn addF64(*_, v: f64): usize {
        return _.pushNode(Content{ kind: ContentKind.F64, f64_val: v });
    }

    pub fn addChar(*_, v: u32): usize {
        return _.pushNode(Content{ kind: ContentKind.Char, char_val: v });
    }

    pub fn addStr(*_, s: []const u8): usize {
        const [start, len] = _.allocBytes(s);
        return _.pushNode(Content{
            kind: ContentKind.Str,
            str_start: start,
            str_len: len,
        });
    }

    pub fn addBytes(*_, b: []const u8): usize {
        const [start, len] = _.allocBytes(b);
        return _.pushNode(Content{
            kind: ContentKind.Bytes,
            str_start: start,
            str_len: len,
        });
    }

    pub fn addNone(*_): usize {
        return _.pushNode(Content{ kind: ContentKind.None });
    }

    pub fn addSome(*_, inner_id: usize): usize {
        return _.pushNode(Content{
            kind: ContentKind.Some,
            child_id: inner_id,
            has_child: true,
        });
    }

    pub fn addUnit(*_): usize {
        return _.pushNode(Content{ kind: ContentKind.Unit });
    }

    pub fn addNewtype(*_, inner_id: usize): usize {
        return _.pushNode(Content{
            kind: ContentKind.Newtype,
            child_id: inner_id,
            has_child: true,
        });
    }

    pub fn addSeq(*_, items: []const usize): usize {
        const start = _.children.len;
        let i: usize = 0;
        while (i < items.len) {
            _.children.push(items[i]);
            i += 1;
        }
        return _.pushNode(Content{
            kind: ContentKind.Seq,
            start: start,
            len: items.len,
        });
    }

    pub fn addMap(*_, keys: []const usize, vals: []const usize): usize {
        let count = keys.len;
        if (vals.len < count) {
            count = vals.len;
        }
        const start = _.map_keys.len;
        let i: usize = 0;
        while (i < count) {
            _.map_keys.push(keys[i]);
            _.map_vals.push(vals[i]);
            i += 1;
        }
        return _.pushNode(Content{
            kind: ContentKind.Map,
            start: start,
            len: count,
        });
    }

    pub fn addEnumUnit(*_, variant_name: []const u8): usize {
        const [start, len] = _.allocBytes(variant_name);
        return _.pushNode(Content{
            kind: ContentKind.Enum,
            str_start: start,
            str_len: len,
            has_child: false,
        });
    }

    pub fn addEnumWithPayload(*_, variant_name: []const u8, payload_id: usize): usize {
        const [start, len] = _.allocBytes(variant_name);
        return _.pushNode(Content{
            kind: ContentKind.Enum,
            str_start: start,
            str_len: len,
            child_id: payload_id,
            has_child: true,
        });
    }

    pub fn seqLen(id: usize): usize {
        const n = _.get(id);
        if (n.kind != ContentKind.Seq) {
            return 0;
        }
        return n.len;
    }

    pub fn seqGet(id: usize, idx: usize): usize? {
        const n = _.get(id);
        if (n.kind != ContentKind.Seq || idx >= n.len) {
            return null;
        }
        return _.children.get(n.start + idx).?;
    }

    pub fn mapLen(id: usize): usize {
        const n = _.get(id);
        if (n.kind != ContentKind.Map) {
            return 0;
        }
        return n.len;
    }

    pub fn mapKeyAt(id: usize, idx: usize): usize? {
        const n = _.get(id);
        if (n.kind != ContentKind.Map || idx >= n.len) {
            return null;
        }
        return _.map_keys.get(n.start + idx).?;
    }

    pub fn mapValAt(id: usize, idx: usize): usize? {
        const n = _.get(id);
        if (n.kind != ContentKind.Map || idx >= n.len) {
            return null;
        }
        return _.map_vals.get(n.start + idx).?;
    }

    pub fn mapGetByStr(id: usize, key_str: []const u8): usize? {
        const n = _.get(id);
        if (n.kind != ContentKind.Map) {
            return null;
        }
        let i: usize = 0;
        while (i < n.len) {
            const k_id = _.map_keys.get(n.start + i).?;
            const k_node = _.get(k_id);
            if (k_node.kind == ContentKind.Str && bytesEq(_.getStr(k_id), key_str)) {
                return _.map_vals.get(n.start + i).?;
            }
            i += 1;
        }
        return null;
    }

    pub fn cloneNode(*_, id: usize): usize {
        const n = _.get(id);
        match (n.kind) {
            ContentKind.Bool => return _.addBool(n.bool_val),
            ContentKind.U8 => return _.addU8(u8(n.u64_val)),
            ContentKind.U16 => return _.addU16(u16(n.u64_val)),
            ContentKind.U32 => return _.addU32(u32(n.u64_val)),
            ContentKind.U64 => return _.addU64(n.u64_val),
            ContentKind.I8 => return _.addI8(i8(n.i64_val)),
            ContentKind.I16 => return _.addI16(i16(n.i64_val)),
            ContentKind.I32 => return _.addI32(i32(n.i64_val)),
            ContentKind.I64 => return _.addI64(n.i64_val),
            ContentKind.F32 => return _.addF32(f32(n.f64_val)),
            ContentKind.F64 => return _.addF64(n.f64_val),
            ContentKind.Char => return _.addChar(n.char_val),
            ContentKind.Str => return _.addStr(_.getStr(id)),
            ContentKind.Bytes => return _.addBytes(_.getBytes(id)),
            ContentKind.None => return _.addNone(),
            ContentKind.Some => {
                const c = _.cloneNode(n.child_id);
                return _.addSome(c);
            },
            ContentKind.Unit => return _.addUnit(),
            ContentKind.Newtype => {
                const c = _.cloneNode(n.child_id);
                return _.addNewtype(c);
            },
            ContentKind.Seq => {
                let items = CpVec<usize>.new();
                let i: usize = 0;
                while (i < n.len) {
                    const child = _.children.get(n.start + i).?;
                    items.push(_.cloneNode(child));
                    i += 1;
                }
                return _.addSeq(items.asSlice());
            },
            ContentKind.Map => {
                let ks = CpVec<usize>.new();
                let vs = CpVec<usize>.new();
                let i: usize = 0;
                while (i < n.len) {
                    const k = _.map_keys.get(n.start + i).?;
                    const v = _.map_vals.get(n.start + i).?;
                    ks.push(_.cloneNode(k));
                    vs.push(_.cloneNode(v));
                    i += 1;
                }
                return _.addMap(ks.asSlice(), vs.asSlice());
            },
            ContentKind.Enum => {
                const vname = _.getStr(id);
                if (n.has_child) {
                    const c = _.cloneNode(n.child_id);
                    return _.addEnumWithPayload(vname, c);
                }
                return _.addEnumUnit(vname);
            },
        }
    }

    pub fn deepEq(a_id: usize, b_id: usize): bool {
        const a = _.get(a_id);
        const b = _.get(b_id);
        if (a.kind != b.kind) {
            return false;
        }
        match (a.kind) {
            ContentKind.Bool => return a.bool_val == b.bool_val,
            ContentKind.U8 => return a.u64_val == b.u64_val,
            ContentKind.U16 => return a.u64_val == b.u64_val,
            ContentKind.U32 => return a.u64_val == b.u64_val,
            ContentKind.U64 => return a.u64_val == b.u64_val,
            ContentKind.I8 => return a.i64_val == b.i64_val,
            ContentKind.I16 => return a.i64_val == b.i64_val,
            ContentKind.I32 => return a.i64_val == b.i64_val,
            ContentKind.I64 => return a.i64_val == b.i64_val,
            ContentKind.F32 => return a.f64_val == b.f64_val,
            ContentKind.F64 => return a.f64_val == b.f64_val,
            ContentKind.Char => return a.char_val == b.char_val,
            ContentKind.Str => return bytesEq(_.getStr(a_id), _.getStr(b_id)),
            ContentKind.Bytes => return bytesEq(_.getBytes(a_id), _.getBytes(b_id)),
            ContentKind.None => return true,
            ContentKind.Unit => return true,
            ContentKind.Some => return _.deepEq(a.child_id, b.child_id),
            ContentKind.Newtype => return _.deepEq(a.child_id, b.child_id),
            ContentKind.Seq => {
                if (a.len != b.len) {
                    return false;
                }
                let i: usize = 0;
                while (i < a.len) {
                    if (!_.deepEq(_.children.get(a.start + i).?, _.children.get(b.start + i).?)) {
                        return false;
                    }
                    i += 1;
                }
                return true;
            },
            ContentKind.Map => {
                if (a.len != b.len) {
                    return false;
                }
                let i: usize = 0;
                while (i < a.len) {
                    const ak = _.map_keys.get(a.start + i).?;
                    const av = _.map_vals.get(a.start + i).?;
                    const bk = _.map_keys.get(b.start + i).?;
                    const bv = _.map_vals.get(b.start + i).?;
                    if (!_.deepEq(ak, bk) || !_.deepEq(av, bv)) {
                        return false;
                    }
                    i += 1;
                }
                return true;
            },
            ContentKind.Enum => {
                if (!bytesEq(_.getStr(a_id), _.getStr(b_id))) {
                    return false;
                }
                if (a.has_child != b.has_child) {
                    return false;
                }
                if (a.has_child) {
                    return _.deepEq(a.child_id, b.child_id);
                }
                return true;
            },
        }
    }

    pub fn toJsonInto(id: usize, out: *CpVec<u8>) {
        const n = _.get(id);
        match (n.kind) {
            ContentKind.Bool => {
                if (n.bool_val) {
                    appendBytes(out, "true");
                } else {
                    appendBytes(out, "false");
                }
            },
            ContentKind.U8 => appendU64(out, n.u64_val),
            ContentKind.U16 => appendU64(out, n.u64_val),
            ContentKind.U32 => appendU64(out, n.u64_val),
            ContentKind.U64 => appendU64(out, n.u64_val),
            ContentKind.I8 => appendI64(out, n.i64_val),
            ContentKind.I16 => appendI64(out, n.i64_val),
            ContentKind.I32 => appendI64(out, n.i64_val),
            ContentKind.I64 => appendI64(out, n.i64_val),
            ContentKind.F32 => appendF64(out, n.f64_val),
            ContentKind.F64 => appendF64(out, n.f64_val),
            ContentKind.Char => {
                let cbuf: [4]u8 = [0; 4];
                const clen = encodeUtf8Char(n.char_val, *cbuf);
                appendJsonEscapedStr(out, cbuf[0 .. clen]);
            },
            ContentKind.Str => appendJsonEscapedStr(out, _.getStr(id)),
            ContentKind.Bytes => {
                const bs = _.getBytes(id);
                out.push('[');
                let i: usize = 0;
                while (i < bs.len) {
                    if (i > 0) {
                        out.push(',');
                    }
                    appendU64(out, u64(bs[i]));
                    i += 1;
                }
                out.push(']');
            },
            ContentKind.None => appendBytes(out, "null"),
            ContentKind.Unit => appendBytes(out, "null"),
            ContentKind.Some => _.toJsonInto(n.child_id, out),
            ContentKind.Newtype => _.toJsonInto(n.child_id, out),
            ContentKind.Seq => {
                out.push('[');
                let i: usize = 0;
                while (i < n.len) {
                    if (i > 0) {
                        out.push(',');
                    }
                    _.toJsonInto(_.children.get(n.start + i).?, out);
                    i += 1;
                }
                out.push(']');
            },
            ContentKind.Map => {
                out.push('{');
                let i: usize = 0;
                while (i < n.len) {
                    if (i > 0) {
                        out.push(',');
                    }
                    const k_id = _.map_keys.get(n.start + i).?;
                    const v_id = _.map_vals.get(n.start + i).?;
                    const k_node = _.get(k_id);
                    if (k_node.kind == ContentKind.Str) {
                        appendJsonEscapedStr(out, _.getStr(k_id));
                    } else {
                        out.push('"');
                        _.toJsonInto(k_id, out);
                        out.push('"');
                    }
                    out.push(':');
                    _.toJsonInto(v_id, out);
                    i += 1;
                }
                out.push('}');
            },
            ContentKind.Enum => {
                if (n.has_child) {
                    out.push('{');
                    appendJsonEscapedStr(out, _.getStr(id));
                    out.push(':');
                    _.toJsonInto(n.child_id, out);
                    out.push('}');
                } else {
                    appendJsonEscapedStr(out, _.getStr(id));
                }
            },
        }
    }
}

fn encodeUtf8Char(cp: u32, out: *[4]u8): usize {
    if (cp < 0x80) {
        out[0] = u8(cp);
        return 1;
    }
    if (cp < 0x800) {
        out[0] = u8(0xC0 | (cp >> 6));
        out[1] = u8(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = u8(0xE0 | (cp >> 12));
        out[1] = u8(0x80 | ((cp >> 6) & 0x3F));
        out[2] = u8(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = u8(0xF0 | (cp >> 18));
    out[1] = u8(0x80 | ((cp >> 12) & 0x3F));
    out[2] = u8(0x80 | ((cp >> 6) & 0x3F));
    out[3] = u8(0x80 | (cp & 0x3F));
    return 4;
}

// ============================================================================
// ContentDeserializer, SeqDeserializer, MapDeserializer, EnumDeserializer, VariantDeserializer
// ============================================================================

pub struct DeserResult<T> {
    ok: bool = false;
    value: T = undefined;
    err: TypetagError = TypetagError{};

    pub static fn success(v: T): DeserResult<T> {
        return DeserResult<T>{ ok: true, value: v, err: TypetagError{} };
    }

    pub static fn fail(e: TypetagError): DeserResult<T> {
        return DeserResult<T>{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

pub struct ContentDeserializer {
    id: usize = 0;

    pub static fn new(id: usize): ContentDeserializer {
        return ContentDeserializer{ id: id };
    }

    pub fn deserializeBool(store: *const ContentStore): DeserResult<bool> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Bool) {
            return DeserResult<bool>.success(n.bool_val);
        }
        return DeserResult<bool>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a boolean"));
    }

    pub fn deserializeI8(store: *const ContentStore): DeserResult<i8> {
        const res = _.deserializeI64(store);
        if (!res.ok) {
            return DeserResult<i8>.fail(res.err);
        }
        if (res.value < -128 || res.value > 127) {
            return DeserResult<i8>.fail(TypetagError.invalidValue(Unexpected.fromSigned(res.value), "i8"));
        }
        return DeserResult<i8>.success(i8(res.value));
    }

    pub fn deserializeI16(store: *const ContentStore): DeserResult<i16> {
        const res = _.deserializeI64(store);
        if (!res.ok) {
            return DeserResult<i16>.fail(res.err);
        }
        if (res.value < -32768 || res.value > 32767) {
            return DeserResult<i16>.fail(TypetagError.invalidValue(Unexpected.fromSigned(res.value), "i16"));
        }
        return DeserResult<i16>.success(i16(res.value));
    }

    pub fn deserializeI32(store: *const ContentStore): DeserResult<i32> {
        const res = _.deserializeI64(store);
        if (!res.ok) {
            return DeserResult<i32>.fail(res.err);
        }
        if (res.value < -2147483648 || res.value > 2147483647) {
            return DeserResult<i32>.fail(TypetagError.invalidValue(Unexpected.fromSigned(res.value), "i32"));
        }
        return DeserResult<i32>.success(i32(res.value));
    }

    pub fn deserializeI64(store: *const ContentStore): DeserResult<i64> {
        const n = store.get(_.id);
        match (n.kind) {
            ContentKind.I8 => return DeserResult<i64>.success(n.i64_val),
            ContentKind.I16 => return DeserResult<i64>.success(n.i64_val),
            ContentKind.I32 => return DeserResult<i64>.success(n.i64_val),
            ContentKind.I64 => return DeserResult<i64>.success(n.i64_val),
            ContentKind.U8 => return DeserResult<i64>.success(i64(n.u64_val)),
            ContentKind.U16 => return DeserResult<i64>.success(i64(n.u64_val)),
            ContentKind.U32 => return DeserResult<i64>.success(i64(n.u64_val)),
            ContentKind.U64 => {
                if (n.u64_val > 9223372036854775807) {
                    return DeserResult<i64>.fail(TypetagError.invalidValue(Unexpected.fromUnsigned(n.u64_val), "i64"));
                }
                return DeserResult<i64>.success(i64(n.u64_val));
            },
            _ => return DeserResult<i64>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "an integer")),
        }
    }

    pub fn deserializeU8(store: *const ContentStore): DeserResult<u8> {
        const res = _.deserializeU64(store);
        if (!res.ok) {
            return DeserResult<u8>.fail(res.err);
        }
        if (res.value > 255) {
            return DeserResult<u8>.fail(TypetagError.invalidValue(Unexpected.fromUnsigned(res.value), "u8"));
        }
        return DeserResult<u8>.success(u8(res.value));
    }

    pub fn deserializeU16(store: *const ContentStore): DeserResult<u16> {
        const res = _.deserializeU64(store);
        if (!res.ok) {
            return DeserResult<u16>.fail(res.err);
        }
        if (res.value > 65535) {
            return DeserResult<u16>.fail(TypetagError.invalidValue(Unexpected.fromUnsigned(res.value), "u16"));
        }
        return DeserResult<u16>.success(u16(res.value));
    }

    pub fn deserializeU32(store: *const ContentStore): DeserResult<u32> {
        const res = _.deserializeU64(store);
        if (!res.ok) {
            return DeserResult<u32>.fail(res.err);
        }
        if (res.value > 4294967295) {
            return DeserResult<u32>.fail(TypetagError.invalidValue(Unexpected.fromUnsigned(res.value), "u32"));
        }
        return DeserResult<u32>.success(u32(res.value));
    }

    pub fn deserializeU64(store: *const ContentStore): DeserResult<u64> {
        const n = store.get(_.id);
        match (n.kind) {
            ContentKind.U8 => return DeserResult<u64>.success(n.u64_val),
            ContentKind.U16 => return DeserResult<u64>.success(n.u64_val),
            ContentKind.U32 => return DeserResult<u64>.success(n.u64_val),
            ContentKind.U64 => return DeserResult<u64>.success(n.u64_val),
            ContentKind.I8 => {
                if (n.i64_val < 0) {
                    return DeserResult<u64>.fail(TypetagError.invalidValue(Unexpected.fromSigned(n.i64_val), "u64"));
                }
                return DeserResult<u64>.success(u64(n.i64_val));
            },
            ContentKind.I16 => {
                if (n.i64_val < 0) {
                    return DeserResult<u64>.fail(TypetagError.invalidValue(Unexpected.fromSigned(n.i64_val), "u64"));
                }
                return DeserResult<u64>.success(u64(n.i64_val));
            },
            ContentKind.I32 => {
                if (n.i64_val < 0) {
                    return DeserResult<u64>.fail(TypetagError.invalidValue(Unexpected.fromSigned(n.i64_val), "u64"));
                }
                return DeserResult<u64>.success(u64(n.i64_val));
            },
            ContentKind.I64 => {
                if (n.i64_val < 0) {
                    return DeserResult<u64>.fail(TypetagError.invalidValue(Unexpected.fromSigned(n.i64_val), "u64"));
                }
                return DeserResult<u64>.success(u64(n.i64_val));
            },
            _ => return DeserResult<u64>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "an unsigned integer")),
        }
    }

    pub fn deserializeF32(store: *const ContentStore): DeserResult<f32> {
        const res = _.deserializeF64(store);
        if (!res.ok) {
            return DeserResult<f32>.fail(res.err);
        }
        return DeserResult<f32>.success(f32(res.value));
    }

    pub fn deserializeF64(store: *const ContentStore): DeserResult<f64> {
        const n = store.get(_.id);
        match (n.kind) {
            ContentKind.F32 => return DeserResult<f64>.success(n.f64_val),
            ContentKind.F64 => return DeserResult<f64>.success(n.f64_val),
            ContentKind.U8 => return DeserResult<f64>.success(f64(n.u64_val)),
            ContentKind.U16 => return DeserResult<f64>.success(f64(n.u64_val)),
            ContentKind.U32 => return DeserResult<f64>.success(f64(n.u64_val)),
            ContentKind.U64 => return DeserResult<f64>.success(f64(n.u64_val)),
            ContentKind.I8 => return DeserResult<f64>.success(f64(n.i64_val)),
            ContentKind.I16 => return DeserResult<f64>.success(f64(n.i64_val)),
            ContentKind.I32 => return DeserResult<f64>.success(f64(n.i64_val)),
            ContentKind.I64 => return DeserResult<f64>.success(f64(n.i64_val)),
            _ => return DeserResult<f64>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a floating point number")),
        }
    }

    pub fn deserializeChar(store: *const ContentStore): DeserResult<u32> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Char) {
            return DeserResult<u32>.success(n.char_val);
        }
        if (n.kind == ContentKind.Str) {
            const s = store.getStr(_.id);
            if (s.len == 1 && s[0] < 0x80) {
                return DeserResult<u32>.success(u32(s[0]));
            }
        }
        return DeserResult<u32>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a character"));
    }

    pub fn deserializeStr(store: *const ContentStore): DeserResult<[]const u8> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Str) {
            return DeserResult<[]const u8>.success(store.getStr(_.id));
        }
        return DeserResult<[]const u8>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a string"));
    }

    pub fn deserializeBytes(store: *const ContentStore): DeserResult<[]const u8> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Bytes || n.kind == ContentKind.Str) {
            return DeserResult<[]const u8>.success(store.getBytes(_.id));
        }
        return DeserResult<[]const u8>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a byte array"));
    }

    pub fn deserializeUnit(store: *const ContentStore): DeserResult<bool> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Unit || n.kind == ContentKind.None) {
            return DeserResult<bool>.success(true);
        }
        if (n.kind == ContentKind.Map && n.len == 0) {
            return DeserResult<bool>.success(true);
        }
        return DeserResult<bool>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "unit"));
    }

    pub fn deserializeOption(store: *const ContentStore): DeserResult<usize?> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.None || n.kind == ContentKind.Unit) {
            return DeserResult<usize?>.success(null);
        }
        if (n.kind == ContentKind.Some) {
            return DeserResult<usize?>.success(n.child_id);
        }
        return DeserResult<usize?>.success(_.id);
    }

    pub fn deserializeNewtype(store: *const ContentStore): DeserResult<usize> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Newtype) {
            return DeserResult<usize>.success(n.child_id);
        }
        return DeserResult<usize>.success(_.id);
    }

    pub fn deserializeSeq(store: *const ContentStore): DeserResult<SeqDeserializer> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Seq) {
            return DeserResult<SeqDeserializer>.success(SeqDeserializer.new(_.id, n.len));
        }
        return DeserResult<SeqDeserializer>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a sequence"));
    }

    pub fn deserializeMap(store: *const ContentStore): DeserResult<MapDeserializer> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Map) {
            return DeserResult<MapDeserializer>.success(MapDeserializer.new(_.id, n.len));
        }
        return DeserResult<MapDeserializer>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "a map"));
    }

    pub fn deserializeEnum(store: *const ContentStore): DeserResult<EnumDeserializer> {
        const n = store.get(_.id);
        if (n.kind == ContentKind.Map) {
            if (n.len != 1) {
                return DeserResult<EnumDeserializer>.fail(TypetagError.invalidValue(
                    Unexpected.fromMap(),
                    "map with a single key",
                ));
            }
            const k = store.mapKeyAt(_.id, 0);
            const v = store.mapValAt(_.id, 0);
            if (kv := k) {
                if (vv := v) {
                    return DeserResult<EnumDeserializer>.success(EnumDeserializer.new(kv, vv, true));
                }
            }
        }
        if (n.kind == ContentKind.Str) {
            return DeserResult<EnumDeserializer>.success(EnumDeserializer.new(_.id, 0, false));
        }
        if (n.kind == ContentKind.Enum) {
            return DeserResult<EnumDeserializer>.success(EnumDeserializer.new(_.id, n.child_id, n.has_child));
        }
        return DeserResult<EnumDeserializer>.fail(TypetagError.invalidType(n.unexpected(store, _.id), "string or map"));
    }
}

pub struct SeqDeserializer {
    seq_id: usize = 0;
    cursor: usize = 0;
    total: usize = 0;

    pub static fn new(seq_id: usize, total: usize): SeqDeserializer {
        return SeqDeserializer{ seq_id: seq_id, cursor: 0, total: total };
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.total) {
            return 0;
        }
        return _.total - _.cursor;
    }

    pub fn nextElement(*_, store: *const ContentStore): usize? {
        if (_.cursor >= _.total) {
            return null;
        }
        const item = store.seqGet(_.seq_id, _.cursor);
        _.cursor += 1;
        return item;
    }

    pub fn end(): DeserResult<bool> {
        if (_.cursor == _.total) {
            return DeserResult<bool>.success(true);
        }
        return DeserResult<bool>.fail(TypetagError.invalidLength("fewer elements in sequence"));
    }
}

pub struct MapDeserializer {
    map_id: usize = 0;
    cursor: usize = 0;
    total: usize = 0;
    pending_val: usize? = null;

    pub static fn new(map_id: usize, total: usize): MapDeserializer {
        return MapDeserializer{
            map_id: map_id,
            cursor: 0,
            total: total,
            pending_val: null,
        };
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.total) {
            return 0;
        }
        return _.total - _.cursor;
    }

    pub fn nextKey(*_, store: *const ContentStore): usize? {
        if (_.cursor >= _.total) {
            return null;
        }
        const k = store.mapKeyAt(_.map_id, _.cursor);
        const v = store.mapValAt(_.map_id, _.cursor);
        _.cursor += 1;
        _.pending_val = v;
        return k;
    }

    pub fn nextValue(*_): DeserResult<usize> {
        if (v := _.pending_val) {
            _.pending_val = null;
            return DeserResult<usize>.success(v);
        }
        return DeserResult<usize>.fail(TypetagError.custom("nextValue called before nextKey"));
    }

    pub fn nextEntry(*_, store: *const ContentStore): [usize, usize]? {
        if (_.cursor >= _.total) {
            return null;
        }
        const k = store.mapKeyAt(_.map_id, _.cursor);
        const v = store.mapValAt(_.map_id, _.cursor);
        _.cursor += 1;
        if (kv := k) {
            if (vv := v) {
                return [kv, vv];
            }
        }
        return null;
    }

    pub fn end(): DeserResult<bool> {
        if (_.cursor == _.total && _.pending_val == null) {
            return DeserResult<bool>.success(true);
        }
        return DeserResult<bool>.fail(TypetagError.invalidLength("fewer elements in map"));
    }
}

pub struct VariantDeserializer {
    value_id: usize = 0;
    has_value: bool = false;

    pub static fn new(value_id: usize, has_value: bool): VariantDeserializer {
        return VariantDeserializer{ value_id: value_id, has_value: has_value };
    }

    pub fn unitVariant(store: *const ContentStore): DeserResult<bool> {
        if (!_.has_value) {
            return DeserResult<bool>.success(true);
        }
        return ContentDeserializer.new(_.value_id).deserializeUnit(store);
    }

    pub fn newtypeVariant(): DeserResult<usize> {
        if (_.has_value) {
            return DeserResult<usize>.success(_.value_id);
        }
        return DeserResult<usize>.fail(TypetagError.invalidType(Unexpected.fromUnitVariant(), "newtype variant"));
    }

    pub fn tupleVariant(store: *const ContentStore): DeserResult<SeqDeserializer> {
        if (_.has_value) {
            return ContentDeserializer.new(_.value_id).deserializeSeq(store);
        }
        return DeserResult<SeqDeserializer>.fail(TypetagError.invalidType(Unexpected.fromUnitVariant(), "tuple variant"));
    }

    pub fn structVariant(store: *const ContentStore): DeserResult<MapDeserializer> {
        if (_.has_value) {
            return ContentDeserializer.new(_.value_id).deserializeMap(store);
        }
        return DeserResult<MapDeserializer>.fail(TypetagError.invalidType(Unexpected.fromUnitVariant(), "struct variant"));
    }
}

pub struct EnumDeserializer {
    variant_id: usize = 0;
    value_id: usize = 0;
    has_value: bool = false;

    pub static fn new(variant_id: usize, value_id: usize, has_value: bool): EnumDeserializer {
        return EnumDeserializer{
            variant_id: variant_id,
            value_id: value_id,
            has_value: has_value,
        };
    }

    pub fn variantName(store: *const ContentStore): []const u8 {
        return store.getStr(_.variant_id);
    }

    pub fn variantAccess(): VariantDeserializer {
        return VariantDeserializer.new(_.value_id, _.has_value);
    }
}

// ============================================================================
// Minimal JSON Parser into ContentStore (for end-to-end JSON <-> Content)
// ============================================================================

pub struct JsonParser {
    src: []const u8 = "";
    pos: usize = 0;

    pub static fn new(src: []const u8): JsonParser {
        return JsonParser{ src: src, pos: 0 };
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    pub fn parse(*_, store: *ContentStore): DeserResult<usize> {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return DeserResult<usize>.fail(TypetagError.endOfInput());
        }
        const res = _.parseValue(store);
        if (!res.ok) {
            return res;
        }
        _.skipWs();
        if (_.pos != _.src.len) {
            return DeserResult<usize>.fail(TypetagError.syntaxError("trailing characters after JSON value"));
        }
        return res;
    }

    fn parseValue(*_, store: *ContentStore): DeserResult<usize> {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return DeserResult<usize>.fail(TypetagError.endOfInput());
        }
        const c = _.src[_.pos];
        if (c == '{') {
            return _.parseObject(store);
        }
        if (c == '[') {
            return _.parseArray(store);
        }
        if (c == '"') {
            return _.parseString(store);
        }
        if (c == 't') {
            if (_.consumeLiteral("true")) {
                return DeserResult<usize>.success(store.addBool(true));
            }
            return DeserResult<usize>.fail(TypetagError.syntaxError("expected true"));
        }
        if (c == 'f') {
            if (_.consumeLiteral("false")) {
                return DeserResult<usize>.success(store.addBool(false));
            }
            return DeserResult<usize>.fail(TypetagError.syntaxError("expected false"));
        }
        if (c == 'n') {
            if (_.consumeLiteral("null")) {
                return DeserResult<usize>.success(store.addNone());
            }
            return DeserResult<usize>.fail(TypetagError.syntaxError("expected null"));
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return _.parseNumber(store);
        }
        return DeserResult<usize>.fail(TypetagError.syntaxError("unexpected character in JSON"));
    }

    fn consumeLiteral(*_, lit: []const u8): bool {
        if (_.pos + lit.len > _.src.len) {
            return false;
        }
        if (!bytesEq(_.src[_.pos .. _.pos + lit.len], lit)) {
            return false;
        }
        _.pos += lit.len;
        return true;
    }

    fn parseString(*_, store: *ContentStore): DeserResult<usize> {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return DeserResult<usize>.fail(TypetagError.syntaxError("expected string quote"));
        }
        _.pos += 1;
        let out = CpVec<u8>.new();
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return DeserResult<usize>.success(store.addStr(out.asSlice()));
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return DeserResult<usize>.fail(TypetagError.endOfInput());
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    out.push('"');
                } else if (esc == '\\') {
                    out.push('\\');
                } else if (esc == '/') {
                    out.push('/');
                } else if (esc == 'n') {
                    out.push('\n');
                } else if (esc == 'r') {
                    out.push('\r');
                } else if (esc == 't') {
                    out.push('\t');
                } else if (esc == 'b') {
                    out.push(0x08);
                } else if (esc == 'f') {
                    out.push(0x0C);
                } else {
                    out.push(esc);
                }
            } else {
                out.push(c);
            }
        }
        return DeserResult<usize>.fail(TypetagError.endOfInput());
    }

    fn parseNumber(*_, store: *ContentStore): DeserResult<usize> {
        let neg = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return DeserResult<usize>.fail(TypetagError.syntaxError("invalid number"));
        }
        let int_val: u64 = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            int_val = int_val * 10 + u64(_.src[_.pos] - '0');
            _.pos += 1;
        }
        let is_float = false;
        let fval: f64 = f64(int_val);
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            let scale: f64 = 0.1;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                fval = fval + f64(_.src[_.pos] - '0') * scale;
                scale = scale * 0.1;
                _.pos += 1;
            }
        }
        if (is_float) {
            if (neg) {
                fval = -fval;
            }
            return DeserResult<usize>.success(store.addF64(fval));
        }
        if (neg) {
            return DeserResult<usize>.success(store.addI64(-i64(int_val)));
        }
        return DeserResult<usize>.success(store.addU64(int_val));
    }

    fn parseArray(*_, store: *ContentStore): DeserResult<usize> {
        _.pos += 1; // '['
        _.skipWs();
        let items = CpVec<usize>.new();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return DeserResult<usize>.success(store.addSeq(items.asSlice()));
        }
        while (true) {
            const elem = _.parseValue(store);
            if (!elem.ok) {
                return elem;
            }
            items.push(elem.value);
            _.skipWs();
            if (_.pos >= _.src.len) {
                return DeserResult<usize>.fail(TypetagError.endOfInput());
            }
            if (_.src[_.pos] == ']') {
                _.pos += 1;
                return DeserResult<usize>.success(store.addSeq(items.asSlice()));
            }
            if (_.src[_.pos] != ',') {
                return DeserResult<usize>.fail(TypetagError.syntaxError("expected ',' or ']' in array"));
            }
            _.pos += 1;
        }
        return DeserResult<usize>.fail(TypetagError.endOfInput());
    }

    fn parseObject(*_, store: *ContentStore): DeserResult<usize> {
        _.pos += 1; // '{'
        _.skipWs();
        let keys = CpVec<usize>.new();
        let vals = CpVec<usize>.new();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            return DeserResult<usize>.success(store.addMap(keys.asSlice(), vals.asSlice()));
        }
        while (true) {
            _.skipWs();
            const k = _.parseString(store);
            if (!k.ok) {
                return k;
            }
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                return DeserResult<usize>.fail(TypetagError.syntaxError("expected ':' in object"));
            }
            _.pos += 1;
            const v = _.parseValue(store);
            if (!v.ok) {
                return v;
            }
            keys.push(k.value);
            vals.push(v.value);
            _.skipWs();
            if (_.pos >= _.src.len) {
                return DeserResult<usize>.fail(TypetagError.endOfInput());
            }
            if (_.src[_.pos] == '}') {
                _.pos += 1;
                return DeserResult<usize>.success(store.addMap(keys.asSlice(), vals.asSlice()));
            }
            if (_.src[_.pos] != ',') {
                return DeserResult<usize>.fail(TypetagError.syntaxError("expected ',' or '}' in object"));
            }
            _.pos += 1;
        }
        return DeserResult<usize>.fail(TypetagError.endOfInput());
    }
}

pub fn parseJson(store: *ContentStore, json: []const u8): DeserResult<usize> {
    let parser = JsonParser.new(json);
    return parser.parse(store);
}

pub fn toJsonString(store: *const ContentStore, id: usize): CpVec<u8> {
    let out = CpVec<u8>.new();
    store.toJsonInto(id, *out);
    return out;
}
