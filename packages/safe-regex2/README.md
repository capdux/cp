[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# safe-regex2

> Version: `5.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detect potentially catastrophic exponential-time regular expressions (reuses safe-regex star-height analyzer)

## Install & Import

```bash
cap add safe-regex2
```

```cp
import { isRegExpLiteral } from "safe-regex2";
```

## Core Exported API

- `export class SafeRegexOptions`
- `export class RegExpLike`
- `export class WalkState`
- `export fn isRegExpLiteral(input: string): bool;`
- `export fn extractRegExpSource(input: string): string;`
- `export fn inspectRegex(pattern: string): RegexMetrics;`
- `export fn safeRegex(pattern: string): bool;`
- `export fn safeRegexWithOptions(pattern: string, options: SafeRegexOptions?): bool;`
- `export fn safeRegexFromRegExp(re: RegExpLike, options: SafeRegexOptions?): bool;`
