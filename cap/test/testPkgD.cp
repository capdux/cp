// Tests for d (npm/d@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonValue } from "cap:json";
import {
    d,
    dDefault,
    gs,
    gsDefault,
    autoBind,
    AutoBindOptions,
    CtxPtr,
    lazy,
    LazyOptions,
} from "d";

fn sampleGetter(): JsonValue {
    return JsonValue { tag: .Number, num_val: 99 };
}

fn sampleSetter(_val: JsonValue) {}

struct Receiver {
    val: i64,
}

fn readReceiver(ctx: CtxPtr): i64 {
    if (ptr := ctx) {
        unsafe {
            const r: *const Receiver = @ptrCast(@alignCast(ptr));
            return r.val;
        }
    }
    return -1;
}

let lazy_eval_count: i32 = 0;

fn lazyFactory(): JsonValue {
    lazy_eval_count += 1;
    return JsonValue { tag: .Number, num_val: 123 };
}

test("d: data descriptor flag parsing and defaults", () => {
    const def = dDefault(JsonValue { tag: .Number, num_val: 7 });
    expect(def.configurable).toBe(true);
    expect(def.enumerable).toBe(false);
    expect(def.writable).toBe(true);
    expect(def.value.asNumber() ?? 0.0).toBe(7.0);

    const cew = d("cew", JsonValue { tag: .String, str_val: "hi" });
    expect(cew.configurable).toBe(true);
    expect(cew.enumerable).toBe(true);
    expect(cew.writable).toBe(true);

    const none = d("", JsonValue { tag: .Bool, bool_val: true });
    expect(none.configurable).toBe(false);
    expect(none.enumerable).toBe(false);
    expect(none.writable).toBe(false);

    const only_e = d("e", JsonValue { tag: .Null });
    expect(only_e.configurable).toBe(false);
    expect(only_e.enumerable).toBe(true);
    expect(only_e.writable).toBe(false);
});

test("d: gs accessor descriptor factory", () => {
    const acc_def = gsDefault(&sampleGetter, &sampleSetter);
    expect(acc_def.configurable).toBe(true);
    expect(acc_def.enumerable).toBe(false);
    expect(acc_def.get != null).toBe(true);
    expect(acc_def.set != null).toBe(true);
    if (getter := acc_def.get) {
        expect(getter().asNumber() ?? 0.0).toBe(99.0);
    }

    const acc_e = gs("e", &sampleGetter, null);
    expect(acc_e.configurable).toBe(false);
    expect(acc_e.enumerable).toBe(true);
    expect(acc_e.set == null).toBe(true);
});

test("d: autoBind and lazy descriptor helpers", () => {
    let r1 = Receiver { val: 10 };
    let r2 = Receiver { val: 20 };
    let ab = autoBind("read", &readReceiver, true, false, AutoBindOptions {});
    const b1 = unsafe { ab.get(@ptrCast(&r1)) };
    expect(b1.invoke()).toBe(10);
    // Without overwrite_definition, stays bound to r1
    const b2 = unsafe { ab.get(@ptrCast(&r2)) };
    expect(b2.invoke()).toBe(10);

    lazy_eval_count = 0;
    let lz = lazy("computed", &lazyFactory, LazyOptions { desc: "cew", cache_name: "_computed" });
    expect(std.mem.eql(u8, lz.cache_name, "_computed")).toBe(true);
    expect(lz.configurable).toBe(true);
    expect(lz.enumerable).toBe(true);
    expect(lz.writable).toBe(true);

    const v1 = lz.get();
    const v2 = lz.get();
    expect(lazy_eval_count).toBe(1);
    expect(v1.asNumber() ?? 0.0).toBe(123.0);
    expect(v2.asNumber() ?? 0.0).toBe(123.0);

    const res = lz.set(JsonValue { tag: .Number, num_val: 456 });
    expect(res == .ok).toBe(true);
    expect(lz.get().asNumber() ?? 0.0).toBe(456.0);
});
