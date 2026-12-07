[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# brorand

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cryptographically secure random byte generator (port of indutny/brorand)

## 安装与导入

```bash
cap add brorand
```

```cp
import { rand } from "brorand";
```

## 核心导出 API

- `export fn rand(len: usize): []u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`brorand@1.1.0`)，许可证：MIT
