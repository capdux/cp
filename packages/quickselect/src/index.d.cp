// Type definitions for CP

export fn quickselect(arr: []f64, k: usize, left_opt: usize?, right_opt: usize?, compare_opt: CompareFn?);
export fn quickselectStep(arr: []f64, k: i64, left_in: i64, right_in: i64, compare: CompareFn);
export fn swap(arr: []f64, i: usize, j: usize);
export fn defaultCompare(a: f64, b: f64): i32;
