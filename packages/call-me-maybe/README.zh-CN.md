[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# call-me-maybe

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Let your JS API users either give you a callback or receive a promise

## 安装与导入

```bash
cap add call-me-maybe
```

```cp
import { next } from "call-me-maybe";
```

## 核心导出 API

- `export fn next(cb: Callback, err_msg: (&[]u8)?, value: (&[]u8)?);`
- `export fn maybe(cb: Callback?, settled: SettledResult): SettledResult?;`
