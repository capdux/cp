[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# at-least-node

> 版本：`1.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sniff the Node.js / runtime version against a minimum semver requirement in pure CP

## 安装与导入

```bash
cap add at-least-node
```

```cp
import { atLeastVersion } from "at-least-node";
```

## 核心导出 API

- `export fn atLeastVersion(current: &[]u8, required: &[]u8): bool;`
- `export fn atLeastNode(required: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`at-least-node@1.0.0`)，许可证：ISC
