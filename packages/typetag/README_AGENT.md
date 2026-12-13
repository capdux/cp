# typetag@0.2.23 (Agent Quickref)

> Polymorphic trait-object tagged serialization and deserialization (externally, internally, adjacently tagged) in pure CP — 1:1 port of crates.io/typetag | License: MIT OR Apache-2.0
> Import: `import { ... } from "typetag";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TagFormatKind`
- `export class TagConfig`

## Functions
- `export fn serializeTagged(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<usize>;`
- `export fn deserializeTagged(store: &mut ContentStore, config: TagConfig, input_id: usize, registry: Registry): DeserResult<ErasedValue>;`
- `export fn serializeTaggedToJson(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<ByteBuf>;`
- `export fn deserializeTaggedFromJson(store: &mut ContentStore, config: TagConfig, json: &[]u8, registry: Registry): DeserResult<ErasedValue>;`
