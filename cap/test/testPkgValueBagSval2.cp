// cap/test/testPkgValueBagSval2.cp — Tests for value-bag-sval2 package
import {
    lib,
    buffer,
    dynamic,
    fmt,
    lib_ref,
    serde1,
    json,
} from "value-bag-sval2";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. lib (sval) re-export
    const v_i64 = lib.SvalValue.makeI64(42);
    const v_str = lib.SvalValue.makeText("value-bag-sval2");

    // 2. buffer (sval-buffer) re-export
    {
        let buf = try buffer.collectValue(alloc, v_i64);
        defer buf.deinit();
        const bv = try buf.toValue();
        const maybe_i64 = buffer.inspectAsI64(&bv);
        assertTrue(maybe_i64 != null and maybe_i64.? == 42);
    }

    // 3. dynamic (sval-dynamic) re-export
    {
        const dv = dynamic.DynValue.fromSvalValue(&v_str);
        assertTrue(dv.toText() != null);
        assertTrue(std.mem.eql(u8, dv.toText().?, "value-bag-sval2"));
    }

    // 4. fmt (sval-fmt) re-export
    {
        assertTrue(fmt.isFmtTag(fmt.TEXT));
        assertTrue(fmt.isFmtTag(fmt.NUMBER));
    }

    // 5. lib_ref (sval-ref) re-export
    {
        const r = lib_ref.toRef(&v_i64);
        let tbuf = lib.TokenBuf.init(alloc);
        defer tbuf.deinit();
        let ds = lib.tokenBufStream(&tbuf, lib.StreamCaps.full());
        const sres = r.streamRef(&ds);
        assertTrue(sres.isOk());
        assertTrue(tbuf.len() > 0);
    }

    // 6. serde1 (sval-serde) re-export
    {
        let log = try serde1.serializeToLog(alloc, v_i64);
        defer log.deinit();
        assertTrue(log.len() == 1);
        assertTrue(log.items()[0].i128_val == 42);
    }

    // 7. json (sval-json) re-export
    {
        let jres = json.streamToString(alloc, v_str);
        defer jres.deinit();
        assertTrue(jres.ok);
        assertTrue(std.mem.eql(u8, jres.asStr(), "\"value-bag-sval2\""));
    }

    std.debug.print("PASS testPkgValueBagSval2\n", .{});
}
