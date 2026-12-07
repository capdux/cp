# safe-regex2@5.1.2 (Agent Quickref)

> Detect potentially catastrophic exponential-time regular expressions (reuses safe-regex star-height analyzer) | License: MIT
> Import: `import { ... } from "safe-regex2";` | Full types: `src/index.d.cp`
> Deps: `safe-regex`

## Functions
- `export fn isRegExpLiteral(input: string): bool;`
- `export fn extractRegExpSource(input: string): string;`
- `export fn inspectRegex(pattern: string): RegexMetrics;`
- `export fn safeRegex(pattern: string): bool;`
- `export fn safeRegexWithOptions(pattern: string, options: SafeRegexOptions?): bool;`
- `export fn safeRegexFromRegExp(re: RegExpLike, options: SafeRegexOptions?): bool;`
