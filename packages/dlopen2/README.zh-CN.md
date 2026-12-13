[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dlopen2

> 版本：`0.9.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Dynamic link library loading with raw, symbor, and wrapper APIs (CP port of crates.io/dlopen2)

## 安装与导入

```bash
cap add dlopen2
```

```cp
import { openLibrary } from "dlopen2";
```

## 核心导出 API

- `export fn openLibrary(allocator: std.mem.Allocator, name: &[]u8): !RawLibrary;`
- `export fn obtainAddressInfo(allocator: std.mem.Allocator, addr: &anyopaque): !AddressInfo;`
- `export fn bindSelfSymbols(allocator: std.mem.Allocator, specs: &[]SymbolSpec): !WrapperContainer;`
