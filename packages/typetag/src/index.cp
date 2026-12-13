// Source: crates.io/typetag@0.2.23 (https://github.com/dtolnay/typetag, MIT OR Apache-2.0) | Upstream LOC: 4039 -> CP LOC: 3630 (89.9%)
//
// Polymorphic trait-object tagged serialization and deserialization in pure CP.
// Ported 1:1 from `typetag@0.2.23` (`src/lib.rs`, `src/private.rs`, `src/de.rs`, `src/ser.rs`,
// `src/content.rs`, `src/externally.rs`, `src/internally.rs`, `src/adjacently.rs`, `src/is_serialize_str.rs`).

import { Vec } from "cap:collections";

export {
    ErrorKind,
    UnexpectedKind,
    Unexpected,
    TypetagError,
    bytesEq,
    bytesCmp,
    appendBytes,
    appendU64,
    appendI64,
    appendF64,
    appendJsonEscapedStr,
} from "./error.cp";

export {
    ContentKind,
    Content,
    ContentStore,
    DeserResult,
    ContentDeserializer,
    SeqDeserializer,
    MapDeserializer,
    VariantDeserializer,
    EnumDeserializer,
    JsonParser,
    parseJson,
    toJsonString,
} from "./content.cp";

export {
    ErasedValue,
    DeserializeFn,
    RegistryEntry,
    Registry,
    MapLookupVisitor,
    FnApply,
} from "./de.cp";

export {
    StrExpectState,
    StrExpectResult,
    StrExpectSerializer,
    expectStr,
} from "./is_serialize_str.cp";

export {
    ContentSerializer,
    ContentSerializeSeq,
    ContentSerializeTuple,
    ContentSerializeTupleStruct,
    ContentSerializeTupleVariant,
    ContentSerializeMap,
    ContentSerializeStruct,
    ContentSerializeStructVariant,
    SerializeSeqAsMapValue,
    SerializeTupleAsMapValue,
    SerializeTupleStructAsMapValue,
    SerializeStructAsMap,
    SerializeStructVariantAsMapValue,
    InternallyTaggedSerializer,
} from "./ser.cp";

export {
    ExternallyTaggedVisitor,
    serialize as serializeExternally,
    deserialize as deserializeExternally,
} from "./externally.cp";

export {
    KeyKind,
    Key,
    KeyVisitor,
    MapWithStringKeys,
    MapEntryAsEnum,
    StringKeyDeserializer,
    MapValueAsDeserializer,
    DefaultKey,
    InternallyTaggedVisitor,
    serialize as serializeInternally,
    deserialize as deserializeInternally,
} from "./internally.cp";

export {
    TagOrContentField,
    TagContentOtherField,
    TagContentOtherFieldVisitor,
    AdjacentlyTaggedVisitor,
    serialize as serializeAdjacently,
    deserialize as deserializeAdjacently,
} from "./adjacently.cp";

pub enum TagFormatKind {
    ExternallyTagged,
    InternallyTagged,
    AdjacentlyTagged,
}

pub struct TagConfig {
    format: TagFormatKind = TagFormatKind.ExternallyTagged;
    trait_object: []const u8 = "";
    tag_field: []const u8 = "type";
    content_field: []const u8 = "content";
    default_variant: ([]const u8)? = null;
    deny_unknown_fields: bool = false;

    pub static fn externallyTagged(trait_object: []const u8): TagConfig {
        return TagConfig{
            format: TagFormatKind.ExternallyTagged,
            trait_object: trait_object,
        };
    }

    pub static fn internallyTagged(trait_object: []const u8, tag_field: []const u8): TagConfig {
        return TagConfig{
            format: TagFormatKind.InternallyTagged,
            trait_object: trait_object,
            tag_field: tag_field,
        };
    }

    pub static fn internallyTaggedWithDefault(
        trait_object: []const u8,
        tag_field: []const u8,
        default_variant: []const u8,
    ): TagConfig {
        return TagConfig{
            format: TagFormatKind.InternallyTagged,
            trait_object: trait_object,
            tag_field: tag_field,
            default_variant: default_variant,
        };
    }

    pub static fn adjacentlyTagged(
        trait_object: []const u8,
        tag_field: []const u8,
        content_field: []const u8,
    ): TagConfig {
        return TagConfig{
            format: TagFormatKind.AdjacentlyTagged,
            trait_object: trait_object,
            tag_field: tag_field,
            content_field: content_field,
        };
    }

    pub fn withDenyUnknownFields(deny: bool): TagConfig {
        return TagConfig{
            format: _.format,
            trait_object: _.trait_object,
            tag_field: _.tag_field,
            content_field: _.content_field,
            default_variant: _.default_variant,
            deny_unknown_fields: deny,
        };
    }
}

pub fn serializeTagged(
    store: *ContentStore,
    config: TagConfig,
    variant: []const u8,
    payload_id: usize,
): DeserResult<usize> {
    match (config.format) {
        TagFormatKind.ExternallyTagged => return serializeExternally(store, variant, payload_id),
        TagFormatKind.InternallyTagged => return serializeInternally(store, config.tag_field, variant, payload_id),
        TagFormatKind.AdjacentlyTagged => return serializeAdjacently(
            store,
            config.tag_field,
            variant,
            config.content_field,
            payload_id,
        ),
    }
}

pub fn deserializeTagged(
    store: *ContentStore,
    config: TagConfig,
    input_id: usize,
    registry: Registry,
): DeserResult<ErasedValue> {
    match (config.format) {
        TagFormatKind.ExternallyTagged => return deserializeExternally(
            store,
            input_id,
            config.trait_object,
            registry,
        ),
        TagFormatKind.InternallyTagged => return deserializeInternally(
            store,
            input_id,
            config.trait_object,
            config.tag_field,
            config.default_variant,
            registry,
        ),
        TagFormatKind.AdjacentlyTagged => return deserializeAdjacently(
            store,
            input_id,
            config.trait_object,
            config.tag_field,
            config.content_field,
            registry,
            config.deny_unknown_fields,
        ),
    }
}

pub type ByteBuf = Vec<u8>;

pub fn serializeTaggedToJson(
    store: *ContentStore,
    config: TagConfig,
    variant: []const u8,
    payload_id: usize,
): DeserResult<ByteBuf> {
    const res = serializeTagged(store, config, variant, payload_id);
    if (!res.ok) {
        return DeserResult<ByteBuf>.fail(res.err);
    }
    return DeserResult<ByteBuf>.success(toJsonString(store, res.value));
}

pub fn deserializeTaggedFromJson(
    store: *ContentStore,
    config: TagConfig,
    json: []const u8,
    registry: Registry,
): DeserResult<ErasedValue> {
    const parsed = parseJson(store, json);
    if (!parsed.ok) {
        return DeserResult<ErasedValue>.fail(parsed.err);
    }
    return deserializeTagged(store, config, parsed.value, registry);
}
