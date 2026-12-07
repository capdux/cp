# quickselect@3.0.0 (Agent Quickref)

> A tiny and fast selection algorithm in JavaScript (Floyd-Rivest selection). | License: ISC
> Import: `import { ... } from "quickselect";` | Full types: `src/index.d.cp`

## Functions
- `export fn quickselect(arr: []f64, k: usize, left_opt: usize?, right_opt: usize?, compare_opt: CompareFn?);`
- `export fn quickselectStep(arr: []f64, k: i64, left_in: i64, right_in: i64, compare: CompareFn);`
- `export fn swap(arr: []f64, i: usize, j: usize);`
- `export fn defaultCompare(a: f64, b: f64): i32;`
