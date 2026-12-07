[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# aproba

> 版本：`2.1.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A ridiculously light-weight argument validator

## 安装与导入

```bash
cap add aproba
```

```cp
import { typeLabel } from "aproba";
```

## 核心导出 API

- `export enum ArgKind`
- `export enum ErrorCode`
- `export fn typeLabel(code: u8): (&[]u8)?;`
- `export fn matchesType(code: u8, kind: ArgKind): bool;`
- `export fn makeErr(code: ErrorCode, arg_index: usize, text: &[]u8): ValidationError;`
- `export fn addUnique(list: &mut [64][32]u8, lens: &mut [64]usize, count: &mut usize, schema: &[]u8);`
- `export fn validate(raw_schemas: &[]u8, args: &[]ArgKind): ValidationError?;`
