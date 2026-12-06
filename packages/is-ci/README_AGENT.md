# is-ci@1.2.0 (Agent Quickref)

> Super lightweight CI environment checker. Just tells you if you're in CI or not without much fuss. | License: ISC
> Import: `import { ... } from "is-ci";` | Full types: `src/index.d.cp`

## Functions
- `export fn is_ci(): bool;`
- `export fn isCi(): bool;`
- `export fn cached(): bool;`
- `export fn resetCache();`
- `export fn uncached(): bool;`
- `export fn uncachedFromEntries(entries: &[]EnvEntry): bool;`
- `export fn cliExitCode(): i32;`
- `export fn getEnv(name: [:0:const]u8): (&[]u8)?;`
- `export fn check(name: [:0:const]u8): bool;`
