[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# defer-to-connect

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Invoke connect, secureConnect, and close callbacks safely on net/TLS sockets (migrated from npm/defer-to-connect@2.0.1)

## 安装与导入

```bash
cap add defer-to-connect
```

```cp
import { isTLSSocket } from "defer-to-connect";
```

## 核心导出 API

- `export fn isTLSSocket(socket: SocketState): bool;`
- `export fn deferToConnect(socket: &mut SocketState, listeners: Listeners);`
