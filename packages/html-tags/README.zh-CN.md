[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# html-tags

> 版本：`5.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

List of standard HTML tags and void HTML tags in pure CP (1:1 port of sindresorhus/html-tags)

## 安装与导入

```bash
cap add html-tags
```

```cp
import { containsSorted } from "html-tags";
```

## 核心导出 API

- `export fn containsSorted(list: &[]&[]u8, tag: &[]u8): bool;`
- `export fn isHtmlTag(tag: &[]u8): bool;`
- `export fn isVoidHtmlTag(tag: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`html-tags@5.1.0`)，许可证：MIT
