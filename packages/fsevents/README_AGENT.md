# fsevents@2.3.3 (Agent Quickref)

> macOS FSEvents flag decoder, event classifier, and watcher handle API in pure CP (1:1 port of npm/fsevents) | License: MIT
> Import: `import { ... } from "fsevents";` | Full types: `src/index.d.cp`

## Functions
- `export fn getFileType(flags: u32): (&[]u8)?;`
- `export fn getEventType(flags: u32): &[]u8;`
- `export fn getFileChanges(flags: u32): FileChanges;`
- `export fn getInfo(path: &[]u8, flags: u32): EventInfo;`
- `export fn watch(path: &[]u8, since: u64): !WatchHandle;`
