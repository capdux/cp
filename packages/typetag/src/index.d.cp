// Type definitions for CP

import { Vec } from "cap:collections";
export enum TagFormatKind {
    ExternallyTagged,
    InternallyTagged,
    AdjacentlyTagged
}

export class TagConfig {
    format: TagFormatKind,
    trait_object: &[]u8,
    tag_field: &[]u8,
    content_field: &[]u8,
    default_variant: (&[]u8)?,
    deny_unknown_fields: bool,
    fn externallyTagged(trait_object: &[]u8): TagConfig;
    fn internallyTagged(trait_object: &[]u8, tag_field: &[]u8): TagConfig;
    fn internallyTaggedWithDefault(trait_object: &[]u8, tag_field: &[]u8, default_variant: &[]u8): TagConfig;
    fn adjacentlyTagged(trait_object: &[]u8, tag_field: &[]u8, content_field: &[]u8): TagConfig;
    fn withDenyUnknownFields(deny: bool): TagConfig;
}

export fn serializeTagged(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<usize>;
export fn deserializeTagged(store: &mut ContentStore, config: TagConfig, input_id: usize, registry: Registry): DeserResult<ErasedValue>;
export fn serializeTaggedToJson(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<ByteBuf>;
export fn deserializeTaggedFromJson(store: &mut ContentStore, config: TagConfig, json: &[]u8, registry: Registry): DeserResult<ErasedValue>;
