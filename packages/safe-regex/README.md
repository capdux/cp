[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# safe-regex

> Version: `2.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detect potentially catastrophic exponential-time regular expressions via star-height and repetition heuristics

## Install & Import

```bash
cap add safe-regex
```

```cp
import { isHexDigit } from "safe-regex";
```

## Core Exported API

- `export class AnalyzerOptions`
- `export class SafeRegexOptions`
- `export class RegexMetrics`
- `export error RegexParseError { UnexpectedEnd, UnmatchedParen, UnclosedCharClass, NothingToRepeat, InvalidQuantifierRange, TrailingBackslash, InvalidGroupPrefix }`
- `export class RegexParser`
- `export class HeuristicAnalyzer`
- `export fn isHexDigit(c: u8): bool;`
- `export fn analyzeRegex(pattern: string): RegexMetrics;`
- `export fn safeRegex(pattern: string): bool;`
- `export fn safeRegexWithOptions(pattern: string, opts: SafeRegexOptions?): bool;`
