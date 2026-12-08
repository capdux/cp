# link-cplusplus@1.0.12 (Agent Quickref)

> Link libstdc++ or libc++ automatically or by explicit configuration on behalf of C++ library dependencies (migrated from crates.io/link-cplusplus) | License: MIT OR Apache-2.0
> Import: `import { ... } from "link-cplusplus";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CppStdlib`

## Functions
- `export fn resolveSelection(libstdcxx: bool, libcxx: bool, nothing: bool): CppStdlib;`
- `export fn isConflictingRequest(libstdcxx: bool, libcxx: bool, nothing: bool): bool;`
- `export fn defaultForHost(): &[]u8;`
