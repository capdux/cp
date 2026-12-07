[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# node-abi

> 版本：`4.43.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get the Node ABI for a given target and runtime, and vice versa (migrated from npm/node-abi@4.43.0)

## 安装与导入

```bash
cap add node-abi
```

```cp
import { isNumericString } from "node-abi";
```

## 核心导出 API

- `export fn isNumericString(s: &[]u8): bool;`
- `export fn sortByTargetLt(_: void, a: AbiTarget, b: AbiTarget): bool;`
- `export fn getStrField(obj: JsonValue, key: &[]u8): (&[]u8)?;`
- `export fn getBoolField(obj: JsonValue, key: &[]u8): bool;`
- `export fn getLtsActive(obj: JsonValue): bool;`
