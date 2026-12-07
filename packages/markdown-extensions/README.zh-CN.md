[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# markdown-extensions

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

List of Markdown file extensions and lookup helpers.

## 安装与导入

```bash
cap add markdown-extensions
```

```cp
import { isMarkdownExtension } from "markdown-extensions";
```

## 核心导出 API

- `export fn isMarkdownExtension(ext: string): bool;`
- `export fn isMarkdownPath(path: string): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`markdown-extensions@2.0.0`)，许可证：MIT
