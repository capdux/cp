// Unit tests for packages/nan (npm/nan@2.30.0)
const std = @import("std");
import {
    GC_CALLBACK_FLAG_NONE,
    GC_TYPE_SCAVENGE,
    NanAdapter_v8_137,
    NanArrayBuffer,
    NanAsyncProgressQueueWorker,
    NanAsyncWorker,
    NanBigInt,
    NanBuffer,
    NanCallback,
    NanCompiledScript,
    NanDataView,
    NanDate,
    NanEncoding,
    NanError,
    NanEscapableHandleScope,
    NanFunctionCallbackInfo,
    NanFunctionTemplate,
    NanIsolate,
    NanJSON,
    NanNamedPropertyHandler,
    NanObjectWrap,
    NanPromiseResolver,
    NanPropertyCallbackInfo,
    NanRegExp,
    NanScriptOrigin,
    NanTryCatch,
    NanUtf16String,
    NanUtf8String,
    NanValue,
    NanWeakCallbackInfo,
    NanWeakCallbackType,
    PROP_ATTR_READ_ONLY,
    REGEXP_FLAG_IGNORE_CASE,
    arrayJoin,
    arrayReverse,
    latestSupportedNodeAbi,
    lookupNodeAbi,
    nanDecode,
    nanEncode,
    nanEquals,
    nanNewInt32,
    nanNewString,
    nanSameValue,
    nanStrictEquals,
    nanToInt32,
    parseEncodingName,
    parseRegExpFlags,
    stringBytesSize,
} from "../../packages/nan/src/index.cp";

fn addTwoCallback(info: *NanFunctionCallbackInfo) {
    let a = nanToInt32(info.arg(0)).fromMaybe(0);
    let b = nanToInt32(info.arg(1)).fromMaybe(0);
    info.return_value.setInt32(a + b);
}

fn workerExec(w: *NanAsyncWorker) {
    w.result_value = NanValue.fromInt32(1234);
}

fn workerDone(info: *NanFunctionCallbackInfo) {
    info.setReturn(info.arg(1));
}

fn sampleNamedGetter(prop: []const u8, info: *NanPropertyCallbackInfo) {
    if (std.mem.eql(u8, prop, "magic")) {
        info.setReturn(NanValue.fromInt32(777));
    }
}

fn noopGc(_gc_type: u32, _flags: u32) {}
fn noopWeak(_info: *NanWeakCallbackInfo) {}

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Isolate, HandleScope, ObjectStore & Prototype chain
    let iso = NanIsolate.init(1, 137);
    defer iso.deinit(allocator);

    let scope = iso.enterHandleScope();
    let esc = NanEscapableHandleScope.enter(scope.depth);
    const proto = try iso.newObject(allocator);
    const child = try iso.newObject(allocator);
    try std.testing.expect(iso.objects.setPrototype(child.obj_id, proto.obj_id));
    * = try iso.setProp(allocator, proto, "inherited", NanValue.fromString("from-proto"));
    * = try iso.setProp(allocator, child, "own", NanValue.fromInt32(42));
    const got_inherited = try iso.getProp(child, "inherited").toLocalChecked();
    try std.testing.expectEqualStrings("from-proto", got_inherited.str_val);
    const escaped_val = try esc.escape(got_inherited);
    try std.testing.expectEqualStrings("from-proto", escaped_val.str_val);
    iso.exitHandleScope(&scope);

    // 2. Converters & equality semantics
    try std.testing.expectEqual(@as(i32, 42), nanToInt32(NanValue.fromString("42")).fromMaybe(0));
    try std.testing.expect(nanStrictEquals(nanNewInt32(7), NanValue.fromNumber(7.0)));
    try std.testing.expect(nanEquals(NanValue.nullVal(), NanValue.undefinedVal()).fromMaybe(false));
    try std.testing.expect(nanSameValue(NanValue.fromNumber(std.math.nan(f64)), NanValue.fromNumber(std.math.nan(f64))));

    // 3. Callbacks, ObjectWrap, FunctionTemplate & Interceptors
    let cb = NanCallback.init("addTwo", addTwoCallback);
    let args: [2]NanValue = std.mem.zeroes([2]NanValue);
    args[0] = NanValue.fromInt32(19);
    args[1] = NanValue.fromInt32(23);
    const sum_val = try cb.call(NanValue.undefinedVal(), &args).toLocalChecked();
    try std.testing.expectEqual(@as(i32, 42), sum_val.i32_val);

    let wrap = NanObjectWrap.init(0xDEADBEEF);
    wrap.wrap(child.obj_id);
    try std.testing.expectEqual(@as(usize, 0xDEADBEEF), wrap.unwrap().?);
    let tpl = NanFunctionTemplate.init("Adder", addTwoCallback);
    defer tpl.deinit(allocator);
    try tpl.setPrototypeMethod(allocator, "add", addTwoCallback);
    const proto_res = tpl.invokePrototypeMethod("add", child, &args).?;
    try std.testing.expectEqual(@as(i32, 42), proto_res.i32_val);

    let nh = NanNamedPropertyHandler.empty();
    nh.getter = sampleNamedGetter;
    try std.testing.expectEqual(@as(i32, 777), nh.invokeGet("magic", child).?.i32_val);

    // 4. AsyncWorker & AsyncProgressQueueWorker
    let done_cb = NanCallback.init("done", workerDone);
    let worker = NanAsyncWorker.init("test-worker", 10, done_cb, workerExec);
    defer worker.deinit(allocator);
    const w_res = iso.queueAsyncWorker(&worker).?;
    try std.testing.expectEqual(@as(i32, 1234), w_res.i32_val);

    let pq = NanAsyncProgressQueueWorker.init(16, done_cb, done_cb);
    defer pq.deinit(allocator);
    try std.testing.expect(try pq.send(allocator, "chunk-1"));
    try std.testing.expect(try pq.send(allocator, "chunk-2"));
    const pq_out = pq.finish(allocator, NanValue.fromBool(true)).?;
    try std.testing.expect(pq_out.bool_val);
    try std.testing.expectEqual(@as(u64, 2), pq.delivered_count);

    // 5. Buffer, TypedArray, DataView, StringBytes & UTF-16
    let buf = try NanBuffer.copyFrom(allocator, "hello");
    defer buf.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 5), buf.length());
    const hex = try nanEncode(allocator, "AB", .hex);
    defer allocator.free(hex);
    try std.testing.expectEqualStrings("4142", hex);
    const dec_bytes = try nanDecode(allocator, hex, .hex);
    defer allocator.free(dec_bytes);
    try std.testing.expectEqualStrings("AB", dec_bytes);
    try std.testing.expectEqual(@as(usize, 2), stringBytesSize("4142", parseEncodingName("hex").?));

    let ab = try NanArrayBuffer.alloc(allocator, 16);
    defer ab.deinit(allocator);
    let dv = NanDataView.init(&ab, 0, 16);
    try std.testing.expect(dv.setInt32(0, -123456, true));
    try std.testing.expectEqual(@as(i32, -123456), dv.getInt32(0, true).?);
    try std.testing.expect(dv.setFloat64(8, 3.14159, true));
    try std.testing.expect(dv.getFloat64(8, true).? > 3.14);

    let u8s = try NanUtf8String.fromValue(allocator, nanNewString("hello-nan").toLocal().?);
    defer u8s.deinit(allocator);
    try std.testing.expectEqualStrings("hello-nan", u8s.asSlice());
    let u16s = try NanUtf16String.fromUtf8(allocator, "hi");
    defer u16s.deinit(allocator);
    const back_u8 = try u16s.toUtf8(allocator);
    defer allocator.free(back_u8);
    try std.testing.expectEqualStrings("hi", back_u8);

    // 6. TryCatch, JSON, Script, ArrayOps, BigInt, Date, RegExp, Heap/GC & ABI Matrix
    let tc = NanTryCatch.init();
    tc.throwTypeError("expected number");
    try std.testing.expect(tc.hasCaught());
    const err_fmt = try NanError.typeError("bad arg").format(allocator);
    defer allocator.free(err_fmt);
    try std.testing.expectEqualStrings("TypeError: bad arg", err_fmt);

    const nj = NanJSON.init();
    try std.testing.expectEqual(@as(i32, 99), nj.parse("99").toLocal().?.i32_val);
    const js_str = try nj.stringify(allocator, NanValue.fromString("ok"));
    defer allocator.free(js_str);
    try std.testing.expectEqualStrings("\"ok\"", js_str);

    let script = NanCompiledScript.compile("42;", NanScriptOrigin.init("test.js", 0, 0));
    try std.testing.expectEqual(@as(i32, 42), script.run().toLocal().?.i32_val);

    const arr = try iso.newArray(allocator, 0);
    * = try iso.objects.arrayPush(allocator, arr.obj_id, NanValue.fromInt32(1));
    * = try iso.objects.arrayPush(allocator, arr.obj_id, NanValue.fromInt32(2));
    try arrayReverse(&iso.objects, allocator, arr.obj_id);
    const joined = try arrayJoin(&iso.objects, allocator, arr.obj_id, ",");
    defer allocator.free(joined);
    try std.testing.expectEqualStrings("2,1", joined);

    const bi = NanBigInt.fromI64(-9007199254740991);
    try std.testing.expect(bi.int64Value().lossless);
    try std.testing.expect(NanDate.fromMillis(1700000000000.0).isValid());
    let re = NanRegExp.init("hello", parseRegExpFlags("i").?);
    try std.testing.expect(re.testLiteral("Say HELLO World"));

    * = try iso.heap.addGcPrologueCallback(allocator, noopGc, GC_TYPE_SCAVENGE);
    try std.testing.expect(iso.heap.runGcCycle(GC_TYPE_SCAVENGE, GC_CALLBACK_FLAG_NONE) >= 1);
    try std.testing.expectEqual(@as(i64, 4096), iso.adjustExternalMemory(4096));

    let p_handle = try iso.createPersistent(allocator, child);
    try std.testing.expect(iso.makeWeak(&p_handle, 99, NanWeakCallbackType.parameter));
    try std.testing.expectEqual(@as(usize, 1), iso.persistents.sweepWeak(noopWeak));

    let pr = NanPromiseResolver.init();
    try std.testing.expect(pr.resolve(NanValue.fromInt32(1)) and pr.isFulfilled());

    const abi137 = latestSupportedNodeAbi();
    try std.testing.expectEqual(@as(u32, 137), abi137.module_version);
    try std.testing.expect(lookupNodeAbi(115).?.has_backing_store);
    const adapter = NanAdapter_v8_137.init();
    try std.testing.expect(adapter.supportsFeature("bigint"));
    * = try adapter.defineProperty(&iso.objects, allocator, child, "ro", NanValue.fromInt32(5), PROP_ATTR_READ_ONLY);

    std.debug.print("testPkgNan: PASS\n", .{});
}
