[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# strip-bom-string

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Strip a UTF-8 byte order mark (BOM) from a string.

## 安装与导入

```bash
cap add strip-bom-string
```

```cp
import { stripBomString } from "strip-bom-string";
```

## 核心导出 API

- `export fn stripBomString(str: string): string;`
- `export fn stripBomOptional(str: string?): string?;`
- `export fn hasBomString(str: string): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`strip-bom-string@1.0.0`)，许可证：MIT
