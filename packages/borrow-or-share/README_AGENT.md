# borrow-or-share@0.2.4 (Agent Quickref)

> CP package borrow-or-share | License: MIT-0
> Import: `import { ... } from "borrow-or-share";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum BorrowMode`

## Functions
- `export fn Ref(comptime T: type): type;`
- `export fn CowSlice(comptime T: type): type;`
- `export fn BoxedSlice(comptime T: type): type;`
- `export fn RcSlice(comptime T: type): type;`
- `export fn ArcSlice(comptime T: type): type;`
- `export fn bos(comptime T: type, value: auto): Ref(T);`
- `export fn borrowOrShare(comptime T: type, value: auto): &[]T;`
- `export fn borrowOrShareStr(value: auto): &[]u8;`
- `export fn Text(comptime T: type): type;`
