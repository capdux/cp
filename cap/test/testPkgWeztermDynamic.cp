// cap/test/testPkgWeztermDynamic.cp — Tests for wezterm-dynamic package
import {
    Value,
    Array,
    Object,
    DynamicMap,
    OrderedFloat,
    BorrowedKey,
    ArrayIter,
    ObjectIter,
    UnknownFieldAction,
    FromDynamicOptions,
    WarningBuffer,
    setWarningCollector,
    jaroWinkler,
    possibleMatches,
    raiseUnknownFields,
    raiseDeprecatedField,
    dropSafely,
    objectGetByBorrowedKey,
    fromDynamicBool,
    fromDynamicStr,
    fromDynamicChar,
    fromDynamicU64,
    fromDynamicI64,
    fromDynamicF64,
    fromDynamicDurationNs,
    fromDynamicArray,
    toDynamicBool,
    toDynamicString,
    toDynamicChar,
    toDynamicU64,
    toDynamicI64,
    toDynamicF64,
    toDynamicDurationNs,
    placeDynamicField,
} from "wezterm-dynamic";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    const opts = FromDynamicOptions.defaultOptions();

    // 1. Primitives & numeric coercions
    {
        const vb = toDynamicBool(true);
        assertTrue(try fromDynamicBool(&vb, opts) == true);
        assertTrue(std.mem.eql(u8, vb.variantName(), "Bool"));

        const vu = toDynamicU64(42);
        assertTrue(try fromDynamicU64(&vu, opts) == 42);
        assertTrue(try fromDynamicI64(&vu, opts) == 42);
        assertTrue(try fromDynamicF64(&vu, opts) == 42.0);

        const vi = toDynamicI64(-17);
        assertTrue(try fromDynamicI64(&vi, opts) == -17);
        assertTrue(std.meta.isError(fromDynamicU64(&vi, opts)));

        const vf = toDynamicF64(12.0);
        assertTrue(try fromDynamicU64(&vf, opts) == 12);

        const vdur = toDynamicDurationNs(2_500_000_000);
        assertTrue(try fromDynamicDurationNs(&vdur, opts) == 2_500_000_000);
    }

    // 2. String & Char (UTF-8)
    {
        let vs = try toDynamicString(alloc, "wezterm");
        defer vs.deinit(alloc);
        assertTrue(std.mem.eql(u8, try fromDynamicStr(&vs, opts), "wezterm"));

        let vc = try toDynamicChar(alloc, 0x1F680);
        defer vc.deinit(alloc);
        assertTrue(try fromDynamicChar(&vc, opts) == 0x1F680);
    }

    // 3. Array & Object & Map ordering + lookup
    {
        let obj = Object.init();
        defer obj.deinit(alloc);
        try placeDynamicField(alloc, &obj, "zebra", toDynamicU64(1));
        try placeDynamicField(alloc, &obj, "alpha", toDynamicU64(2));
        assertTrue(obj.len() == 2);
        // Sorted BTreeMap order: alpha before zebra
        assertTrue(std.mem.eql(u8, obj.entries()[0].key.String, "alpha"));
        assertTrue(std.mem.eql(u8, obj.entries()[1].key.String, "zebra"));

        const got = objectGetByBorrowedKey(&obj, BorrowedKey { Str: "alpha" });
        assertTrue(got != null && got.?.U64 == 2);

        let it = ObjectIter.init(&obj);
        assertTrue(it.remaining() == 2);
        assertTrue(it.next() != null);
        assertTrue(it.next() != null);
        assertTrue(it.next() == null);

        // Empty object coerces to empty array (Lua compatibility)
        let empty_obj = Value { Object: Object.init() };
        const arr_slice = try fromDynamicArray(&empty_obj, opts);
        assertTrue(arr_slice.len == 0);
    }

    // 4. Jaro-Winkler typo suggestions & warning collector
    {
        assertTrue(jaroWinkler("font_size", "font_sze") > 0.9);
        const possible: [3]string = [ "font_size", "color_scheme", "window_padding" ];
        const sugg = try possibleMatches(alloc, "font_sze", &possible);
        defer alloc.free(sugg);
        assertTrue(std.mem.indexOf(u8, sugg, "Did you mean `font_size`?") != null);

        let wb = WarningBuffer.init(alloc);
        defer wb.deinit();
        setWarningCollector(&wb);
        defer setWarningCollector(null);

        let cfg = Object.init();
        defer cfg.deinit(alloc);
        try placeDynamicField(alloc, &cfg, "font_sze", toDynamicF64(12.0));
        try raiseUnknownFields(alloc, opts, "Config", &cfg, &possible);
        assertTrue(wb.len() == 1);

        try raiseDeprecatedField(alloc, opts, "Config", "old_opt", "use new_opt");
        assertTrue(wb.len() == 2);

        const deny_opts = FromDynamicOptions {
            unknown_fields: UnknownFieldAction.Deny,
            deprecated_fields: UnknownFieldAction.Deny,
        };
        assertTrue(std.meta.isError(raiseUnknownFields(alloc, deny_opts, "Config", &cfg, &possible)));
    }

    // 5. Iterative dropSafely on nested arrays
    {
        let cur = Value { Array: Array.init() };
        for (_i of 0..32) {
            let outer = Array.init();
            try outer.push(alloc, cur);
            cur = Value { Array: outer };
        }
        dropSafely(alloc, &cur);
        assertTrue(std.mem.eql(u8, cur.variantName(), "Null"));
    }

    // 6. OrderedFloat total ordering & Map
    {
        const nan = OrderedFloat.init(std.math.nan(f64));
        const one = OrderedFloat.init(1.0);
        assertTrue(nan.cmp(nan) == 0);
        assertTrue(one.cmp(nan) < 0);

        let m = DynamicMap.init();
        defer m.deinit(alloc);
        * = try m.insertStr(alloc, "k", toDynamicI64(99));
        assertTrue(m.len() == 1);
        assertTrue(m.getByStr("k").?.I64 == 99);
    }

    std.debug.print("PASS testPkgWeztermDynamic\n", .{});
}
