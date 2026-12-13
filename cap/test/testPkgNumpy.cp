// cap/test/testPkgNumpy.cp — Comprehensive test suite for packages/numpy (crates.io/numpy@0.30.0)

const std = @import("std");
import {
    NPY_ABI_VERSION,
    NpyOrder,
    NpyTypes,
    NpyCasting,
    NpySearchSide,
    NpyComplex128,
    PyArrayFlags,
    PyArrayDescr,
    npyCanCast,
    npyPromoteTypes,
    DType,
    ByteOrder,
    parseDType,
    StructuredDType,
    BorrowKey,
    SharedBorrowTable,
    TimeUnit,
    Timedelta64,
    Datetime64,
    FixedString,
    FixedUnicode,
    Shape,
    SliceSpec,
    UntypedArray,
    NdArrayF64,
    NdArrayI64,
    NdArrayF32,
    NdArrayComplex128,
    dot1D,
    matmul2D,
    einsum,
    solveLinear,
    cholesky2D,
    normL2,
    BitGenerator,
    RandomGenerator,
    histogram1D,
    corrcoef1D,
    polyfitLinear,
    serializeNpyF64,
    deserializeNpyF64,
    luDecompose,
    qrDecompose,
    invNxN,
    eighSymmetric,
    hilbert,
} from "../../packages/numpy/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn approxEq(a: f64, b: f64, eps: f64): bool {
    return @abs(a - b) <= eps;
}

fn main() !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // 1. NPY ABI & DType
    assertTrue(NPY_ABI_VERSION == 0x01000009, "NPY_ABI_VERSION");
    assertTrue(npyCanCast(NpyTypes.NpyInt, NpyTypes.NpyDouble, NpyCasting.SafeCasting), "i32 -> f64 safe");
    assertTrue(!npyCanCast(NpyTypes.NpyDouble, NpyTypes.NpyInt, NpyCasting.SafeCasting), "f64 -> i32 unsafe");
    assertTrue(npyPromoteTypes(NpyTypes.NpyInt, NpyTypes.NpyFloat) == NpyTypes.NpyDouble, "i32 + f32 -> f64");

    const dt_f64 = parseDType("<f8");
    assertTrue(dt_f64 != null && dt_f64.?.itemsize == 8 && dt_f64.?.byteorder == ByteOrder.Little, "parseDType <f8");
    const dt_m = parseDType("M8[ns]");
    assertTrue(dt_m != null && dt_m.?.itemsize == 8, "parseDType M8[ns]");
    let sdt = StructuredDType.init(true);
    assertTrue(sdt.addField("x", DType.int8()), "addField x");
    assertTrue(sdt.addField("y", DType.float64()), "addField y");
    assertTrue(sdt.itemsize == 16, "aligned struct itemsize == 16");

    // 2. Runtime Borrow Checker
    let tbl = SharedBorrowTable.init();
    const key_a = BorrowKey.init(0x1000, 64, 8, 8, 0x1000);
    const key_b = BorrowKey.init(0x2000, 64, 8, 8, 0x2000);
    const g1 = tbl.acquireShared(key_a);
    assertTrue(g1.ok, "acquireShared 1");
    const g2 = tbl.acquireShared(key_a);
    assertTrue(g2.ok, "acquireShared 2");
    const g_fail = tbl.acquireExclusive(key_a, true);
    assertTrue(!g_fail.ok, "exclusive blocked while shared");
    const g_b = tbl.acquireExclusive(key_b, true);
    assertTrue(g_b.ok, "disjoint exclusive ok");
    assertTrue(tbl.release(g1.guard), "release g1");
    assertTrue(tbl.release(g2.guard), "release g2");
    const g_ok = tbl.acquireExclusive(key_a, true);
    assertTrue(g_ok.ok, "exclusive ok after shared released");
    assertTrue(tbl.release(g_ok.guard), "release g_ok");
    assertTrue(tbl.release(g_b.guard), "release g_b");

    // 3. Datetime64, Timedelta64, FixedString, FixedUnicode
    const dt1 = Datetime64.fromYmd(2026, 12, 13);
    const cal = dt1.toCalendar();
    assertTrue(cal != null && cal.?.year == 2026 && cal.?.month == 12 && cal.?.day == 13, "Datetime64 calendar roundtrip");
    const td = Timedelta64.fromSeconds(3600);
    const td_ms = td.toUnit(TimeUnit.Milliseconds);
    assertTrue(td_ms != null && td_ms.?.value == 3600000, "Timedelta64 s -> ms");
    const fs = FixedString.fromSlice("numpy", 16);
    assertTrue(std.mem.eql(u8, fs.asBytes(), "numpy"), "FixedString");
    const fu = FixedUnicode.fromUtf8("CP-λ", 16);
    let u8_buf: [32]u8 = std.mem.zeroes([32]u8);
    assertTrue(std.mem.eql(u8, fu.toUtf8(u8_buf[0..]), "CP-λ"), "FixedUnicode UTF-8 roundtrip");

    // 4. UntypedArray
    let ua = try UntypedArray.zeros(alloc, Shape.d2(2, 3), DType.float32(), NpyOrder.COrder);
    defer ua.deinit();
    let idx2: [2]usize = std.mem.zeroes([2]usize);
    idx2[0] = 1;
    idx2[1] = 2;
    try ua.writeF64(idx2[0..], 42.5);
    const read_v = try ua.readF64(idx2[0..]);
    assertTrue(approxEq(read_v, 42.5, 1e-5), "UntypedArray write/read f32");

    // 5. NdArrayF64 + Broadcasting + Slicing + Stats
    let a = try NdArrayF64.arange(alloc, 1.0, 7.0, 1.0);
    defer a.deinit();
    assertTrue(a.size() == 6 && approxEq(a.sum(), 21.0, 1e-9), "arange & sum");
    let reshape_dims: [2]isize = std.mem.zeroes([2]isize);
    reshape_dims[0] = 2;
    reshape_dims[1] = 3;
    try a.reshape(reshape_dims[0..]);
    let bias = try NdArrayF64.full(alloc, Shape.d1(3), 10.0);
    defer bias.deinit();
    let added = try a.add(alloc, bias);
    defer added.deinit();
    const added_12 = try added.get2D(1, 2);
    assertTrue(approxEq(added_12, 16.0, 1e-9), "broadcast add (2,3) + (3,)");

    // 6. NdArrayI64 & bincount
    let iv = try NdArrayI64.arange(alloc, 0, 5, 1);
    defer iv.deinit();
    assertTrue(iv.sum() == 10, "NdArrayI64 sum");
    let bc = try iv.bincount(alloc, 5);
    defer bc.deinit();
    assertTrue(bc.data[3] == 1, "bincount");

    // 7. NdArrayF32 softmax & NdArrayComplex128 DFT/IDFT
    let logits = try NdArrayF32.ones(alloc, Shape.d1(4));
    defer logits.deinit();
    let probs = try logits.softmax1D(alloc);
    defer probs.deinit();
    assertTrue(@abs(probs.data[0] - 0.25) < 1e-5, "softmax uniform");

    let sig_arr = try NdArrayF64.arange(alloc, 1.0, 5.0, 1.0);
    defer sig_arr.deinit();
    let cx = try NdArrayComplex128.fromReal(alloc, sig_arr.data, Shape.d1(4));
    defer cx.deinit();
    let spec = try cx.dft1D(alloc);
    defer spec.deinit();
    let recon = try spec.idft1D(alloc);
    defer recon.deinit();
    assertTrue(approxEq(recon.data[2].real, 3.0, 1e-9), "DFT/IDFT roundtrip");

    // 8. Sum products, Einsum, Linear Solver, LU, QR, Inverse, Eigen
    let m2 = try NdArrayF64.zeros(alloc, Shape.d2(2, 2));
    defer m2.deinit();
    try m2.set2D(0, 0, 4.0);
    try m2.set2D(0, 1, 2.0);
    try m2.set2D(1, 0, 2.0);
    try m2.set2D(1, 1, 3.0);
    let rhs = try NdArrayF64.zeros(alloc, Shape.d1(2));
    defer rhs.deinit();
    try rhs.set1D(0, 10.0);
    try rhs.set1D(1, 8.0);
    let sol = try solveLinear(alloc, m2, rhs);
    defer sol.deinit();
    assertTrue(approxEq(sol.data[0], 1.75, 1e-9) && approxEq(sol.data[1], 1.5, 1e-9), "solveLinear");

    let chol = try cholesky2D(alloc, m2);
    defer chol.deinit();
    assertTrue(approxEq(chol.data[0], 2.0, 1e-9), "cholesky L[0,0]==2");

    let ein = try einsum(alloc, "ij,jk->ik", m2, m2);
    defer ein.deinit();
    const ein_00 = try ein.get2D(0, 0);
    assertTrue(approxEq(ein_00, 20.0, 1e-9), "einsum matmul");

    let lu = try luDecompose(alloc, m2);
    defer lu.deinit();
    assertTrue(approxEq(lu.determinant(), 8.0, 1e-9), "LU det == 8");

    let qr = try qrDecompose(alloc, m2);
    defer qr.deinit();
    let qr_prod = try matmul2D(alloc, qr.q, qr.r);
    defer qr_prod.deinit();
    assertTrue(qr_prod.allClose(m2, 1e-9, 1e-9), "QR reconstruction");

    let inv = try invNxN(alloc, m2);
    defer inv.deinit();
    let id_chk = try matmul2D(alloc, m2, inv);
    defer id_chk.deinit();
    let eye2 = try NdArrayF64.identity(alloc, 2);
    defer eye2.deinit();
    assertTrue(id_chk.allClose(eye2, 1e-9, 1e-9), "invNxN * A == I");

    let eig = try eighSymmetric(alloc, m2, 100);
    defer eig.deinit();
    assertTrue(approxEq(eig.eigenvalues.sum(), 7.0, 1e-9), "eigenvalue trace == 7");

    // 9. .npy Serialization roundtrip & RandomGenerator
    const npy_bytes = try serializeNpyF64(alloc, m2);
    defer alloc.free(npy_bytes);
    let loaded = try deserializeNpyF64(alloc, npy_bytes);
    defer loaded.deinit();
    assertTrue(loaded.allClose(m2, 1e-12, 1e-12), ".npy serialize/deserialize roundtrip");

    let rng = RandomGenerator.defaultRng(12345);
    let r_arr = try rng.randomArray(alloc, Shape.d1(16));
    defer r_arr.deinit();
    assertTrue(r_arr.data[0] >= 0.0 && r_arr.data[0] < 1.0, "PCG64 randomArray in [0,1)");
    let sfc_rng = RandomGenerator.fromBitGenerator(BitGenerator.sfc64(999));
    const g_val = sfc_rng.normal(10.0, 2.0);
    assertTrue(g_val > -100.0 && g_val < 120.0, "SFC64 normal");

    let hist = try histogram1D(alloc, sig_arr, 2);
    defer hist.deinit();
    assertTrue(hist.counts.sum() == 4, "histogram1D total count");

    const fit = try polyfitLinear(sig_arr, sig_arr);
    assertTrue(approxEq(fit.slope, 1.0, 1e-9) && approxEq(fit.intercept, 0.0, 1e-9), "polyfitLinear y=x");
    const corr = try corrcoef1D(sig_arr, sig_arr);
    assertTrue(approxEq(corr, 1.0, 1e-9), "corrcoef1D == 1");

    std.debug.print("testPkgNumpy: ALL PASSED\n", .{});
}
