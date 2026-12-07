# exit-x@0.2.2 (Agent Quickref)

> A replacement for process.exit that ensures stdio are fully drained before exiting (npm exit-x 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "exit-x";` | Full types: `src/index.d.cp`
> Deps: `exit`

## Functions
- `export fn drainAndExit(exit_code: u8, streams: &mut []ExitStream, ctx: &mut ExitXContext): bool;`
- `export fn exitDefaultStdio(exit_code: u8, ctx: &mut ExitXContext): bool;`
- `export fn exitWithHook(exit_code: u8, streams: &mut []ExitStream, ctx: &mut ExitXContext): u8;`
- `export fn isAllDrained(streams: &[]ExitStream): bool;`
- `export fn exitNow(exit_code: u8): noreturn;`
