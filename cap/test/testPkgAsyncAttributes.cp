const std = @import("std");
import * as aa from "../../packages/async-attributes/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    const main_decl = aa.AsyncFnDecl.init("", true, "main", "", "std::io::Result<()>", "{ Ok(()) }");
    const m_code = try aa.expandMain(allocator, main_decl);
    defer allocator.free(m_code);
    if (std.mem.indexOf(u8, m_code, "async_std::task::block_on(async {") == null) return error.BadMain;

    const test_decl = aa.AsyncFnDecl.init("", true, "my_test", "", "", "{ assert_eq!(2, 2); }");
    const t_code = try aa.expandTest(allocator, test_decl);
    defer allocator.free(t_code);
    if (std.mem.indexOf(u8, t_code, "#[::core::prelude::v1::test]") == null) return error.BadTest;

    const bench_decl = aa.AsyncFnDecl.init("", true, "bench_1", "", "", "{ work().await; }");
    const b_code = try aa.expandBench(allocator, bench_decl);
    defer allocator.free(b_code);
    if (std.mem.indexOf(u8, b_code, "fn bench_1(b: &mut test::Bencher)") == null) return error.BadBench;
}
