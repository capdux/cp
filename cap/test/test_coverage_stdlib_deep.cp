// Source: cp/cap/test/test_coverage_stdlib_deep.cp
// Deep Production Test Suite for Shared Stdlib: cap:test CoverageEngine & LCOV

const std = @import("std");
import {
    test,
    expect_eq,
    CoverageRange,
    ByteRange,
    CoverageSummary,
    ScriptCoverageEntry,
    CoverageEngine,
} from "cap:test";

fn testNestedHoleCarvingAndAdjacentMerge()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        // Outer function [0, 100) executed once;
        // Inner dead branch [20, 40) has count = 0 (carves a hole);
        // Nested hot block [25, 35) inside dead branch executed twice (re-opens coverage inside hole);
        // Adjacent block [100, 120) executed once (merges seamlessly with [40, 100) -> [40, 120));
        // Separate trailing block [130, 150) executed once;
        // Degenerate zero-length range [50, 50) ignored.
        const nested: [6]CoverageRange = .{
            CoverageRange{ start_offset: 0, end_offset: 100, count: 1 },
            CoverageRange{ start_offset: 20, end_offset: 40, count: 0 },
            CoverageRange{ start_offset: 25, end_offset: 35, count: 2 },
            CoverageRange{ start_offset: 100, end_offset: 120, count: 3 },
            CoverageRange{ start_offset: 130, end_offset: 150, count: 1 },
            CoverageRange{ start_offset: 50, end_offset: 50, count: 5 },
        };

        const disjoint = CoverageEngine.convertToDisjointRanges(alloc, &nested)?;
        expect_eq(disjoint.len, 4 as usize);

        expect_eq(disjoint[0].start, 0 as usize);
        expect_eq(disjoint[0].end, 20 as usize);

        expect_eq(disjoint[1].start, 25 as usize);
        expect_eq(disjoint[1].end, 35 as usize);

        expect_eq(disjoint[2].start, 40 as usize);
        expect_eq(disjoint[2].end, 120 as usize);

        expect_eq(disjoint[3].start, 130 as usize);
        expect_eq(disjoint[3].end, 150 as usize);

        alloc.free(disjoint);

        // Empty input returns empty slice cleanly
        const empty_out = CoverageEngine.convertToDisjointRanges(alloc, nested[0..0])?;
        expect_eq(empty_out.len, 0 as usize);
        alloc.free(empty_out);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn testSummarizeBytesAndLines()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        // 4 lines, 10 bytes each = 40 bytes total
        const source = "line00001\nline00002\nline00003\nline00004\n";

        // Cover line 1 [0, 10), skip line 2 [10, 20), cover line 3 & 4 [20, 40)
        const nested: [2]CoverageRange = .{
            CoverageRange{ start_offset: 0, end_offset: 40, count: 1 },
            CoverageRange{ start_offset: 10, end_offset: 20, count: 0 },
        };

        const disjoint = CoverageEngine.convertToDisjointRanges(alloc, &nested)?;
        const summary: CoverageSummary = CoverageEngine.summarizeBytesAndLines(source, disjoint);

        expect_eq(summary.total_bytes, 40 as usize);
        expect_eq(summary.covered_bytes, 30 as usize);
        expect_eq(summary.total_lines, 4 as usize);
        expect_eq(summary.covered_lines, 3 as usize);
        expect_eq(summary.byte_pct > 74.99 && summary.byte_pct < 75.01, true);
        expect_eq(summary.line_pct > 74.99 && summary.line_pct < 75.01, true);

        alloc.free(disjoint);

        // Source without trailing newline & out-of-bounds clamp
        const no_nl = "abc\ndef";
        const clamped: [1]ByteRange = .{
            ByteRange{ start: 0, end: 100 },
        };
        const s2 = CoverageEngine.summarizeBytesAndLines(no_nl, &clamped);
        expect_eq(s2.total_bytes, 7 as usize);
        expect_eq(s2.covered_bytes, 7 as usize);
        expect_eq(s2.total_lines, 2 as usize);
        expect_eq(s2.covered_lines, 2 as usize);
        expect_eq(s2.byte_pct > 99.99 && s2.byte_pct <= 100.01, true);
        expect_eq(s2.line_pct > 99.99 && s2.line_pct <= 100.01, true);

        // Empty source returns zero summary
        const s3 = CoverageEngine.summarizeBytesAndLines("", &clamped);
        expect_eq(s3.total_bytes, 0 as usize);
        expect_eq(s3.total_lines, 0 as usize);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn testFormatLcovMultiEntry()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        const src1 = "const a = 1;\nconst b = 2;\nconst c = 3;\n";
        const r1_nested: [2]CoverageRange = .{
            CoverageRange{ start_offset: 0, end_offset: src1.len, count: 1 },
            CoverageRange{ start_offset: 13, end_offset: 26, count: 0 },
        };
        const r1 = CoverageEngine.convertToDisjointRanges(alloc, &r1_nested)?;

        const src2 = "return 42;";
        const r2: [1]ByteRange = .{
            ByteRange{ start: 0, end: src2.len },
        };

        const entries: [2]ScriptCoverageEntry = .{
            ScriptCoverageEntry{
                url: "src/alpha.cp",
                source_text: src1,
                ranges: r1,
            },
            ScriptCoverageEntry{
                url: "src/beta.cp",
                source_text: src2,
                ranges: &r2,
            },
        };

        const lcov = CoverageEngine.formatLcov(alloc, &entries)?;

        const expected =
            "TN:\n" ++
            "SF:src/alpha.cp\n" ++
            "DA:1,1\n" ++
            "DA:2,0\n" ++
            "DA:3,1\n" ++
            "LF:3\n" ++
            "LH:2\n" ++
            "end_of_record\n" ++
            "TN:\n" ++
            "SF:src/beta.cp\n" ++
            "DA:1,1\n" ++
            "LF:1\n" ++
            "LH:1\n" ++
            "end_of_record\n";

        expect_eq(std.mem.eql(u8, lcov, expected), true);

        alloc.free(lcov);
        alloc.free(r1);
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn main() {
    test("1. CoverageEngine Disjoint Scanline: Nested Hole Carving & Adjacent Merge", () => {
        testNestedHoleCarvingAndAdjacentMerge() catch |e| {
            std.debug.print("Scanline test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
    test("2. CoverageEngine Byte & Line Summary Statistics", () => {
        testSummarizeBytesAndLines() catch |e| {
            std.debug.print("Summary test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
    test("3. CoverageEngine LCOV Report Formatter", () => {
        testFormatLcovMultiEntry() catch |e| {
            std.debug.print("LCOV test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
}
