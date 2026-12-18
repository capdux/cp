// typetag/src/is_serialize_str.cp — StrExpectSerializer to check if a value serializes to a specific string.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/is_serialize_str.rs`).

import { Unexpected, UnexpectedKind, bytesEq } from "./error.cp";
import { Content, ContentKind, ContentStore } from "./content.cp";

pub enum StrExpectState {
    Init,
    Matched,
    MismatchStr,
    NonStr,
}

pub struct StrExpectResult {
    ok: bool = false;
    unexpected: Unexpected = Unexpected{};

    pub static fn matched(): StrExpectResult {
        return StrExpectResult{ ok: true };
    }

    pub static fn errStr(actual: []const u8): StrExpectResult {
        return StrExpectResult{
            ok: false,
            unexpected: Unexpected.fromStr(actual),
        };
    }

    pub static fn errNonStr(): StrExpectResult {
        return StrExpectResult{
            ok: false,
            unexpected: Unexpected.fromNonStr(),
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

pub struct StrExpectSerializer {
    expected_str: []const u8 = "";
    state: StrExpectState = StrExpectState.Init;
    actual_str: []const u8 = "";

    pub static fn new(expected_str: []const u8): StrExpectSerializer {
        return StrExpectSerializer{
            expected_str: expected_str,
            state: StrExpectState.Init,
            actual_str: "",
        };
    }

    pub fn serializeBool(*_, v: bool): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeI8(*_, v: i8): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeI16(*_, v: i16): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeI32(*_, v: i32): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeI64(*_, v: i64): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeU8(*_, v: u8): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeU16(*_, v: u16): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeU32(*_, v: u32): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeU64(*_, v: u64): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeF32(*_, v: f32): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeF64(*_, v: f64): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeChar(*_, v: u32): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeStr(*_, v: []const u8): StrExpectResult {
        if (bytesEq(v, _.expected_str)) {
            _.state = StrExpectState.Matched;
            _.actual_str = v;
            return StrExpectResult.matched();
        }
        _.state = StrExpectState.MismatchStr;
        _.actual_str = v;
        return StrExpectResult.errStr(v);
    }

    pub fn serializeBytes(*_, v: []const u8): StrExpectResult {
        * = v;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeNone(*_): StrExpectResult {
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeSome(*_, store: *const ContentStore, id: usize): StrExpectResult {
        return _.serializeContent(store, id);
    }

    pub fn serializeUnit(*_): StrExpectResult {
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeUnitStruct(*_, name: []const u8): StrExpectResult {
        * = name;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeUnitVariant(*_, name: []const u8, variant_index: u32, variant: []const u8): StrExpectResult {
        * = name;
        * = variant_index;
        * = variant;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeNewtypeStruct(*_, name: []const u8, store: *const ContentStore, inner_id: usize): StrExpectResult {
        * = name;
        return _.serializeContent(store, inner_id);
    }

    pub fn serializeNewtypeVariant(*_, name: []const u8, variant_index: u32, variant: []const u8): StrExpectResult {
        * = name;
        * = variant_index;
        * = variant;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeSeq(*_, len: usize?): StrExpectResult {
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeTuple(*_, len: usize): StrExpectResult {
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeTupleStruct(*_, name: []const u8, len: usize): StrExpectResult {
        * = name;
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeTupleVariant(*_, name: []const u8, variant_index: u32, variant: []const u8, len: usize): StrExpectResult {
        * = name;
        * = variant_index;
        * = variant;
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeMap(*_, len: usize?): StrExpectResult {
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeStruct(*_, name: []const u8, len: usize): StrExpectResult {
        * = name;
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeStructVariant(*_, name: []const u8, variant_index: u32, variant: []const u8, len: usize): StrExpectResult {
        * = name;
        * = variant_index;
        * = variant;
        * = len;
        _.state = StrExpectState.NonStr;
        return StrExpectResult.errNonStr();
    }

    pub fn serializeContent(*_, store: *const ContentStore, id: usize): StrExpectResult {
        const node = store.get(id);
        match (node.kind) {
            ContentKind.Str => return _.serializeStr(store.getStr(id)),
            ContentKind.Newtype => return _.serializeContent(store, node.child_id),
            ContentKind.Some => return _.serializeContent(store, node.child_id),
            ContentKind.Bool => return _.serializeBool(node.bool_val),
            ContentKind.U8 => return _.serializeU8(u8(node.u64_val)),
            ContentKind.U16 => return _.serializeU16(u16(node.u64_val)),
            ContentKind.U32 => return _.serializeU32(u32(node.u64_val)),
            ContentKind.U64 => return _.serializeU64(node.u64_val),
            ContentKind.I8 => return _.serializeI8(i8(node.i64_val)),
            ContentKind.I16 => return _.serializeI16(i16(node.i64_val)),
            ContentKind.I32 => return _.serializeI32(i32(node.i64_val)),
            ContentKind.I64 => return _.serializeI64(node.i64_val),
            ContentKind.F32 => return _.serializeF32(f32(node.f64_val)),
            ContentKind.F64 => return _.serializeF64(node.f64_val),
            ContentKind.Char => return _.serializeChar(node.char_val),
            ContentKind.Bytes => return _.serializeBytes(store.getBytes(id)),
            ContentKind.None => return _.serializeNone(),
            ContentKind.Unit => return _.serializeUnit(),
            ContentKind.Seq => return _.serializeSeq(node.len),
            ContentKind.Map => return _.serializeMap(node.len),
            ContentKind.Enum => return _.serializeUnitVariant("", 0, store.getStr(id)),
        }
    }

    pub fn finish(): StrExpectResult {
        match (_.state) {
            StrExpectState.Matched => return StrExpectResult.matched(),
            StrExpectState.MismatchStr => return StrExpectResult.errStr(_.actual_str),
            StrExpectState.Init => return StrExpectResult.errNonStr(),
            StrExpectState.NonStr => return StrExpectResult.errNonStr(),
        }
    }
}

pub fn expectStr(store: *const ContentStore, id: usize, expected_str: []const u8): StrExpectResult {
    let ser = StrExpectSerializer.new(expected_str);
    return ser.serializeContent(store, id);
}
