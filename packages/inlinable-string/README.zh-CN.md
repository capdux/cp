[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# inlinable-string

> 版本：`0.1.15` | 许可证：`Apache-2.0/MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Small-string optimization (SSO) UTF-8 string storing up to 30 bytes inline on 64-bit platforms and spilling transparently to the heap

## 安装与导入

```bash
cap add inlinable-string
```

```cp
import { example } from "inlinable-string";
```

## 核心导出 API

- `export enum StorageKind`
