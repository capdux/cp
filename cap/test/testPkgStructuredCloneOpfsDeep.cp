// Origin: Pure-CP Package Deep Test Suite (@cap/structured-clone & @cap/opfs) | Created: 2026-12-03
// Comprehensive verification for:
//   1. @cap/structured-clone: all primitive & compound types, TypedArrays/DataView,
//      cyclic & shared references, Transferables + detach detection, DataCloneError & wire errors
//   2. @cap/opfs: origin isolation & path traversal defense, DirectoryHandle, FileHandle,
//      WritableFileStream atomic staging/commit/abort, SyncAccessHandle exclusive locking & I/O,
//      StorageQuota & usage tracking

import std from "std";
import { test, expect_eq, expect_true } from "cap:test";

import {
    StructuredCloneError,
    TypedArrayKind,
    CloneValueKind,
    CloneGraph,
    StructuredCloneBytes,
    SerializedScriptValue,
    structuredSerialize,
    structuredDeserialize,
    structuredClone,
} from "../../packages/structured-clone/src/index.cp";

import {
    OpfsError,
    EntryKind,
    WritableMode,
    SyncAccessMode,
    GetHandleOptions,
    RemoveOptions,
    CreateWritableOptions,
    CreateSyncAccessOptions,
    freeEntries,
    freeStringSlice,
    validateName,
    sanitizeOriginKey,
    OpfsStorage,
} from "../../packages/opfs/src/index.cp";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn expectSerializeError(
    alloc: std.mem.Allocator,
    graph: *CloneGraph,
    root_id: u32,
    transfer_list: []const u32,
    expected: StructuredCloneError,
): bool {
    let res = structuredSerialize(alloc, graph, root_id, transfer_list) catch |e| {
        return e == expected;
    };
    res.deinit();
    return false;
}

fn expectDeserializeError(
    alloc: std.mem.Allocator,
    payload: *const StructuredCloneBytes,
    expected: StructuredCloneError,
): bool {
    let res = structuredDeserialize(alloc, payload) catch |e| {
        return e == expected;
    };
    res.deinit();
    return false;
}

// ============================================================================
// Test 1: @cap/structured-clone Primitives, BigInt, Date, RegExp, Error, Blob, File
// ============================================================================
test("structured-clone: primitives, BigInt, Date, RegExp, Error, Blob, File roundtrip", () => {
    const alloc = std.heap.page_allocator;
    let g = CloneGraph.init(alloc);
    defer g.deinit();

    const root = g.addObject() catch unreachable;
    const n_undef = g.addUndefined() catch unreachable;
    const n_null = g.addNull() catch unreachable;
    const n_true = g.addBool(true) catch unreachable;
    const n_false = g.addBool(false) catch unreachable;
    const n_i32 = g.addInt32(-2147483647) catch unreachable;
    const n_f64 = g.addFloat64(3.141592653589793) catch unreachable;
    const n_nan = g.addFloat64(std.math.nan(f64)) catch unreachable;
    const n_inf = g.addFloat64(std.math.inf(f64)) catch unreachable;
    const n_bi_neg = g.addBigIntI64(-9007199254740993) catch unreachable;
    // 128-bit positive BigInt: 0x0102030405060708090a0b0c0d0e0f10 (little-endian)
    const big_mag: [16]u8 = [0x10, 0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x09, 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01];
    const n_bi_128 = g.addBigInt(false, big_mag[0..]) catch unreachable;
    const n_str = g.addString("Hello CP 世界 🚀") catch unreachable;
    const n_date = g.addDate(1733200000123.0) catch unreachable;
    const n_re = g.addRegExp("^cap_[0-9]+$", "gim") catch unreachable;
    const n_err = g.addError("TypeError", "invalid operand", "at main.cp:42") catch unreachable;
    const n_blob = g.addBlob("application/octet-stream", 4, "\xDE\xAD\xBE\xEF") catch unreachable;
    const n_file = g.addFile("report.txt", "text/plain", 11, 1733200000000, "hello world") catch unreachable;

    g.objectSet(root, "u", n_undef) catch unreachable;
    g.objectSet(root, "n", n_null) catch unreachable;
    g.objectSet(root, "bt", n_true) catch unreachable;
    g.objectSet(root, "bf", n_false) catch unreachable;
    g.objectSet(root, "i", n_i32) catch unreachable;
    g.objectSet(root, "f", n_f64) catch unreachable;
    g.objectSet(root, "nan", n_nan) catch unreachable;
    g.objectSet(root, "inf", n_inf) catch unreachable;
    g.objectSet(root, "bi_neg", n_bi_neg) catch unreachable;
    g.objectSet(root, "bi_128", n_bi_128) catch unreachable;
    g.objectSet(root, "s", n_str) catch unreachable;
    g.objectSet(root, "d", n_date) catch unreachable;
    g.objectSet(root, "re", n_re) catch unreachable;
    g.objectSet(root, "err", n_err) catch unreachable;
    g.objectSet(root, "blob", n_blob) catch unreachable;
    g.objectSet(root, "file", n_file) catch unreachable;

    const empty_transfers: [0]u32 = [];
    let payload = structuredSerialize(alloc, &g, root, empty_transfers[0..]) catch unreachable;
    expect_true(payload.wire_bytes.len > 8);
    expect_true(strEq(payload.wire_bytes[0..4], "CPSC"));

    let ssv = SerializedScriptValue.fromPayload(42, payload);
    defer ssv.deinit();
    expect_true(ssv.equals(&ssv));
    expect_true(ssv.bytes().len > 8);

    let decoded = structuredDeserialize(alloc, &ssv.payload) catch unreachable;
    defer decoded.deinit();

    const rnode = decoded.graph.getNode(decoded.root) catch unreachable;
    expect_true(rnode.kind == CloneValueKind.Object);
    expect_eq(rnode.obj_props.items.len, @as(usize, 16));

    expect_true((decoded.graph.getNode(rnode.getProperty("u").?) catch unreachable).kind == CloneValueKind.Undefined);
    expect_true((decoded.graph.getNode(rnode.getProperty("n").?) catch unreachable).kind == CloneValueKind.Null);
    expect_true((decoded.graph.getNode(rnode.getProperty("bt").?) catch unreachable).bool_val == true);
    expect_true((decoded.graph.getNode(rnode.getProperty("bf").?) catch unreachable).bool_val == false);
    expect_eq((decoded.graph.getNode(rnode.getProperty("i").?) catch unreachable).i32_val, @as(i32, -2147483647));
    expect_true((decoded.graph.getNode(rnode.getProperty("f").?) catch unreachable).f64_val == 3.141592653589793);
    expect_true(std.math.isNan((decoded.graph.getNode(rnode.getProperty("nan").?) catch unreachable).f64_val));
    expect_true(std.math.isInf((decoded.graph.getNode(rnode.getProperty("inf").?) catch unreachable).f64_val));

    const dec_bi_neg = decoded.graph.getNode(rnode.getProperty("bi_neg").?) catch unreachable;
    expect_eq(dec_bi_neg.toBigIntI64(), @as(i64, -9007199254740993));
    const dec_bi_128 = decoded.graph.getNode(rnode.getProperty("bi_128").?) catch unreachable;
    expect_true(!dec_bi_128.bigint_negative);
    expect_true(strEq(dec_bi_128.bytes, big_mag[0..]));

    expect_true(strEq((decoded.graph.getNode(rnode.getProperty("s").?) catch unreachable).bytes, "Hello CP 世界 🚀"));
    expect_true((decoded.graph.getNode(rnode.getProperty("d").?) catch unreachable).f64_val == 1733200000123.0);

    const dec_re = decoded.graph.getNode(rnode.getProperty("re").?) catch unreachable;
    expect_true(strEq(dec_re.bytes, "^cap_[0-9]+$"));
    expect_true(strEq(dec_re.aux_bytes, "gim"));

    const dec_err = decoded.graph.getNode(rnode.getProperty("err").?) catch unreachable;
    expect_true(strEq(dec_err.bytes, "TypeError"));
    expect_true(strEq(dec_err.aux_bytes, "invalid operand"));
    expect_true(strEq(dec_err.extra_bytes, "at main.cp:42"));

    const dec_blob = decoded.graph.getNode(rnode.getProperty("blob").?) catch unreachable;
    expect_eq(dec_blob.logical_size, @as(u64, 4));
    expect_true(strEq(dec_blob.aux_bytes, "application/octet-stream"));
    expect_true(strEq(dec_blob.bytes, "\xDE\xAD\xBE\xEF"));

    const dec_file = decoded.graph.getNode(rnode.getProperty("file").?) catch unreachable;
    expect_eq(dec_file.logical_size, @as(u64, 11));
    expect_eq(dec_file.timestamp_ms, @as(i64, 1733200000000));
    expect_true(strEq(dec_file.extra_bytes, "report.txt"));
    expect_true(strEq(dec_file.aux_bytes, "text/plain"));
    expect_true(strEq(dec_file.bytes, "hello world"));
});

// ============================================================================
// Test 2: @cap/structured-clone All 9 TypedArrays, DataView & Shared ArrayBuffer
// ============================================================================
test("structured-clone: all 9 TypedArray kinds, DataView, and shared buffer identity", () => {
    const alloc = std.heap.page_allocator;
    let g = CloneGraph.init(alloc);
    defer g.deinit();

    let raw: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        raw[i] = @intCast(i * 3);
    }
    const ab = g.addArrayBuffer(raw[0..]) catch unreachable;

    const arr = g.addArray() catch unreachable;
    const kinds: [9]TypedArrayKind = [
        TypedArrayKind.Int8,
        TypedArrayKind.Uint8,
        TypedArrayKind.Uint8Clamped,
        TypedArrayKind.Int16,
        TypedArrayKind.Uint16,
        TypedArrayKind.Int32,
        TypedArrayKind.Uint32,
        TypedArrayKind.Float32,
        TypedArrayKind.Float64,
    ];
    let k: usize = 0;
    while (k < 9) : (k += 1) {
        const es = kinds[k].elementSize();
        const ta = g.addTypedArray(kinds[k], ab, es, es * 2) catch unreachable;
        g.arrayPush(arr, ta) catch unreachable;
    }
    const dv = g.addDataView(ab, 4, 12) catch unreachable;
    g.arrayPush(arr, dv) catch unreachable;

    const empty_transfers: [0]u32 = [];
    let cloned = structuredClone(alloc, &g, arr, empty_transfers[0..]) catch unreachable;
    defer cloned.deinit();

    const dec_arr = cloned.graph.getNode(cloned.root) catch unreachable;
    expect_eq(dec_arr.list_items.items.len, @as(usize, 10));

    // Verify all 9 TypedArrays + DataView share the exact same deserialized ArrayBuffer node!
    const first_ta = cloned.graph.getNode(dec_arr.list_items.items[0]) catch unreachable;
    const shared_buf_id = first_ta.buffer_node;
    const shared_buf = cloned.graph.getNode(shared_buf_id) catch unreachable;
    expect_true(shared_buf.kind == CloneValueKind.ArrayBuffer);
    expect_true(strEq(shared_buf.bytes, raw[0..]));

    let j: usize = 0;
    while (j < 9) : (j += 1) {
        const ta = cloned.graph.getNode(dec_arr.list_items.items[j]) catch unreachable;
        expect_true(ta.kind == CloneValueKind.TypedArray);
        expect_true(ta.typed_array_kind == kinds[j]);
        expect_eq(ta.buffer_node, shared_buf_id);
        expect_eq(ta.byte_offset, kinds[j].elementSize());
        expect_eq(ta.byte_length, kinds[j].elementSize() * 2);
    }

    const dec_dv = cloned.graph.getNode(dec_arr.list_items.items[9]) catch unreachable;
    expect_true(dec_dv.kind == CloneValueKind.DataView);
    expect_eq(dec_dv.buffer_node, shared_buf_id);
    expect_eq(dec_dv.byte_offset, @as(usize, 4));
    expect_eq(dec_dv.byte_length, @as(usize, 12));
});

// ============================================================================
// Test 3: @cap/structured-clone Cyclic & Shared References (Object, Array, Map, Set)
// ============================================================================
test("structured-clone: cyclic references, mutual cycles, and diamond shared references", () => {
    const alloc = std.heap.page_allocator;
    let g = CloneGraph.init(alloc);
    defer g.deinit();

    const root = g.addObject() catch unreachable;
    const shared = g.addObject() catch unreachable;
    const tag_str = g.addString("diamond") catch unreachable;
    g.objectSet(shared, "tag", tag_str) catch unreachable;

    // Self cycle on root
    g.objectSet(root, "self", root) catch unreachable;
    // Diamond shared reference
    g.objectSet(root, "left", shared) catch unreachable;
    g.objectSet(root, "right", shared) catch unreachable;

    // Mutual cycle: nodeA <-> nodeB
    const node_a = g.addObject() catch unreachable;
    const node_b = g.addObject() catch unreachable;
    g.objectSet(node_a, "b", node_b) catch unreachable;
    g.objectSet(node_b, "a", node_a) catch unreachable;
    g.objectSet(root, "cycleA", node_a) catch unreachable;

    // Self-referential Array
    const cyc_arr = g.addArray() catch unreachable;
    g.arrayPush(cyc_arr, cyc_arr) catch unreachable;
    g.arrayPush(cyc_arr, shared) catch unreachable;
    g.objectSet(root, "arr", cyc_arr) catch unreachable;

    // Self-referential Map & Set
    const cyc_map = g.addMap() catch unreachable;
    g.mapSet(cyc_map, cyc_map, shared) catch unreachable;
    g.mapSet(cyc_map, shared, root) catch unreachable;
    g.objectSet(root, "map", cyc_map) catch unreachable;

    const cyc_set = g.addSet() catch unreachable;
    g.setAdd(cyc_set, cyc_set) catch unreachable;
    g.setAdd(cyc_set, shared) catch unreachable;
    g.objectSet(root, "set", cyc_set) catch unreachable;

    const empty_transfers: [0]u32 = [];
    let cloned = structuredClone(alloc, &g, root, empty_transfers[0..]) catch unreachable;
    defer cloned.deinit();

    const r = cloned.graph.getNode(cloned.root) catch unreachable;
    expect_eq(r.getProperty("self").?, cloned.root);

    const dec_left = r.getProperty("left").?;
    const dec_right = r.getProperty("right").?;
    expect_eq(dec_left, dec_right);

    const dec_a_id = r.getProperty("cycleA").?;
    const dec_a = cloned.graph.getNode(dec_a_id) catch unreachable;
    const dec_b_id = dec_a.getProperty("b").?;
    const dec_b = cloned.graph.getNode(dec_b_id) catch unreachable;
    expect_eq(dec_b.getProperty("a").?, dec_a_id);

    const dec_arr_id = r.getProperty("arr").?;
    const dec_arr = cloned.graph.getNode(dec_arr_id) catch unreachable;
    expect_eq(dec_arr.list_items.items[0], dec_arr_id);
    expect_eq(dec_arr.list_items.items[1], dec_left);

    const dec_map_id = r.getProperty("map").?;
    const dec_map = cloned.graph.getNode(dec_map_id) catch unreachable;
    expect_eq(dec_map.map_entries.items.len, @as(usize, 2));
    expect_eq(dec_map.map_entries.items[0].key_node, dec_map_id);
    expect_eq(dec_map.map_entries.items[0].value_node, dec_left);
    expect_eq(dec_map.map_entries.items[1].key_node, dec_left);
    expect_eq(dec_map.map_entries.items[1].value_node, cloned.root);

    const dec_set_id = r.getProperty("set").?;
    const dec_set = cloned.graph.getNode(dec_set_id) catch unreachable;
    expect_eq(dec_set.list_items.items[0], dec_set_id);
    expect_eq(dec_set.list_items.items[1], dec_left);
});

// ============================================================================
// Test 4: @cap/structured-clone Transferables, Detached Detection & DataCloneError
// ============================================================================
test("structured-clone: transferables detach source, reject detached/duplicate/non-cloneable/corrupt wire", () => {
    const alloc = std.heap.page_allocator;
    let g = CloneGraph.init(alloc);
    defer g.deinit();

    const ab = g.addArrayBuffer("TRANSFER_PAYLOAD_12345") catch unreachable;
    const view = g.addTypedArray(TypedArrayKind.Uint8, ab, 0, 22) catch unreachable;
    const root = g.addObject() catch unreachable;
    g.objectSet(root, "view", view) catch unreachable;

    // Duplicate transfer list -> DuplicateTransfer
    const dup_list: [2]u32 = [ab, ab];
    expect_true(expectSerializeError(alloc, &g, root, dup_list[0..], StructuredCloneError.DuplicateTransfer));
    expect_true(!(g.isDetached(ab) catch unreachable));

    // Transfer non-ArrayBuffer -> DataCloneError
    const bad_list: [1]u32 = [root];
    expect_true(expectSerializeError(alloc, &g, root, bad_list[0..], StructuredCloneError.DataCloneError));

    // Valid transfer: moves bytes into payload and detaches source buffer!
    const valid_list: [1]u32 = [ab];
    let payload = structuredSerialize(alloc, &g, root, valid_list[0..]) catch unreachable;
    defer payload.deinit();

    expect_eq(payload.transferred_array_buffers.items.len, @as(usize, 1));
    expect_true(strEq(payload.transferred_array_buffers.items[0].bytes, "TRANSFER_PAYLOAD_12345"));
    expect_true(g.isDetached(ab) catch unreachable);
    expect_true(g.isDetached(view) catch unreachable);

    // Deserialize transferred buffer
    let decoded = structuredDeserialize(alloc, &payload) catch unreachable;
    defer decoded.deinit();
    const dec_root = decoded.graph.getNode(decoded.root) catch unreachable;
    const dec_view = decoded.graph.getNode(dec_root.getProperty("view").?) catch unreachable;
    const dec_ab = decoded.graph.getNode(dec_view.buffer_node) catch unreachable;
    expect_true(!dec_ab.detached);
    expect_true(strEq(dec_ab.bytes, "TRANSFER_PAYLOAD_12345"));

    // Re-serializing detached buffer or view must fail with DetachedBufferError
    const empty_list: [0]u32 = [];
    expect_true(expectSerializeError(alloc, &g, ab, empty_list[0..], StructuredCloneError.DetachedBufferError));
    expect_true(expectSerializeError(alloc, &g, view, empty_list[0..], StructuredCloneError.DetachedBufferError));

    // NonCloneable object -> DataCloneError
    const fn_node = g.addNonCloneable("Function") catch unreachable;
    expect_true(expectSerializeError(alloc, &g, fn_node, empty_list[0..], StructuredCloneError.DataCloneError));

    // Corrupt wire format & unsupported version
    let bad_magic = StructuredCloneBytes.initEmpty(alloc);
    bad_magic.wire_bytes = alloc.dupe(u8, "BAD!0000") catch unreachable;
    defer bad_magic.deinit();
    expect_true(expectDeserializeError(alloc, &bad_magic, StructuredCloneError.InvalidWireFormat));

    let bad_ver = StructuredCloneBytes.initEmpty(alloc);
    const bad_ver_raw: [9]u8 = ['C', 'P', 'S', 'C', 99, 0, 0, 0, 0x01];
    bad_ver.wire_bytes = alloc.dupe(u8, bad_ver_raw[0..]) catch unreachable;
    defer bad_ver.deinit();
    expect_true(expectDeserializeError(alloc, &bad_ver, StructuredCloneError.UnsupportedVersion));
});

// ============================================================================
// Test 5: @cap/opfs Origin Isolation & Path Traversal Defense
// ============================================================================
test("opfs: origin isolation and strict path traversal defense", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_test_isolation";
    std.fs.deleteTreeAbsolute(base) catch {};
    defer std.fs.deleteTreeAbsolute(base) catch {};

    // Strict name validation rejects traversal & illegal characters
    const invalid_names: [8][]const u8 = [
        "",
        ".",
        "..",
        "a/b",
        "a\\b",
        "../secret",
        "bad\x00name",
        "ctrl\x07char",
    ];
    let i: usize = 0;
    while (i < invalid_names.len) : (i += 1) {
        let rejected = false;
        validateName(invalid_names[i]) catch |e| {
            rejected = (e == OpfsError.InvalidName);
        };
        expect_true(rejected);
    }

    // Malicious origin string is hashed into safe sandbox directory
    const evil_key = sanitizeOriginKey(alloc, "../../etc/passwd") catch unreachable;
    defer alloc.free(evil_key);
    expect_true(std.mem.startsWith(u8, evil_key, "origin_"));
    expect_true(std.mem.indexOfScalar(u8, evil_key, '/') == null);
    expect_true(std.mem.indexOfScalar(u8, evil_key, '.') == null);

    // Two origins are completely isolated
    let s_a = OpfsStorage.init(alloc, base, "https://alpha.example.com", 1024 * 1024) catch unreachable;
    defer s_a.deinit();
    let s_b = OpfsStorage.init(alloc, base, "https://beta.example.com", 1024 * 1024) catch unreachable;
    defer s_b.deinit();

    let root_a = s_a.getRoot();
    defer root_a.deinit();
    let root_b = s_b.getRoot();
    defer root_b.deinit();

    // Path traversal attempt via handle API must fail with InvalidName
    let trav_err = false;
    * = root_a.getFileHandle("../escape.txt", GetHandleOptions { create: true }) catch |e| {
        trav_err = (e == OpfsError.InvalidName);
        undefined;
    };
    expect_true(trav_err);

    // Create secret.txt in Origin A
    let fa = root_a.getFileHandle("secret.txt", GetHandleOptions { create: true }) catch unreachable;
    defer fa.deinit();
    let wa = fa.createWritable(CreateWritableOptions {}) catch unreachable;
    wa.write("alpha-only-data") catch unreachable;
    wa.close() catch unreachable;

    // Origin B cannot see Origin A's secret.txt
    let b_not_found = false;
    * = root_b.getFileHandle("secret.txt", GetHandleOptions { create: false }) catch |e| {
        b_not_found = (e == OpfsError.NotFoundError);
        undefined;
    };
    expect_true(b_not_found);
});

// ============================================================================
// Test 6: @cap/opfs DirectoryHandle (CRUD, resolve, entries/keys/values, TypeMismatch)
// ============================================================================
test("opfs: FileSystemDirectoryHandle CRUD, resolve, entries/keys/values, and recursive remove", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_test_dir";
    std.fs.deleteTreeAbsolute(base) catch {};
    defer std.fs.deleteTreeAbsolute(base) catch {};

    let st = OpfsStorage.init(alloc, base, "https://dir.example.com", 1024 * 1024) catch unreachable;
    defer st.deinit();
    let root = st.getRoot();
    defer root.deinit();

    let docs = root.getDirectoryHandle("docs", GetHandleOptions { create: true }) catch unreachable;
    defer docs.deinit();
    let sub = docs.getDirectoryHandle("2026", GetHandleOptions { create: true }) catch unreachable;
    defer sub.deinit();
    let f1 = sub.getFileHandle("notes.md", GetHandleOptions { create: true }) catch unreachable;
    defer f1.deinit();

    // TypeMismatch: opening directory as file
    let mismatch = false;
    * = root.getFileHandle("docs", GetHandleOptions { create: false }) catch |e| {
        mismatch = (e == OpfsError.TypeMismatchError);
        undefined;
    };
    expect_true(mismatch);

    // resolve() returns relative path components ["docs", "2026", "notes.md"]
    const rel = (root.resolve(alloc, &f1.path) catch unreachable).?;
    defer freeStringSlice(alloc, rel);
    expect_eq(rel.len, @as(usize, 3));
    expect_true(strEq(rel[0], "docs"));
    expect_true(strEq(rel[1], "2026"));
    expect_true(strEq(rel[2], "notes.md"));

    // Non-descendant resolve returns null
    const not_desc = sub.resolve(alloc, &root.path) catch unreachable;
    expect_true(not_desc == null);

    // entries(), keys(), values()
    let f_root = root.getFileHandle("readme.txt", GetHandleOptions { create: true }) catch unreachable;
    defer f_root.deinit();
    const ents = root.entries(alloc) catch unreachable;
    defer freeEntries(alloc, ents);
    expect_eq(ents.len, @as(usize, 2));

    const ks = root.keys(alloc) catch unreachable;
    defer freeStringSlice(alloc, ks);
    expect_eq(ks.len, @as(usize, 2));

    const vs = root.values(alloc) catch unreachable;
    defer alloc.free(vs);
    expect_eq(vs.len, @as(usize, 2));

    // Removing non-empty directory without recursive fails with DirectoryNotEmpty
    let non_empty_err = false;
    root.removeEntry("docs", RemoveOptions { recursive: false }) catch |e| {
        non_empty_err = (e == OpfsError.DirectoryNotEmpty);
    };
    expect_true(non_empty_err);

    // Recursive remove succeeds
    root.removeEntry("docs", RemoveOptions { recursive: true }) catch unreachable;
    const ents_after = root.entries(alloc) catch unreachable;
    defer freeEntries(alloc, ents_after);
    expect_eq(ents_after.len, @as(usize, 1));
});

// ============================================================================
// Test 7: @cap/opfs WritableFileStream Atomic Staging, Seek/Truncate, Abort & Modes
// ============================================================================
test("opfs: FileSystemWritableFileStream atomic commit, seek/truncate, keep_existing_data, abort", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_test_writable";
    std.fs.deleteTreeAbsolute(base) catch {};
    defer std.fs.deleteTreeAbsolute(base) catch {};

    let st = OpfsStorage.init(alloc, base, "https://write.example.com", 1024 * 1024) catch unreachable;
    defer st.deinit();
    let root = st.getRoot();
    defer root.deinit();

    let fh = root.getFileHandle("doc.bin", GetHandleOptions { create: true }) catch unreachable;
    defer fh.deinit();

    // Initial atomic write
    let w1 = fh.createWritable(CreateWritableOptions {}) catch unreachable;
    w1.write("HELLO_WORLD") catch unreachable;
    // Before close(), target file is still empty (atomic staging!)
    let snap_before = fh.getFile(alloc) catch unreachable;
    expect_eq(snap_before.bytes.len, @as(usize, 0));
    snap_before.deinit(alloc);

    w1.close() catch unreachable;
    let snap_after = fh.getFile(alloc) catch unreachable;
    expect_true(strEq(snap_after.bytes, "HELLO_WORLD"));
    snap_after.deinit(alloc);

    // keep_existing_data + seek + overwrite + truncate
    let w2 = fh.createWritable(CreateWritableOptions { keep_existing_data: true, mode: WritableMode.Exclusive }) catch unreachable;
    // While Exclusive writable is active, another writable is rejected
    let excl_conflict = false;
    * = fh.createWritable(CreateWritableOptions {}) catch |e| {
        excl_conflict = (e == OpfsError.NoModificationAllowedError);
        undefined;
    };
    expect_true(excl_conflict);

    w2.seek(6) catch unreachable;
    w2.write("OPFS!") catch unreachable;
    w2.truncate(10) catch unreachable; // "HELLO_OPFS"
    w2.close() catch unreachable;

    let snap2 = fh.getFile(alloc) catch unreachable;
    expect_true(strEq(snap2.bytes, "HELLO_OPFS"));
    snap2.deinit(alloc);

    // Abort leaves target file untouched
    let w3 = fh.createWritable(CreateWritableOptions {}) catch unreachable;
    w3.write("SHOULD_BE_DISCARDED") catch unreachable;
    w3.abort() catch unreachable;

    let snap3 = fh.getFile(alloc) catch unreachable;
    expect_true(strEq(snap3.bytes, "HELLO_OPFS"));
    snap3.deinit(alloc);

    // Writing to closed/aborted stream fails with InvalidStateError
    let state_err = false;
    w3.write("x") catch |e| {
        state_err = (e == OpfsError.InvalidStateError);
    };
    expect_true(state_err);
});

// ============================================================================
// Test 8: @cap/opfs SyncAccessHandle Exclusive Locking, Random I/O & StorageQuota
// ============================================================================
test("opfs: FileSystemSyncAccessHandle exclusive lock, offset I/O, and StorageQuota enforcement", () => {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/cp_opfs_test_sync_quota";
    std.fs.deleteTreeAbsolute(base) catch {};
    defer std.fs.deleteTreeAbsolute(base) catch {};

    // Small quota: 64 bytes
    let st = OpfsStorage.init(alloc, base, "https://quota.example.com", 64) catch unreachable;
    defer st.deinit();
    let root = st.getRoot();
    defer root.deinit();

    let dir = root.getDirectoryHandle("data", GetHandleOptions { create: true }) catch unreachable;
    defer dir.deinit();
    let fh = dir.getFileHandle("db.page", GetHandleOptions { create: true }) catch unreachable;
    defer fh.deinit();

    // Acquire exclusive SyncAccessHandle
    let sah = fh.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch unreachable;

    // Second SyncAccessHandle on same file must fail with NoModificationAllowedError
    let lock_conflict = false;
    * = fh.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadWrite }) catch |e| {
        lock_conflict = (e == OpfsError.NoModificationAllowedError);
        undefined;
    };
    expect_true(lock_conflict);

    // Removing ancestor directory while child file is locked must also fail!
    let ancestor_conflict = false;
    root.removeEntry("data", RemoveOptions { recursive: true }) catch |e| {
        ancestor_conflict = (e == OpfsError.NoModificationAllowedError);
    };
    expect_true(ancestor_conflict);

    // Random offset write, read, getSize, flush
    const written = sah.write("0123456789ABCDEF", 0) catch unreachable;
    expect_eq(written, @as(usize, 16));
    expect_eq(sah.getSize() catch unreachable, @as(u64, 16));
    expect_eq(st.estimate().usage, @as(u64, 16));
    expect_eq(st.estimate().available, @as(u64, 48));

    * = sah.write("ZZZZ", 4) catch unreachable;
    let rbuf: [16]u8 = undefined;
    const nread = sah.read(rbuf[0..], 0) catch unreachable;
    expect_eq(nread, @as(usize, 16));
    expect_true(strEq(rbuf[0..16], "0123ZZZZ89ABCDEF"));

    // Exceeding quota (64 bytes) via write or truncate must fail with QuotaExceededError
    let quota_hit = false;
    sah.truncate(100) catch |e| {
        quota_hit = (e == OpfsError.QuotaExceededError);
    };
    expect_true(quota_hit);
    expect_eq(sah.getSize() catch unreachable, @as(u64, 16));

    // Truncate shrink updates usage accurately
    sah.truncate(8) catch unreachable;
    expect_eq(sah.getSize() catch unreachable, @as(u64, 8));
    expect_eq(st.estimate().usage, @as(u64, 8));

    sah.flush() catch unreachable;
    sah.close() catch unreachable;

    // Closed SyncAccessHandle rejects further operations
    let closed_err = false;
    * = sah.getSize() catch |e| {
        closed_err = (e == OpfsError.InvalidStateError);
        0;
    };
    expect_true(closed_err);

    // ReadOnly SyncAccessHandles can coexist, and reject writes
    let ro1 = fh.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadOnly }) catch unreachable;
    let ro2 = fh.createSyncAccessHandle(CreateSyncAccessOptions { mode: SyncAccessMode.ReadOnly }) catch unreachable;
    let ro_write_err = false;
    * = ro1.write("nope", 0) catch |e| {
        ro_write_err = (e == OpfsError.NoModificationAllowedError);
        0;
    };
    expect_true(ro_write_err);
    ro1.close() catch unreachable;
    ro2.close() catch unreachable;

    // After locks released, removing directory succeeds and restores full quota
    root.removeEntry("data", RemoveOptions { recursive: true }) catch unreachable;
    expect_eq(st.estimate().usage, @as(u64, 0));
    expect_eq(st.estimate().available, @as(u64, 64));
});
