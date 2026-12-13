// Type definitions for CP

import { TestCase, TestFnInfo, splitTopLevelArgs } from "./test_case.cp";
import { expandMatrixVariable, freeCartesianProduct, freeExpandedVariable, multiCartesianProduct } from "./test_matrix.cp";
export fn renderSingleTestCase(allocator: std.mem.Allocator, raw_attr_args: &[]u8, fn_info: TestFnInfo, test_number: usize): ![]u8;
export fn renderTestMatrix(allocator: std.mem.Allocator, raw_matrix_args: &[]u8, fn_info: TestFnInfo): ![]u8;
