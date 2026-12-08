[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# proxy-agent

> 版本：`8.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Protocol-aware HTTP/HTTPS/SOCKS/PAC proxy agent dispatcher with bounded LRU agent cache (migrated from npm/proxy-agent@8.0.3)

## 安装与导入

```bash
cap add proxy-agent
```

```cp
import { isValidProtocol } from "proxy-agent";
```

## 核心导出 API

- `export enum AgentKind`
- `export fn isValidProtocol(protocol: &[]u8): bool;`
- `export fn resolveAgentKind(proxy_proto: &[]u8, secure_or_ws: bool): !AgentKind;`
