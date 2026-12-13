// cap/test/testPkgCxx.cp — Comprehensive tests for cxx package
import { test, expect } from "cap:test";
import {
    CxxString,
    CxxVector,
    UniquePtr,
    SharedPtrArena,
    SharedPtr,
    WeakPtr,
    CxxException,
    CxxResult,
    UnwindGuard,
    RustStr,
    RustString,
    RustVec,
    ExternTypeEntry,
    ExternTypeRegistry,
    CxxTypeId,
    verifyExternTypeLayout,
    standardRuntimeSymbols,
    decodeUtf16ToRustString,
    BridgeModule,
    BridgeInclude,
    SharedStructSpec,
    SharedEnumSpec,
    BridgeFnSpec,
    BridgeLang,
    generateBridgeCpp,
    isValidUtf8,
} from "cxx";

test("cxx: CxxString UTF-8, lossy decoding, mutation, and NUL termination", () => {
    let s = CxxString.fromStr("hello");
    defer s.deinit();
    expect(s.len() == 5).toBe(true);
    expect(s.eqStr("hello")).toBe(true);
    expect(s.asBytesWithNul()[5] == 0).toBe(true);

    s.pushStr(", C++!");
    expect(s.eqStr("hello, C++!")).toBe(true);
    const res = s.toStr();
    expect(res.isOk()).toBe(true);

    // Non-UTF-8 byte sequence handling
    const bad_bytes: [4]u8 = [65, 0xFF, 0xFE, 66];
    let bad = CxxString.fromBytes(bad_bytes[0..4]);
    defer bad.deinit();
    expect(bad.isValidUtf8()).toBe(false);
    expect(bad.toStr().isErr()).toBe(true);
    let lossy = bad.toStringLossy();
    defer lossy.deinit();
    expect(isValidUtf8(lossy.asSlice())).toBe(true);
    expect(lossy.len == 8).toBe(true); // 'A' + 3 + 3 + 'B'
});

test("cxx: CxxVector push/pop/iter/reverse and UniquePtr ownership", () => {
    let vec = CxxVector<i32>.new();
    defer vec.deinit();
    vec.push(10);
    vec.push(20);
    vec.push(30);
    expect(vec.len() == 3).toBe(true);
    expect(vec.first() == 10).toBe(true);
    expect(vec.last() == 30).toBe(true);

    vec.reverse();
    let it = vec.iter();
    expect(it.next() == 30).toBe(true);
    expect(it.next() == 20).toBe(true);
    expect(it.next() == 10).toBe(true);
    expect(it.next() == null).toBe(true);

    let p1 = UniquePtr<i64>.new(42);
    let p2 = UniquePtr<i64>.nullPtr();
    expect(p1.isNonNull()).toBe(true);
    expect(p2.isNull()).toBe(true);
    p2.moveFrom(*p1);
    expect(p1.isNull()).toBe(true);
    expect(p2.asRef() == 42).toBe(true);
    expect(p2.release() == 42).toBe(true);
    expect(p2.isNull()).toBe(true);
});

test("cxx: SharedPtr / WeakPtr reference counting and expiration", () => {
    let arena = SharedPtrArena<i64>.new();
    defer arena.deinit();

    let sp1 = arena.makeShared(777);
    expect(arena.strongCount(sp1) == 1).toBe(true);
    expect(arena.get(sp1) == 777).toBe(true);

    let sp2 = arena.cloneShared(sp1);
    expect(arena.strongCount(sp1) == 2).toBe(true);

    let wp = arena.downgrade(sp1);
    expect(arena.weakCount(sp1) == 1).toBe(true);
    expect(arena.isWeakExpired(wp)).toBe(false);

    let upgraded = arena.upgrade(wp);
    expect(upgraded.isNonNull()).toBe(true);
    expect(arena.strongCount(sp1) == 3).toBe(true);

    arena.dropShared(*upgraded);
    arena.dropShared(*sp2);
    arena.dropShared(*sp1);
    expect(arena.liveObjects() == 0).toBe(true);
    expect(arena.isWeakExpired(wp)).toBe(true);
    const failed_up = arena.upgrade(wp);
    expect(failed_up.isNull()).toBe(true);
    arena.dropWeak(*wp);
});

test("cxx: CxxException, ExternTypeRegistry, UTF-16 bridge, and C++ codegen", () => {
    let r_err = CxxResult<i32>.errMsg("std::runtime_error: boom");
    defer r_err.deinit();
    expect(r_err.isErr()).toBe(true);
    expect(r_err.errorMessage() == "std::runtime_error: boom").toBe(true);
    expect(r_err.unwrapOr(99) == 99).toBe(true);

    let reg = ExternTypeRegistry.new();
    defer reg.deinit();
    const entry = ExternTypeEntry.trivial("org::demo::Point", 16, 8);
    expect(reg.register(entry)).toBe(true);
    expect(reg.register(entry)).toBe(false);
    const check = verifyExternTypeLayout(entry, 16, 8);
    expect(check.passed).toBe(true);

    // UTF-16 "Hi" -> RustString
    const u16s: [2]u16 = [72, 105];
    const rs_opt = decodeUtf16ToRustString(u16s[0..2], false);
    expect(rs_opt != null).toBe(true);
    if (rs := rs_opt) {
        expect(rs.asStr() == "Hi").toBe(true);
        let mut_rs = RustString.fromStr(rs.asStr());
        mut_rs.deinit();
    }

    // BridgeModule + C++ header/source generation
    let m = BridgeModule.new("blobstore", "org::blobstore");
    defer m.deinit();
    m.addInclude(BridgeInclude.quoted("blobstore/include/blobstore.h"));
    let st = SharedStructSpec.new("BlobMetadata", "org::blobstore");
    st.addField("size", "usize", "size_t");
    m.addSharedStruct(st);
    let en = SharedEnumSpec.new("Status", "org::blobstore", "u8", "uint8_t");
    en.addVariant("Ok", 0);
    en.addVariant("Err", 1);
    m.addSharedEnum(en);
    let fn_spec = BridgeFnSpec.new(BridgeLang.Rust, "next_chunk", "u64", "uint64_t");
    fn_spec.addParam("id", "u64", "uint64_t");
    m.addFunction(fn_spec);

    let errs = m.validate();
    defer errs.deinit();
    expect(errs.len == 0).toBe(true);

    let cpp = generateBridgeCpp(m);
    defer cpp.deinit();
    expect(cpp.header.contains("struct BlobMetadata final")).toBe(true);
    expect(cpp.header.contains("enum class Status : uint8_t")).toBe(true);
    expect(cpp.source.contains("cxxbridge1$blobstore$next_chunk")).toBe(true);

    let syms = standardRuntimeSymbols();
    defer syms.deinit();
    expect(syms.len >= 20).toBe(true);
});
