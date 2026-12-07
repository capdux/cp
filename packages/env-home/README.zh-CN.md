[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# env-home

> 版本：`0.1.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Determine the current user home directory via environment variables — 1:1 port of crates.io/env_home

## 安装与导入

```bash
cap add env-home
```

```cp
import { readEnvNonEmpty } from "env-home";
```

## 核心导出 API

- `export enum Platform`
- `export fn readEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;`
- `export fn nonEmpty(opt: (&[]u8)?): (&[]u8)?;`
- `export fn envHomeDirWith(platform: Platform, home_val: (&[]u8)?, userprofile_val: (&[]u8)?): (&[]u8)?;`
- `export fn envHomeDir(): (&[]u8)?;`
