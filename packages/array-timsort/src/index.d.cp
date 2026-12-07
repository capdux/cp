// Type definitions for CP

export fn log10(x: i64): usize;
export fn alphabeticalCompare(a_in: i64, b_in: i64): i32;
export fn alphabeticalCompareStr(a: &[]u8, b: &[]u8): i32;
export fn numericCompare(a: i64, b: i64): i32;
export fn minRunLength(n_in: usize): usize;
export fn reverseRun(array: []i64, lo_in: usize, hi_in: usize);
export fn reverseRunIndex(results: []usize, lo_in: usize, hi_in: usize);
export fn makeAscendingRun(array: []i64, results: []usize, lo: usize, hi: usize, compare: CompareI64Fn): usize;
export fn binaryInsertionSort(array: []i64, results: []usize, lo: usize, hi: usize, start_in: usize, compare: CompareI64Fn);
export fn gallopLeft(value: i64, array: &[]i64, start: usize, length: usize, hint: usize, compare: CompareI64Fn): usize;
export fn gallopRight(value: i64, array: &[]i64, start: usize, length: usize, hint: usize, compare: CompareI64Fn): usize;
export class TimSort {
    alloc: std.mem.Allocator,
    array: []i64,
    results: []usize,
    compare: CompareI64Fn,
    length: usize,
    minGallop: isize,
    tmpStorageLength: usize,
    tmp: []i64,
    tmpIndex: []usize,
    stackLength: usize,
    runStart: []usize,
    runLength: []usize,
    stackSize: usize,
    fn init(alloc: std.mem.Allocator, array: []i64, results: []usize, compare: CompareI64Fn): !TimSort;
    fn deinit(_: auto);
    fn ensureTmpCapacity(_: auto, min_cap: usize): !void;
    fn pushRun(_: auto, runStartVal: usize, runLengthVal: usize);
    fn mergeRuns(_: auto): !void;
    fn forceMergeRuns(_: auto): !void;
    fn mergeAt(_: auto, i: usize): !void;
    fn mergeLow(_: auto, start1: usize, length1_in: usize, start2: usize, length2_in: usize): !void;
    fn mergeHigh(_: auto, start1: usize, length1_in: usize, start2: usize, length2_in: usize): !void;
}

export fn sortRange(alloc: std.mem.Allocator, array: []i64, compare_opt: CompareI64Fn?, lo_opt: usize?, hi_opt: usize?): ![]usize;
export fn sort(alloc: std.mem.Allocator, array: []i64, compare_opt: CompareI64Fn?): ![]usize;
export fn sortStrings(alloc: std.mem.Allocator, array: []&[]u8, compare_opt: CompareStrFn?): ![]usize;
