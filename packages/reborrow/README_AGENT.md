# reborrow@0.5.5 (Agent Quickref)

> Emulate explicit reborrowing for generalized reference types (Ref, RefMut, OptRef, OptRefMut, SliceRef, SliceRefMut, Reborrow, ReborrowMut, IntoConst, Coerce) — 1:1 port of crates.io/reborrow | License: MIT
> Import: `import { ... } from "reborrow";` | Full types: `src/index.d.cp`

## Functions
- `export fn Ref(comptime T: type): type;`
- `export fn RefMut(comptime T: type): type;`
- `export fn OptRef(comptime T: type): type;`
- `export fn OptRefMut(comptime T: type): type;`
- `export fn SliceRef(comptime T: type): type;`
- `export fn SliceRefMut(comptime T: type): type;`
- `export fn reborrow(x: auto): @TypeOf(x.rb());`
- `export fn reborrowMut(x: auto): @TypeOf(x.rbMut());`
- `export fn intoConst(x: auto): @TypeOf(x.intoConst());`
- `export fn asGeneralizedRef(x: auto): @TypeOf(x.asGeneralizedRef());`
- `export fn asGeneralizedMut(x: auto): @TypeOf(x.asGeneralizedMut());`
