// typetag/src/internally.cp — Internally tagged `{ "type": "Variant", ...fields }` serialization & deserialization.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/internally.rs`).

import { CpVec } from "cap:col";
import { TypetagError, Unexpected, bytesEq } from "./error.cp";
import {
    ContentKind,
    ContentStore,
    ContentDeserializer,
    DeserResult,
} from "./content.cp";
import {
    Registry,
    ErasedValue,
    DeserializeFn,
    MapLookupVisitor,
    FnApply,
} from "./de.cp";
import { InternallyTaggedSerializer } from "./ser.cp";

pub enum KeyKind {
    Tag,
    Other,
}

pub struct Key {
    kind: KeyKind = KeyKind.Other;
    key_id: usize = 0;

    pub static fn tag(): Key {
        return Key{ kind: KeyKind.Tag, key_id: 0 };
    }

    pub static fn other(key_id: usize): Key {
        return Key{ kind: KeyKind.Other, key_id: key_id };
    }

    pub fn isTag(): bool {
        return _.kind == KeyKind.Tag;
    }
}

pub struct KeyVisitor {
    tag: []const u8 = "";

    pub static fn new(tag: []const u8): KeyVisitor {
        return KeyVisitor{ tag: tag };
    }

    pub fn visitKey(store: *const ContentStore, key_id: usize): Key {
        const n = store.get(key_id);
        if (n.kind == ContentKind.Str && bytesEq(store.getStr(key_id), _.tag)) {
            return Key.tag();
        }
        return Key.other(key_id);
    }
}

// Buffered map view with string keys (mirrors typetag's MapWithStringKeys).
pub struct MapWithStringKeys {
    buffered_keys: CpVec<usize> = CpVec<usize>.new();
    buffered_vals: CpVec<usize> = CpVec<usize>.new();
    cursor: usize = 0;

    pub static fn new(): MapWithStringKeys {
        return MapWithStringKeys{
            buffered_keys: CpVec<usize>.new(),
            buffered_vals: CpVec<usize>.new(),
            cursor: 0,
        };
    }

    pub fn pushEntry(*_, key_id: usize, val_id: usize) {
        _.buffered_keys.push(key_id);
        _.buffered_vals.push(val_id);
    }

    pub fn len(): usize {
        return _.buffered_keys.len;
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.buffered_keys.len) {
            return 0;
        }
        return _.buffered_keys.len - _.cursor;
    }

    pub fn nextEntry(*_): [usize, usize]? {
        if (_.cursor >= _.buffered_keys.len) {
            return null;
        }
        const k = _.buffered_keys.get(_.cursor);
        const v = _.buffered_vals.get(_.cursor);
        _.cursor += 1;
        return [k, v];
    }

    pub fn intoContentMap(store: *ContentStore): usize {
        return store.addMap(_.buffered_keys.asSlice(), _.buffered_vals.asSlice());
    }

    pub fn intoEnumEntry(store: *ContentStore): DeserResult<MapEntryAsEnum> {
        if (_.buffered_keys.len == 0) {
            return DeserResult<MapEntryAsEnum>.fail(TypetagError.invalidLength("expected at least 1 map entry for enum"));
        }
        const k = _.buffered_keys.get(0);
        const v = _.buffered_vals.get(0);
        return DeserResult<MapEntryAsEnum>.success(MapEntryAsEnum.new(k, v));
    }
}

pub struct MapEntryAsEnum {
    variant_key_id: usize = 0;
    payload_val_id: usize = 0;

    pub static fn new(variant_key_id: usize, payload_val_id: usize): MapEntryAsEnum {
        return MapEntryAsEnum{
            variant_key_id: variant_key_id,
            payload_val_id: payload_val_id,
        };
    }

    pub fn variantName(store: *const ContentStore): []const u8 {
        return store.getStr(_.variant_key_id);
    }

    pub fn payloadId(): usize {
        return _.payload_val_id;
    }

    pub fn toEnumContent(store: *ContentStore): usize {
        const vname = store.getStr(_.variant_key_id);
        const pnode = store.get(_.payload_val_id);
        if (pnode.kind == ContentKind.Unit || pnode.kind == ContentKind.None) {
            return store.addEnumUnit(vname);
        }
        return store.addEnumWithPayload(vname, _.payload_val_id);
    }
}

pub struct StringKeyDeserializer {
    key_id: usize = 0;

    pub static fn new(key_id: usize): StringKeyDeserializer {
        return StringKeyDeserializer{ key_id: key_id };
    }

    pub fn deserializeStr(store: *const ContentStore): DeserResult<[]const u8> {
        return ContentDeserializer.new(_.key_id).deserializeStr(store);
    }
}

pub struct MapValueAsDeserializer {
    val_id: usize = 0;

    pub static fn new(val_id: usize): MapValueAsDeserializer {
        return MapValueAsDeserializer{ val_id: val_id };
    }

    pub fn asContentDeserializer(): ContentDeserializer {
        return ContentDeserializer.new(_.val_id);
    }
}

pub struct DefaultKey {
    default_variant: []const u8 = "";

    pub static fn new(default_variant: []const u8): DefaultKey {
        return DefaultKey{ default_variant: default_variant };
    }

    pub fn hasDefault(): bool {
        return _.default_variant.len > 0;
    }

    pub fn resolve(registry: Registry, expected: []const u8): DeserResult<DeserializeFn> {
        const lookup = MapLookupVisitor.new(expected);
        return lookup.visitStr(registry, _.default_variant);
    }
}

pub fn serialize(
    store: *ContentStore,
    tag: []const u8,
    variant: []const u8,
    payload_id: usize,
): DeserResult<usize> {
    const ser = InternallyTaggedSerializer.new(tag, variant);
    return ser.serializeContent(store, payload_id);
}

pub fn deserialize(
    store: *ContentStore,
    input_id: usize,
    trait_object: []const u8,
    tag: []const u8,
    default_variant: ([]const u8)?,
    registry: Registry,
): DeserResult<ErasedValue> {
    const visitor = InternallyTaggedVisitor.new(trait_object, tag, default_variant);
    return visitor.visit(store, input_id, registry);
}

pub struct InternallyTaggedVisitor {
    trait_object: []const u8 = "";
    tag: []const u8 = "";
    default_variant: ([]const u8)? = null;

    pub static fn new(
        trait_object: []const u8,
        tag: []const u8,
        default_variant: ([]const u8)?,
    ): InternallyTaggedVisitor {
        return InternallyTaggedVisitor{
            trait_object: trait_object,
            tag: tag,
            default_variant: default_variant,
        };
    }

    pub fn visit(store: *ContentStore, input_id: usize, registry: Registry): DeserResult<ErasedValue> {
        const node = store.get(input_id);
        if (node.kind != ContentKind.Map) {
            return DeserResult<ErasedValue>.fail(TypetagError.invalidType(
                node.unexpected(store, input_id),
                _.trait_object,
            ));
        }

        let map_res = ContentDeserializer.new(input_id).deserializeMap(store);
        if (!map_res.ok) {
            return DeserResult<ErasedValue>.fail(map_res.err);
        }
        let map = map_res.value;
        const key_visitor = KeyVisitor.new(_.tag);
        const lookup = MapLookupVisitor.new(_.trait_object);
        let remaining_map = MapWithStringKeys.new();
        let found_fn: DeserializeFn? = null;

        while (true) {
            const key_opt = map.nextKey(store);
            if (k_id := key_opt) {
                const val_res = map.nextValue();
                if (!val_res.ok) {
                    return DeserResult<ErasedValue>.fail(val_res.err);
                }
                const v_id = val_res.value;
                const key = key_visitor.visitKey(store, k_id);
                if (key.isTag()) {
                    if (found_fn != null) {
                        return DeserResult<ErasedValue>.fail(TypetagError.duplicateField(_.tag));
                    }
                    const fn_res = lookup.deserialize(registry, store, v_id);
                    if (!fn_res.ok) {
                        return DeserResult<ErasedValue>.fail(fn_res.err);
                    }
                    found_fn = fn_res.value;
                } else {
                    remaining_map.pushEntry(k_id, v_id);
                }
            } else {
                break;
            }
        }

        if (deser_fn := found_fn) {
            const payload_id = remaining_map.intoContentMap(store);
            const applier = FnApply.new(deser_fn);
            return applier.apply(store, payload_id);
        }

        if (def_var := _.default_variant) {
            const dk = DefaultKey.new(def_var);
            const def_fn_res = dk.resolve(registry, _.trait_object);
            if (!def_fn_res.ok) {
                return DeserResult<ErasedValue>.fail(def_fn_res.err);
            }
            const payload_id = remaining_map.intoContentMap(store);
            const applier = FnApply.new(def_fn_res.value);
            return applier.apply(store, payload_id);
        }

        return DeserResult<ErasedValue>.fail(TypetagError.missingField(_.tag));
    }
}
