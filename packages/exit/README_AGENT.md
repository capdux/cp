# exit@0.1.2 (Agent Quickref)

> A replacement for process.exit that ensures stdio are fully drained before exiting (npm exit 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "exit";` | Full types: `src/index.d.cp`

## Functions
- `export fn exitWithStreams(exit_code: u8, streams: &mut []ExitStream, state: &mut ExitState): bool;`
- `export fn exit(exit_code: u8): noreturn;`
