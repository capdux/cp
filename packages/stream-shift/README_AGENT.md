# stream-shift@1.0.3 (Agent Quickref)

> Returns the next buffer/object in a stream's readable queue (npm stream-shift 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "stream-shift";` | Full types: `src/index.d.cp`

## Functions
- `export fn getStateLength(state: &ReadableState): usize;`
- `export fn shift(stream: &mut ReadableStream): (&[]u8)?;`
