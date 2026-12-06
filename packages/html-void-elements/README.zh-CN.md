[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# html-void-elements

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

List of HTML void tag names (npm html-void-elements 1:1 port in pure CP)

## 安装与导入

```bash
cap add html-void-elements
```

```cp
import { asciiLower } from "html-void-elements";
```

## 核心导出 API

- `export fn asciiLower(c: u8): u8;`
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn getHtmlVoidElements(): &[]&[]u8;`
- `export fn isHtmlVoidElement(tagName: &[]u8): bool;`
- `export fn isHtmlVoidElementIgnoreCase(tagName: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`html-void-elements@3.0.0`)，许可证：MIT
