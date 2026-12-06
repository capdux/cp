# rope-sequence@1.3.4 (Agent Quickref)

> A persistent sequence data structure represented as a mostly-balanced tree (npm rope-sequence 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "rope-sequence";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum RopeNodeKind`

## Functions
- `export fn appendNodes(comptime T: type, allocator: std.mem.Allocator, a: &RopeNode<T>, b: &RopeNode<T>): !&RopeNode<T>;`
