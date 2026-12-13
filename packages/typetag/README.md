[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# typetag

> Version: `0.2.23` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Polymorphic trait-object tagged serialization and deserialization (externally, internally, adjacently tagged) in pure CP — 1:1 port of crates.io/typetag

## Install & Import

```bash
cap add typetag
```

```cp
import { serializeTagged } from "typetag";
```

## Core Exported API

- `export enum TagFormatKind`
- `export class TagConfig`
- `export fn serializeTagged(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<usize>;`
- `export fn deserializeTagged(store: &mut ContentStore, config: TagConfig, input_id: usize, registry: Registry): DeserResult<ErasedValue>;`
- `export fn serializeTaggedToJson(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<ByteBuf>;`
- `export fn deserializeTaggedFromJson(store: &mut ContentStore, config: TagConfig, json: &[]u8, registry: Registry): DeserResult<ErasedValue>;`
