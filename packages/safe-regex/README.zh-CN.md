[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# safe-regex

> 版本：`2.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect potentially catastrophic exponential-time regular expressions via star-height and repetition heuristics

## 安装与导入

```bash
cap add safe-regex
```

```cp
import { isHexDigit } from "safe-regex";
```

## 核心导出 API

- `export fn isHexDigit(c: u8): bool;`
- `export fn analyzeRegex(pattern: string): RegexMetrics;`
- `export fn safeRegex(pattern: string): bool;`
- `export fn safeRegexWithOptions(pattern: string, opts: SafeRegexOptions?): bool;`
