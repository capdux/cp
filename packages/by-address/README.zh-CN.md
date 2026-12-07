[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# by-address

> 版本：`1.2.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Wrapper types for comparing, ordering, and hashing pointers by address rather than value

## 安装与导入

```bash
cap add by-address
```

```cp
import { isFatPointerType } from "by-address";
```

## 核心导出 API

- `export enum Order`
- `export fn isFatPointerType(comptime T: type): bool;`
- `export fn rawAddr(val: auto): usize;`
- `export fn rawFatLen(val: auto): usize;`
- `export fn cmpUsize(a: usize, b: usize): Order;`
- `export fn hashFat(address: usize, length: usize): u64;`
- `export fn hashThin(address: usize): u64;`
- `export fn ptrEq(a: auto, b: auto): bool;`
- `export fn thinPtrEq(a: auto, b: auto): bool;`
- `export fn ptrCmp(a: auto, b: auto): Order;`
- `export fn thinPtrCmp(a: auto, b: auto): Order;`
- `export fn ByAddress(comptime T: type): type;`
- `export fn ByThinAddress(comptime T: type): type;`
- `export fn byAddress(val: auto): ByAddress(@TypeOf(val));`
- `export fn byThinAddress(val: auto): ByThinAddress(@TypeOf(val));`
- `export fn ByAddressContext(comptime T: type): type;`
- `export fn ByThinAddressContext(comptime T: type): type;`
- `export fn ByAddressHashMap(comptime K: type, comptime V: type): type;`
- `export fn ByThinAddressHashMap(comptime K: type, comptime V: type): type;`
