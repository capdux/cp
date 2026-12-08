[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sval-dynamic

> 版本：`2.22.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Object-safe type-erased wrappers for sval::Stream and sval::Value (1:1 port of crates.io/sval_dynamic)

## 安装与导入

```bash
cap add sval-dynamic
```

```cp
import { eraseValue } from "sval-dynamic";
```

## 核心导出 API

- `export fn eraseValue(val: &SvalValue): DynValue;`
- `export fn eraseStream(s: &mut DynStream): DynamicStream;`
- `export fn streamDynamic(ds: &mut DynamicStream, val: DynValue): SvalResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`sval_dynamic@2.22.0`)，许可证：Apache-2.0 OR MIT
