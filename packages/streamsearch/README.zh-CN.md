[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# streamsearch

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Streaming Boyer-Moore-Horspool searching (npm streamsearch 1:1 port in pure CP)

## 安装与导入

```bash
cap add streamsearch
```

```cp
import { memcmp } from "streamsearch";
```

## 核心导出 API

- `export fn memcmp(buf1: &[]u8, pos1: usize, buf2: &[]u8, pos2: usize, num: usize): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`streamsearch@1.1.0`)，许可证：MIT
