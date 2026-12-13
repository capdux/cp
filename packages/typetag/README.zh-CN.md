[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# typetag

> 版本：`0.2.23` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Polymorphic trait-object tagged serialization and deserialization (externally, internally, adjacently tagged) in pure CP — 1:1 port of crates.io/typetag

## 安装与导入

```bash
cap add typetag
```

```cp
import { serializeTagged } from "typetag";
```

## 核心导出 API

- `export enum TagFormatKind`
- `export class TagConfig`
- `export fn serializeTagged(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<usize>;`
- `export fn deserializeTagged(store: &mut ContentStore, config: TagConfig, input_id: usize, registry: Registry): DeserResult<ErasedValue>;`
- `export fn serializeTaggedToJson(store: &mut ContentStore, config: TagConfig, variant: &[]u8, payload_id: usize): DeserResult<ByteBuf>;`
- `export fn deserializeTaggedFromJson(store: &mut ContentStore, config: TagConfig, json: &[]u8, registry: Registry): DeserResult<ErasedValue>;`
