// Type definitions for CP

export fn TestCase(comptime Input: type, comptime Expected: type): type;
export class CaseRunReport {
    total: usize,
    passed: usize,
    failed: usize,
    fn allPassed(): bool;
}

export fn runCases(comptime Input: type, comptime Expected: type, cases: &[]TestCase(Input, Expected), func: &(Input) => Expected, eq: &(Expected, Expected) => bool): CaseRunReport;
export fn runMatrix2(comptime A: type, comptime B: type, xs: &[]A, ys: &[]B, check: &(A, B) => bool): CaseRunReport;
export fn formatCaseIdentifier(allocator: std.mem.Allocator, index: usize, desc: &[]u8): ![]u8;
