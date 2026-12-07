# page-size@0.6.0 (Agent Quickref)

> CP package page-size | License: MIT/Apache-2.0
> Import: `import { ... } from "page-size";` | Full types: `src/index.d.cp`

## Functions
- `export fn get(): usize;`
- `export fn get_granularity(): usize;`
- `export fn getGranularity(): usize;`
- `export fn resetCache();`
- `export fn isPageAligned(addr: usize): bool;`
- `export fn alignUp(size: usize): usize;`
- `export fn alignDown(size: usize): usize;`
- `export fn pageCount(size: usize): usize;`
- `export fn get_helper(): usize;`
- `export fn get_granularity_helper(): usize;`
- `export fn detect_page_size(): usize;`
- `export fn detect_granularity(): usize;`
- `export fn is_unix(): bool;`
- `export fn is_wasm(): bool;`
- `export fn is_windows(): bool;`
- `export fn unix_get(): usize;`
- `export fn wasm_get(): usize;`
- `export fn wasm_get_granularity(): usize;`
- `export fn windows_get(): usize;`
- `export fn windows_get_granularity(): usize;`
- `export fn stub_get(): usize;`
