# safe-regex@2.1.1 (Agent Quickref)

> Detect potentially catastrophic exponential-time regular expressions via star-height and repetition heuristics | License: MIT
> Import: `import { ... } from "safe-regex";` | Full types: `src/index.d.cp`

## Functions
- `export fn isHexDigit(c: u8): bool;`
- `export fn analyzeRegex(pattern: string): RegexMetrics;`
- `export fn safeRegex(pattern: string): bool;`
- `export fn safeRegexWithOptions(pattern: string, opts: SafeRegexOptions?): bool;`
