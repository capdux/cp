[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# attr-accept

> 版本：`4.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JavaScript implementation of HTML5 input accept attribute

## 安装与导入

```bash
cap add attr-accept
```

```cp
import { baseMime } from "attr-accept";
```

## 核心导出 API

- `export fn baseMime(mime: string): string;`
- `export fn matchType(file_name: string, mime_type: string, base_mime: string, raw_type: string): bool;`
- `export fn accept(file: FileWithType?, accepted_files: string?): bool;`
- `export fn acceptList(file: FileWithType?, accepted_files: &[]string): bool;`
