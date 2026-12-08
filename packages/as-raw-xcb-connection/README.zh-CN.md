[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# as-raw-xcb-connection

> 版本：`1.0.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Opaque xcb_connection_t pointer wrapper and ValidConnection interoperability in pure CP (1:1 port of crates.io/as-raw-xcb-connection)

## 安装与导入

```bash
cap add as-raw-xcb-connection
```

```cp
import { asRawXcbConnection } from "as-raw-xcb-connection";
```

## 核心导出 API

- `export fn asRawXcbConnection(conn: auto): &mut xcb_connection_t;`
- `export fn supportsAsRawXcbConnection(comptime T: type): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`as-raw-xcb-connection@1.0.1`)，许可证：MIT OR Apache-2.0
