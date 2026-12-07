# parse-passwd@1.0.0 (Agent Quickref)

> Parse a passwd file into a list of user objects | License: MIT
> Import: `import { ... } from "parse-passwd";` | Full types: `src/index.d.cp`

## Functions
- `export fn parseUserLine(line: &[]u8): PasswdEntry?;`
- `export fn parsePasswd(alloc: std.mem.Allocator, content: &[]u8): ![]PasswdEntry;`
