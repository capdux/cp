[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-network-error

> 版本：`1.3.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if a value is a fetch network error across Chrome, Firefox, Safari, Node/Undici, Bun, Deno, and Cloudflare Workers

## 安装与导入

```bash
cap add is-network-error
```

```cp
import { isNetworkError } from "is-network-error";
```

## 核心导出 API

- `export fn isNetworkError(err: ErrorInfo): bool;`
