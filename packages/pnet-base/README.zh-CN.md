[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pnet-base

> 版本：`0.35.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fundamental types and MAC address utilities for libpnet

## 安装与导入

```bash
cap add pnet-base
```

```cp
import { parseMacAddrErrDescription } from "pnet-base";
```

## 核心导出 API

- `export fn parseMacAddrErrDescription(err: ParseMacAddrErr): &[]u8;`
- `export fn parseHexByte(seg: &[]u8): u8 ! ParseMacAddrErr;`
