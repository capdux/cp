// typetag/src/externally.cp — Externally tagged `{ "Variant": <payload> }` serialization & deserialization.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/externally.rs`).

import { Vec } from "cap:collections";
import { TypetagError, Unexpected } from "./error.cp";
import {
    ContentKind,
    ContentStore,
    ContentDeserializer,
    DeserResult,
} from "./content.cp";
import {
    Registry,
    ErasedValue,
    MapLookupVisitor,
    FnApply,
} from "./de.cp";

pub fn serialize(store: *ContentStore, variant: []const u8, payload_id: usize): DeserResult<usize> {
    let ks = Vec<usize>.new();
    let vs = Vec<usize>.new();
    ks.push(store.addStr(variant));
    vs.push(payload_id);
    return DeserResult<usize>.success(store.addMap(ks.asSlice(), vs.asSlice()));
}

pub fn deserialize(
    store: *ContentStore,
    input_id: usize,
    trait_object: []const u8,
    registry: Registry,
): DeserResult<ErasedValue> {
    const visitor = ExternallyTaggedVisitor.new(trait_object);
    return visitor.visit(store, input_id, registry);
}

pub struct ExternallyTaggedVisitor {
    trait_object: []const u8 = "";

    pub static fn new(trait_object: []const u8): ExternallyTaggedVisitor {
        return ExternallyTaggedVisitor{ trait_object: trait_object };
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
        const first_key = map.nextKey(store);
        if (k_id := first_key) {
            const lookup = MapLookupVisitor.new(_.trait_object);
            const fn_res = lookup.deserialize(registry, store, k_id);
            if (!fn_res.ok) {
                return DeserResult<ErasedValue>.fail(fn_res.err);
            }
            const val_res = map.nextValue();
            if (!val_res.ok) {
                return DeserResult<ErasedValue>.fail(val_res.err);
            }
            const applier = FnApply.new(fn_res.value);
            return applier.apply(store, val_res.value);
        }
        return DeserResult<ErasedValue>.fail(TypetagError.custom("expected externally tagged trait object"));
    }
}
