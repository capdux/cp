[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# humanize-ms

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform human-readable duration strings into milliseconds (npm humanize-ms 1:1 port in pure CP)

## 安装与导入

```bash
cap add humanize-ms
```

```cp
import { ms } from "humanize-ms";
```

## 核心导出 API

- `export fn ms(t: &[]u8): i64?;`
- `export fn humanizeMs(t: &[]u8): i64?;`
- `export fn msNumber(t: i64): i64;`
- `export fn msValue(t: HumanizeInput): i64?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`humanize-ms@2.0.0`)，许可证：MIT
