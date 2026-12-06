[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# web-namespaces

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Map of W3C HTML, SVG, MathML, XML, XMLNS, and XLink web namespaces (npm web-namespaces 1:1 port in pure CP)

## 安装与导入

```bash
cap add web-namespaces
```

```cp
import { lookup } from "web-namespaces";
```

## 核心导出 API

- `export fn lookup(name: &[]u8): (&[]u8)?;`
- `export fn prefixForUri(uri: &[]u8): (&[]u8)?;`
- `export fn isWebNamespace(uri: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`web-namespaces@2.0.1`)，许可证：MIT
