[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# safe-regex2

> 版本：`5.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect potentially catastrophic exponential-time regular expressions (reuses safe-regex star-height analyzer)

## 安装与导入

```bash
cap add safe-regex2
```

```cp
import { isRegExpLiteral } from "safe-regex2";
```

## 核心导出 API

- `export fn isRegExpLiteral(input: string): bool;`
- `export fn extractRegExpSource(input: string): string;`
- `export fn inspectRegex(pattern: string): RegexMetrics;`
- `export fn safeRegex(pattern: string): bool;`
- `export fn safeRegexWithOptions(pattern: string, options: SafeRegexOptions?): bool;`
- `export fn safeRegexFromRegExp(re: RegExpLike, options: SafeRegexOptions?): bool;`
