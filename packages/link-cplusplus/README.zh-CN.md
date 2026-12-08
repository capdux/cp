[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# link-cplusplus

> 版本：`1.0.12` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Link libstdc++ or libc++ automatically or by explicit configuration on behalf of C++ library dependencies (migrated from crates.io/link-cplusplus)

## 安装与导入

```bash
cap add link-cplusplus
```

```cp
import { resolveSelection } from "link-cplusplus";
```

## 核心导出 API

- `export enum CppStdlib`
- `export fn resolveSelection(libstdcxx: bool, libcxx: bool, nothing: bool): CppStdlib;`
- `export fn isConflictingRequest(libstdcxx: bool, libcxx: bool, nothing: bool): bool;`
- `export fn defaultForHost(): &[]u8;`
