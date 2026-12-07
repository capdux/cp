# send-wrapper@0.6.0 (Agent Quickref)

> Thread-ID checked SendWrapper(T) for moving non-Send types across threads safely — 1:1 port of crates.io/send_wrapper | License: MIT/Apache-2.0
> Import: `import { ... } from "send-wrapper";` | Full types: `src/index.d.cp`

## Functions
- `export fn currentThreadId(): ThreadId;`
- `export fn invalidDeref(): noreturn;`
- `export fn invalidPoll(): noreturn;`
- `export fn invalidDrop(): noreturn;`
- `export fn invalidTaken(): noreturn;`
- `export fn needsDrop(comptime T: type): bool;`
