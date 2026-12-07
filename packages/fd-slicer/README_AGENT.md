# fd-slicer@1.1.0 (Agent Quickref)

> Safely create multiple ReadStream or WriteStream objects from the same file descriptor. (npm fd-slicer 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "fd-slicer";` | Full types: `src/index.d.cp`

## Functions
- `export fn createFromFd(fd: FD, options: SlicerOptions): FdSlicer;`
- `export fn createFromBuffer(buffer: []u8, options: SlicerOptions): BufferSlicer;`
