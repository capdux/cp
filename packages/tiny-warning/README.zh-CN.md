[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tiny-warning

> 版本：`1.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lightweight warning helper for CP (port of alexreardon/tiny-warning)

## 安装与导入

```bash
cap add tiny-warning
```

```cp
import { setProduction } from "tiny-warning";
```

## 核心导出 API

- `export fn setProduction(prod: bool);`
- `export fn isProduction(): bool;`
- `export fn warningCount(): usize;`
- `export fn lastWarning(): &[]u8;`
- `export fn resetWarnings();`
- `export fn warning(condition: bool, message: &[]u8);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`tiny-warning@1.0.3`)，许可证：MIT
