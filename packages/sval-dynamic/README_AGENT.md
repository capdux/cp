# sval-dynamic@2.22.0 (Agent Quickref)

> Object-safe type-erased wrappers for sval::Stream and sval::Value (1:1 port of crates.io/sval_dynamic) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "sval-dynamic";` | Full types: `src/index.d.cp`
> Deps: `sval`

## Functions
- `export fn eraseValue(val: &SvalValue): DynValue;`
- `export fn eraseStream(s: &mut DynStream): DynamicStream;`
- `export fn streamDynamic(ds: &mut DynamicStream, val: DynValue): SvalResult;`
