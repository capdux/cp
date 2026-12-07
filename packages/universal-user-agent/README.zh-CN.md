[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# universal-user-agent

> 版本：`7.0.3` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get a user agent string in both browser and Node/CP environments.

## 安装与导入

```bash
cap add universal-user-agent
```

```cp
import { getUserAgentWith } from "universal-user-agent";
```

## 核心导出 API

- `export fn getUserAgentWith(nav_ua: (&[]u8)?, ver: (&[]u8)?, plat: &[]u8, arch: &[]u8, buf: []u8): &[]u8;`
- `export fn getUserAgent(buf: []u8): &[]u8;`
