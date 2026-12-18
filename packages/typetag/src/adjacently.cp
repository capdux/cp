// typetag/src/adjacently.cp — Adjacently tagged `{ "t": "Variant", "c": <payload> }` serialization & deserialization.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/adjacently.rs`).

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

pub enum TagOrContentField {
    Tag,
    Content,
}

pub enum TagContentOtherField {
    Tag,
    Content,
    Other,
}

pub struct TagContentOtherFieldVisitor {
    tag_field: []const u8 = "";
    content_field: []const u8 = "";

    pub static fn new(tag_field: []const u8, content_field: []const u8): TagContentOtherFieldVisitor {
        return TagContentOtherFieldVisitor{
            tag_field: tag_field,
            content_field: content_field,
        };
    }

    pub fn visitStr(s: []const u8): TagContentOtherField {
        if (bytesEq(s, _.tag_field)) {
            return TagContentOtherField.Tag;
        }
        if (bytesEq(s, _.content_field)) {
            return TagContentOtherField.Content;
        }
        return TagContentOtherField.Other;
    }

    pub fn visitU64(idx: u64): TagContentOtherField {
        if (idx == 0) {
            return TagContentOtherField.Tag;
        }
        if (idx == 1) {
            return TagContentOtherField.Content;
        }
        return TagContentOtherField.Other;
    }

    pub fn classify(store: *const ContentStore, key_id: usize): TagContentOtherField {
        const n = store.get(key_id);
        if (n.kind == ContentKind.Str) {
            return _.visitStr(store.getStr(key_id));
        }
        if (n.isUnsigned()) {
            return _.visitU64(n.u64_val);
        }
        return TagContentOtherField.Other;
    }
}

pub fn serialize(
    store: *ContentStore,
    tag_field: []const u8,
    variant: []const u8,
    content_field: []const u8,
    payload_id: usize,
): DeserResult<usize> {
    let ks = CpVec<usize>.new();
    let vs = CpVec<usize>.new();
    ks.push(store.addStr(tag_field));
    vs.push(store.addStr(variant));
    ks.push(store.addStr(content_field));
    vs.push(payload_id);
    return DeserResult<usize>.success(store.addMap(ks.asSlice(), vs.asSlice()));
}

pub fn deserialize(
    store: *ContentStore,
    input_id: usize,
    trait_object: []const u8,
    tag_field: []const u8,
    content_field: []const u8,
    registry: Registry,
    deny_unknown_fields: bool,
): DeserResult<ErasedValue> {
    const visitor = AdjacentlyTaggedVisitor.new(trait_object, tag_field, content_field, deny_unknown_fields);
    return visitor.visit(store, input_id, registry);
}

pub struct AdjacentlyTaggedVisitor {
    trait_object: []const u8 = "";
    tag_field: []const u8 = "";
    content_field: []const u8 = "";
    deny_unknown_fields: bool = false;

    pub static fn new(
        trait_object: []const u8,
        tag_field: []const u8,
        content_field: []const u8,
        deny_unknown_fields: bool,
    ): AdjacentlyTaggedVisitor {
        return AdjacentlyTaggedVisitor{
            trait_object: trait_object,
            tag_field: tag_field,
            content_field: content_field,
            deny_unknown_fields: deny_unknown_fields,
        };
    }

    pub fn visit(store: *ContentStore, input_id: usize, registry: Registry): DeserResult<ErasedValue> {
        const node = store.get(input_id);
        if (node.kind == ContentKind.Seq) {
            return _.visitSeq(store, input_id, registry);
        }
        if (node.kind == ContentKind.Map) {
            return _.visitMap(store, input_id, registry);
        }
        return DeserResult<ErasedValue>.fail(TypetagError.invalidType(
            node.unexpected(store, input_id),
            _.trait_object,
        ));
    }

    fn visitSeq(store: *ContentStore, input_id: usize, registry: Registry): DeserResult<ErasedValue> {
        let seq_res = ContentDeserializer.new(input_id).deserializeSeq(store);
        if (!seq_res.ok) {
            return DeserResult<ErasedValue>.fail(seq_res.err);
        }
        let seq = seq_res.value;
        const tag_opt = seq.nextElement(store);
        if (tag_id := tag_opt) {
            const lookup = MapLookupVisitor.new(_.trait_object);
            const fn_res = lookup.deserialize(registry, store, tag_id);
            if (!fn_res.ok) {
                return DeserResult<ErasedValue>.fail(fn_res.err);
            }
            const content_opt = seq.nextElement(store);
            if (content_id := content_opt) {
                const applier = FnApply.new(fn_res.value);
                return applier.apply(store, content_id);
            }
            return DeserResult<ErasedValue>.fail(TypetagError.invalidLength("2 elements (tag and content)"));
        }
        return DeserResult<ErasedValue>.fail(TypetagError.invalidLength("2 elements (tag and content)"));
    }

    fn visitMap(store: *ContentStore, input_id: usize, registry: Registry): DeserResult<ErasedValue> {
        let map_res = ContentDeserializer.new(input_id).deserializeMap(store);
        if (!map_res.ok) {
            return DeserResult<ErasedValue>.fail(map_res.err);
        }
        let map = map_res.value;
        const field_visitor = TagContentOtherFieldVisitor.new(_.tag_field, _.content_field);
        const lookup = MapLookupVisitor.new(_.trait_object);

        let found_fn: DeserializeFn? = null;
        let found_content: usize? = null;

        while (true) {
            const key_opt = map.nextKey(store);
            if (k_id := key_opt) {
                const val_res = map.nextValue();
                if (!val_res.ok) {
                    return DeserResult<ErasedValue>.fail(val_res.err);
                }
                const v_id = val_res.value;
                const cls = field_visitor.classify(store, k_id);
                match (cls) {
                    TagContentOtherField.Tag => {
                        if (found_fn != null) {
                            return DeserResult<ErasedValue>.fail(TypetagError.duplicateField(_.tag_field));
                        }
                        const fn_res = lookup.deserialize(registry, store, v_id);
                        if (!fn_res.ok) {
                            return DeserResult<ErasedValue>.fail(fn_res.err);
                        }
                        found_fn = fn_res.value;
                    },
                    TagContentOtherField.Content => {
                        if (found_content != null) {
                            return DeserResult<ErasedValue>.fail(TypetagError.duplicateField(_.content_field));
                        }
                        found_content = v_id;
                    },
                    TagContentOtherField.Other => {
                        if (_.deny_unknown_fields) {
                            const k_str = store.getStr(k_id);
                            return DeserResult<ErasedValue>.fail(TypetagError.unknownVariant(k_str, _.tag_field));
                        }
                    },
                }
            } else {
                break;
            }
        }

        if (deser_fn := found_fn) {
            let content_id: usize = 0;
            if (cid := found_content) {
                content_id = cid;
            } else {
                content_id = store.addUnit();
            }
            const applier = FnApply.new(deser_fn);
            return applier.apply(store, content_id);
        }
        return DeserResult<ErasedValue>.fail(TypetagError.missingField(_.tag_field));
    }
}
