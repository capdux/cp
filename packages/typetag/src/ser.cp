// typetag/src/ser.cp — ContentSerializer, compound builders, and InternallyTaggedSerializer.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/ser.rs`).

import { CpVec } from "cap:col";
import { TypetagError, bytesEq } from "./error.cp";
import { Content, ContentKind, ContentStore, DeserResult } from "./content.cp";
import { expectStr } from "./is_serialize_str.cp";

// ============================================================================
// ContentSerializer & Compound Serializers
// ============================================================================

pub struct ContentSerializer {
    pub static fn new(): ContentSerializer {
        return ContentSerializer{};
    }

    pub fn serializeBool(store: *ContentStore, v: bool): DeserResult<usize> {
        return DeserResult<usize>.success(store.addBool(v));
    }

    pub fn serializeI8(store: *ContentStore, v: i8): DeserResult<usize> {
        return DeserResult<usize>.success(store.addI8(v));
    }

    pub fn serializeI16(store: *ContentStore, v: i16): DeserResult<usize> {
        return DeserResult<usize>.success(store.addI16(v));
    }

    pub fn serializeI32(store: *ContentStore, v: i32): DeserResult<usize> {
        return DeserResult<usize>.success(store.addI32(v));
    }

    pub fn serializeI64(store: *ContentStore, v: i64): DeserResult<usize> {
        return DeserResult<usize>.success(store.addI64(v));
    }

    pub fn serializeU8(store: *ContentStore, v: u8): DeserResult<usize> {
        return DeserResult<usize>.success(store.addU8(v));
    }

    pub fn serializeU16(store: *ContentStore, v: u16): DeserResult<usize> {
        return DeserResult<usize>.success(store.addU16(v));
    }

    pub fn serializeU32(store: *ContentStore, v: u32): DeserResult<usize> {
        return DeserResult<usize>.success(store.addU32(v));
    }

    pub fn serializeU64(store: *ContentStore, v: u64): DeserResult<usize> {
        return DeserResult<usize>.success(store.addU64(v));
    }

    pub fn serializeF32(store: *ContentStore, v: f32): DeserResult<usize> {
        return DeserResult<usize>.success(store.addF32(v));
    }

    pub fn serializeF64(store: *ContentStore, v: f64): DeserResult<usize> {
        return DeserResult<usize>.success(store.addF64(v));
    }

    pub fn serializeChar(store: *ContentStore, v: u32): DeserResult<usize> {
        return DeserResult<usize>.success(store.addChar(v));
    }

    pub fn serializeStr(store: *ContentStore, v: []const u8): DeserResult<usize> {
        return DeserResult<usize>.success(store.addStr(v));
    }

    pub fn serializeBytes(store: *ContentStore, v: []const u8): DeserResult<usize> {
        return DeserResult<usize>.success(store.addBytes(v));
    }

    pub fn serializeNone(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addNone());
    }

    pub fn serializeSome(store: *ContentStore, inner_id: usize): DeserResult<usize> {
        return DeserResult<usize>.success(store.addSome(inner_id));
    }

    pub fn serializeUnit(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addUnit());
    }

    pub fn serializeUnitStruct(store: *ContentStore, name: []const u8): DeserResult<usize> {
        * = name;
        return DeserResult<usize>.success(store.addUnit());
    }

    pub fn serializeUnitVariant(store: *ContentStore, name: []const u8, variant_index: u32, variant: []const u8): DeserResult<usize> {
        * = name;
        * = variant_index;
        return DeserResult<usize>.success(store.addEnumUnit(variant));
    }

    pub fn serializeNewtypeStruct(store: *ContentStore, name: []const u8, inner_id: usize): DeserResult<usize> {
        * = name;
        return DeserResult<usize>.success(store.addNewtype(inner_id));
    }

    pub fn serializeNewtypeVariant(store: *ContentStore, name: []const u8, variant_index: u32, variant: []const u8, inner_id: usize): DeserResult<usize> {
        * = name;
        * = variant_index;
        return DeserResult<usize>.success(store.addEnumWithPayload(variant, inner_id));
    }

    pub fn serializeSeq(): ContentSerializeSeq {
        return ContentSerializeSeq.new();
    }

    pub fn serializeTuple(): ContentSerializeTuple {
        return ContentSerializeTuple.new();
    }

    pub fn serializeTupleStruct(name: []const u8): ContentSerializeTupleStruct {
        return ContentSerializeTupleStruct.new(name);
    }

    pub fn serializeTupleVariant(variant: []const u8): ContentSerializeTupleVariant {
        return ContentSerializeTupleVariant.new(variant);
    }

    pub fn serializeMap(): ContentSerializeMap {
        return ContentSerializeMap.new();
    }

    pub fn serializeStruct(name: []const u8): ContentSerializeStruct {
        return ContentSerializeStruct.new(name);
    }

    pub fn serializeStructVariant(variant: []const u8): ContentSerializeStructVariant {
        return ContentSerializeStructVariant.new(variant);
    }
}

pub struct ContentSerializeSeq {
    elements: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(): ContentSerializeSeq {
        return ContentSerializeSeq{ elements: CpVec<usize>.new() };
    }

    pub fn serializeElement(*_, elem_id: usize) {
        _.elements.push(elem_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addSeq(_.elements.asSlice()));
    }
}

pub struct ContentSerializeTuple {
    elements: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(): ContentSerializeTuple {
        return ContentSerializeTuple{ elements: CpVec<usize>.new() };
    }

    pub fn serializeElement(*_, elem_id: usize) {
        _.elements.push(elem_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addSeq(_.elements.asSlice()));
    }
}

pub struct ContentSerializeTupleStruct {
    name: []const u8 = "";
    fields: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(name: []const u8): ContentSerializeTupleStruct {
        return ContentSerializeTupleStruct{
            name: name,
            fields: CpVec<usize>.new(),
        };
    }

    pub fn serializeField(*_, field_id: usize) {
        _.fields.push(field_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addSeq(_.fields.asSlice()));
    }
}

pub struct ContentSerializeTupleVariant {
    variant: []const u8 = "";
    fields: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(variant: []const u8): ContentSerializeTupleVariant {
        return ContentSerializeTupleVariant{
            variant: variant,
            fields: CpVec<usize>.new(),
        };
    }

    pub fn serializeField(*_, field_id: usize) {
        _.fields.push(field_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        const seq_id = store.addSeq(_.fields.asSlice());
        return DeserResult<usize>.success(store.addEnumWithPayload(_.variant, seq_id));
    }
}

pub struct ContentSerializeMap {
    keys: CpVec<usize> = CpVec<usize>.new();
    vals: CpVec<usize> = CpVec<usize>.new();
    pending_key: usize? = null;

    pub static fn new(): ContentSerializeMap {
        return ContentSerializeMap{
            keys: CpVec<usize>.new(),
            vals: CpVec<usize>.new(),
            pending_key: null,
        };
    }

    pub fn serializeKey(*_, key_id: usize) {
        _.pending_key = key_id;
    }

    pub fn serializeValue(*_, val_id: usize): DeserResult<bool> {
        if (k := _.pending_key) {
            _.keys.push(k);
            _.vals.push(val_id);
            _.pending_key = null;
            return DeserResult<bool>.success(true);
        }
        return DeserResult<bool>.fail(TypetagError.custom("serializeValue called before serializeKey"));
    }

    pub fn serializeEntry(*_, key_id: usize, val_id: usize) {
        _.keys.push(key_id);
        _.vals.push(val_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addMap(_.keys.asSlice(), _.vals.asSlice()));
    }
}

pub struct ContentSerializeStruct {
    name: []const u8 = "";
    keys: CpVec<usize> = CpVec<usize>.new();
    vals: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(name: []const u8): ContentSerializeStruct {
        return ContentSerializeStruct{
            name: name,
            keys: CpVec<usize>.new(),
            vals: CpVec<usize>.new(),
        };
    }

    pub fn serializeField(*_, store: *ContentStore, key: []const u8, val_id: usize) {
        const k_id = store.addStr(key);
        _.keys.push(k_id);
        _.vals.push(val_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addMap(_.keys.asSlice(), _.vals.asSlice()));
    }
}

pub struct ContentSerializeStructVariant {
    variant: []const u8 = "";
    keys: CpVec<usize> = CpVec<usize>.new();
    vals: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(variant: []const u8): ContentSerializeStructVariant {
        return ContentSerializeStructVariant{
            variant: variant,
            keys: CpVec<usize>.new(),
            vals: CpVec<usize>.new(),
        };
    }

    pub fn serializeField(*_, store: *ContentStore, key: []const u8, val_id: usize) {
        const k_id = store.addStr(key);
        _.keys.push(k_id);
        _.vals.push(val_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        const map_id = store.addMap(_.keys.asSlice(), _.vals.asSlice());
        return DeserResult<usize>.success(store.addEnumWithPayload(_.variant, map_id));
    }
}

// ============================================================================
// InternallyTaggedSerializer & Compound AsMap Adapters
// ============================================================================

pub struct SerializeSeqAsMapValue {
    map_keys: CpVec<usize> = CpVec<usize>.new();
    map_vals: CpVec<usize> = CpVec<usize>.new();
    variant_key_id: usize = 0;
    elements: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(tag_key_id: usize, tag_val_id: usize, variant_key_id: usize): SerializeSeqAsMapValue {
        let ks = CpVec<usize>.new();
        let vs = CpVec<usize>.new();
        ks.push(tag_key_id);
        vs.push(tag_val_id);
        return SerializeSeqAsMapValue{
            map_keys: ks,
            map_vals: vs,
            variant_key_id: variant_key_id,
            elements: CpVec<usize>.new(),
        };
    }

    pub fn serializeElement(*_, elem_id: usize) {
        _.elements.push(elem_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        const seq_id = store.addSeq(_.elements.asSlice());
        let ks = CpVec<usize>.new();
        let vs = CpVec<usize>.new();
        let i: usize = 0;
        while (i < _.map_keys.len) {
            ks.push(_.map_keys.get(i));
            vs.push(_.map_vals.get(i));
            i += 1;
        }
        ks.push(_.variant_key_id);
        vs.push(seq_id);
        return DeserResult<usize>.success(store.addMap(ks.asSlice(), vs.asSlice()));
    }
}

pub struct SerializeTupleAsMapValue {
    inner: SerializeSeqAsMapValue;

    pub static fn new(tag_key_id: usize, tag_val_id: usize, variant_key_id: usize): SerializeTupleAsMapValue {
        return SerializeTupleAsMapValue{
            inner: SerializeSeqAsMapValue.new(tag_key_id, tag_val_id, variant_key_id),
        };
    }

    pub fn serializeElement(*_, elem_id: usize) {
        _.inner.serializeElement(elem_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return _.inner.end(store);
    }
}

pub struct SerializeTupleStructAsMapValue {
    inner: SerializeSeqAsMapValue;

    pub static fn new(tag_key_id: usize, tag_val_id: usize, variant_key_id: usize): SerializeTupleStructAsMapValue {
        return SerializeTupleStructAsMapValue{
            inner: SerializeSeqAsMapValue.new(tag_key_id, tag_val_id, variant_key_id),
        };
    }

    pub fn serializeField(*_, field_id: usize) {
        _.inner.serializeElement(field_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return _.inner.end(store);
    }
}

pub struct SerializeStructAsMap {
    tag_name: []const u8 = "";
    variant_name: []const u8 = "";
    keys: CpVec<usize> = CpVec<usize>.new();
    vals: CpVec<usize> = CpVec<usize>.new();
    skip_next_value: bool = false;

    pub static fn new(store: *ContentStore, tag_name: []const u8, variant_name: []const u8): SerializeStructAsMap {
        let ks = CpVec<usize>.new();
        let vs = CpVec<usize>.new();
        ks.push(store.addStr(tag_name));
        vs.push(store.addStr(variant_name));
        return SerializeStructAsMap{
            tag_name: tag_name,
            variant_name: variant_name,
            keys: ks,
            vals: vs,
            skip_next_value: false,
        };
    }

    pub fn serializeField(*_, store: *ContentStore, key: []const u8, val_id: usize): DeserResult<bool> {
        if (bytesEq(key, _.tag_name)) {
            const check = expectStr(store, val_id, _.variant_name);
            if (check.ok) {
                // Duplicate tag with matching value: silently deduplicate (matches typetag behavior)
                return DeserResult<bool>.success(true);
            }
            if (check.unexpected.isStr()) {
                return DeserResult<bool>.fail(TypetagError.unexpectedTag(check.unexpected.str_val, _.variant_name));
            }
            return DeserResult<bool>.fail(TypetagError.custom("mismatched value for tag field"));
        }
        _.keys.push(store.addStr(key));
        _.vals.push(val_id);
        return DeserResult<bool>.success(true);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        return DeserResult<usize>.success(store.addMap(_.keys.asSlice(), _.vals.asSlice()));
    }
}

pub struct SerializeStructVariantAsMapValue {
    tag_key_id: usize = 0;
    tag_val_id: usize = 0;
    variant_key_id: usize = 0;
    inner_keys: CpVec<usize> = CpVec<usize>.new();
    inner_vals: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(tag_key_id: usize, tag_val_id: usize, variant_key_id: usize): SerializeStructVariantAsMapValue {
        return SerializeStructVariantAsMapValue{
            tag_key_id: tag_key_id,
            tag_val_id: tag_val_id,
            variant_key_id: variant_key_id,
            inner_keys: CpVec<usize>.new(),
            inner_vals: CpVec<usize>.new(),
        };
    }

    pub fn serializeField(*_, store: *ContentStore, key: []const u8, val_id: usize) {
        _.inner_keys.push(store.addStr(key));
        _.inner_vals.push(val_id);
    }

    pub fn end(store: *ContentStore): DeserResult<usize> {
        const inner_map_id = store.addMap(_.inner_keys.asSlice(), _.inner_vals.asSlice());
        let ks = CpVec<usize>.new();
        let vs = CpVec<usize>.new();
        ks.push(_.tag_key_id);
        vs.push(_.tag_val_id);
        ks.push(_.variant_key_id);
        vs.push(inner_map_id);
        return DeserResult<usize>.success(store.addMap(ks.asSlice(), vs.asSlice()));
    }
}

pub struct InternallyTaggedSerializer {
    tag_name: []const u8 = "";
    variant_name: []const u8 = "";

    pub static fn new(tag_name: []const u8, variant_name: []const u8): InternallyTaggedSerializer {
        return InternallyTaggedSerializer{
            tag_name: tag_name,
            variant_name: variant_name,
        };
    }

    pub fn serializeUnit(store: *ContentStore): DeserResult<usize> {
        let ks = CpVec<usize>.new();
        let vs = CpVec<usize>.new();
        ks.push(store.addStr(_.tag_name));
        vs.push(store.addStr(_.variant_name));
        return DeserResult<usize>.success(store.addMap(ks.asSlice(), vs.asSlice()));
    }

    pub fn serializeContent(store: *ContentStore, payload_id: usize): DeserResult<usize> {
        const n = store.get(payload_id);
        match (n.kind) {
            ContentKind.Unit => return _.serializeUnit(store),
            ContentKind.None => return _.serializeUnit(store),
            ContentKind.Newtype => return _.serializeContent(store, n.child_id),
            ContentKind.Some => return _.serializeContent(store, n.child_id),
            ContentKind.Map => {
                let s = SerializeStructAsMap.new(store, _.tag_name, _.variant_name);
                let i: usize = 0;
                while (i < n.len) {
                    const k_opt = store.mapKeyAt(payload_id, i);
                    const v_opt = store.mapValAt(payload_id, i);
                    if (k_id := k_opt) {
                        if (v_id := v_opt) {
                            const k_node = store.get(k_id);
                            if (k_node.kind == ContentKind.Str) {
                                const res = s.serializeField(store, store.getStr(k_id), v_id);
                                if (!res.ok) {
                                    return DeserResult<usize>.fail(res.err);
                                }
                            } else {
                                s.keys.push(k_id);
                                s.vals.push(v_id);
                            }
                        }
                    }
                    i += 1;
                }
                return s.end(store);
            },
            ContentKind.Enum => {
                const vname = store.getStr(payload_id);
                if (bytesEq(vname, _.tag_name)) {
                    return DeserResult<usize>.fail(TypetagError.custom("enum variant name collides with internal tag field"));
                }
                let ks = CpVec<usize>.new();
                let vs = CpVec<usize>.new();
                ks.push(store.addStr(_.tag_name));
                vs.push(store.addStr(_.variant_name));
                if (n.has_child) {
                    ks.push(store.addStr(vname));
                    vs.push(n.child_id);
                } else {
                    ks.push(store.addStr(vname));
                    vs.push(store.addUnit());
                }
                return DeserResult<usize>.success(store.addMap(ks.asSlice(), vs.asSlice()));
            },
            _ => {
                return DeserResult<usize>.fail(TypetagError.unsupported(
                    "can only serialize internally tagged structs, maps, unit, and enums",
                ));
            },
        }
    }
}
