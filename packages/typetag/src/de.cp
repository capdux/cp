// typetag/src/de.cp — Polymorphic type registry, MapLookupVisitor, and FnApply.
// Ported 1:1 from crates.io/typetag@0.2.23 (`src/private.rs`, `src/de.rs`).

import { CpVec } from "cap:col";
import { TypetagError, bytesEq, bytesCmp } from "./error.cp";
import { ContentStore, ContentDeserializer, DeserResult } from "./content.cp";

// Polymorphic erased object handle produced by registered deserializers.
pub struct ErasedValue {
    type_id: u32 = 0;
    tag_name: []const u8 = "";
    content_id: usize = 0;
    summary: []const u8 = "";

    pub static fn new(type_id: u32, tag_name: []const u8, content_id: usize, summary: []const u8): ErasedValue {
        return ErasedValue{
            type_id: type_id,
            tag_name: tag_name,
            content_id: content_id,
            summary: summary,
        };
    }
}

pub type DeserializeFn = fn(store: *ContentStore, content_id: usize): DeserResult<ErasedValue>;

pub struct RegistryEntry {
    name: []const u8 = "";
    deser_fn: DeserializeFn? = null;
    is_duplicate: bool = false;
}

pub struct Registry {
    trait_name: []const u8 = "";
    entries: CpVec<RegistryEntry> = CpVec<RegistryEntry>.new();
    names: CpVec<[]const u8> = CpVec<[]const u8>.new();

    pub static fn new(trait_name: []const u8): Registry {
        return Registry{
            trait_name: trait_name,
            entries: CpVec<RegistryEntry>.new(),
            names: CpVec<[]const u8>.new(),
        };
    }

    pub fn register(*_, tag_name: []const u8, deser_fn: DeserializeFn) {
        let i: usize = 0;
        while (i < _.entries.len) {
            const entry = _.entries.get(i).?;
            if (bytesEq(entry.name, tag_name)) {
                // Mirror typetag's BTreeMap<&'static str, Option<DeserializeFn>> behavior:
                // inserting a duplicate tag sets the slot to None (ambiguous/non-unique).
                _.entries.set(i, RegistryEntry{
                    name: entry.name,
                    deser_fn: null,
                    is_duplicate: true,
                });
                return;
            }
            i += 1;
        }
        _.entries.push(RegistryEntry{
            name: tag_name,
            deser_fn: deser_fn,
            is_duplicate: false,
        });
        _.names.push(tag_name);
        _.sortNames();
    }

    fn sortNames(*_) {
        let n = _.names.len;
        if (n < 2) {
            return;
        }
        let i: usize = 1;
        while (i < n) {
            const key = _.names.get(i).?;
            let j = i;
            while (j > 0 && bytesCmp(_.names.get(j - 1).?, key) > 0) {
                _.names.set(j, _.names.get(j - 1).?);
                j -= 1;
            }
            _.names.set(j, key);
            i += 1;
        }
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    pub fn contains(tag_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (bytesEq(_.entries.get(i).?.name, tag_name)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn isDuplicate(tag_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.len) {
            const e = _.entries.get(i).?;
            if (bytesEq(e.name, tag_name)) {
                return e.is_duplicate;
            }
            i += 1;
        }
        return false;
    }

    pub fn getFn(tag_name: []const u8): DeserResult<DeserializeFn> {
        let i: usize = 0;
        while (i < _.entries.len) {
            const e = _.entries.get(i).?;
            if (bytesEq(e.name, tag_name)) {
                if (e.is_duplicate) {
                    return DeserResult<DeserializeFn>.fail(TypetagError.duplicateTag(tag_name, _.trait_name));
                }
                if (f := e.deser_fn) {
                    return DeserResult<DeserializeFn>.success(f);
                }
                return DeserResult<DeserializeFn>.fail(TypetagError.duplicateTag(tag_name, _.trait_name));
            }
            i += 1;
        }
        return DeserResult<DeserializeFn>.fail(TypetagError.unknownVariant(tag_name, _.trait_name));
    }

    pub fn registeredNames(): []const []const u8 {
        return _.names.asSlice();
    }
}

pub struct MapLookupVisitor {
    expected: []const u8 = "";

    pub static fn new(expected: []const u8): MapLookupVisitor {
        return MapLookupVisitor{ expected: expected };
    }

    pub fn visitStr(registry: Registry, key: []const u8): DeserResult<DeserializeFn> {
        const res = registry.getFn(key);
        if (res.ok) {
            return res;
        }
        if (res.err.isDuplicateTag()) {
            return DeserResult<DeserializeFn>.fail(TypetagError.duplicateTag(key, _.expected));
        }
        return DeserResult<DeserializeFn>.fail(TypetagError.unknownVariant(key, _.expected));
    }

    pub fn deserialize(registry: Registry, store: *const ContentStore, key_id: usize): DeserResult<DeserializeFn> {
        const str_res = ContentDeserializer.new(key_id).deserializeStr(store);
        if (!str_res.ok) {
            return DeserResult<DeserializeFn>.fail(str_res.err);
        }
        return _.visitStr(registry, str_res.value);
    }
}

pub struct FnApply {
    deserialize_fn: DeserializeFn;

    pub static fn new(deserialize_fn: DeserializeFn): FnApply {
        return FnApply{ deserialize_fn: deserialize_fn };
    }

    pub fn apply(store: *ContentStore, content_id: usize): DeserResult<ErasedValue> {
        return _.deserialize_fn(store, content_id);
    }
}
