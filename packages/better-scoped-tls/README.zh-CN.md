[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# better-scoped-tls

> 版本：`2.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Scoped thread-local storage with descriptive diagnostics when accessed outside set() (migrated from crates.io/better_scoped_tls@2.0.0)

## 安装与导入

```bash
cap add better-scoped-tls
```

```cp
import { ScopedKey } from "better-scoped-tls";
```

## 核心导出 API

- `export fn ScopedKey(comptime T: type, comptime module_path: &[]u8, comptime key_name: &[]u8): type;`
