// Regression test for task-bun-20270103-buncast-comptime-ptr:
// Nested structs / methods inside functions taking `comptime Container: type`
// must inherit outer `type_param_names` & `local_type_namespace_vars` so
// `cast(*Container, ctx.?)` lowers to `*Container` rather than `(&Container)`.

import { test, expect_eq } from "cap:test";

struct CastHelper {
    pub static fn cast(comptime T: type, ptr: anytype): T {
        return unsafe { @ptrCast(@alignCast(ptr)) };
    }
}

struct SockBox {
    pub value: i32 = 0,
    pub hits: i32 = 0,
}

struct MetricBox {
    pub value: i32 = 0,
}

// 1. `return struct { ... }` with multiple methods referencing outer `comptime Container: type`
fn SockStateWrap(comptime Container: type): type {
    return struct {
        pub static fn onSockState(ctx: *!?): i32 {
            let c_ptr = CastHelper.cast(*Container, ctx.?);
            c_ptr.hits += 1;
            return c_ptr.value + c_ptr.hits;
        }

        pub static fn onAddValue(ctx: *!?, delta: i32): i32 {
            let c_ptr = CastHelper.cast(*Container, ctx.?);
            c_ptr.value += delta;
            return c_ptr.value;
        }
    };
}

// 2. Local `const W = struct { ... }` inside `init(comptime Container: type)`
struct LocalStructRunner {
    pub static fn init(comptime Container: type, raw: *!?, delta: i32): i32 {
        const LocalWrap = struct {
            pub static fn read(ctx: *!?): i32 {
                const c_ptr = CastHelper.cast(*Container, ctx.?);
                return c_ptr.value;
            }

            pub static fn bump(ctx: *!?, add: i32): i32 {
                let c_ptr = CastHelper.cast(*Container, ctx.?);
                c_ptr.value += add;
                return c_ptr.value;
            }
        };
        const before = LocalWrap.read(raw);
        const after = LocalWrap.bump(raw, delta);
        return before + after;
    }
}

// 3. Inner method with its own `comptime Inner: type` must not clobber outer `Container` for sibling methods
fn ShadowRestoreWrap(comptime Container: type): type {
    return struct {
        pub static fn innerTyped(comptime Inner: type, ctx: *!?): i32 {
            const p = CastHelper.cast(*Inner, ctx.?);
            return p.value * 2;
        }

        pub static fn readOuter(ctx: *!?): i32 {
            const c_ptr = CastHelper.cast(*Container, ctx.?);
            return c_ptr.value;
        }
    };
}

test("1. return struct multi-method inherits outer comptime Container: type for *Container cast", () => {
    let box = SockBox{ value: 40, hits: 0 };
    const raw: *!? = *box as *!?;
    const Wrap = SockStateWrap(SockBox);
    expect_eq(Wrap.onSockState(raw), 41);
    expect_eq(Wrap.onAddValue(raw, 9), 49);
    expect_eq(Wrap.onSockState(raw), 51);
    expect_eq(box.value, 49);
    expect_eq(box.hits, 2);
});

test("2. init(comptime Container: type) local const struct inherits outer comptime type param", () => {
    let metric = MetricBox{ value: 15 };
    const raw: *!? = *metric as *!?;
    const sum = LocalStructRunner.init(MetricBox, raw, 7);
    expect_eq(sum, 37);
    expect_eq(metric.value, 22);
});

test("3. inner method with comptime Inner: type restores outer comptime Container for sibling methods", () => {
    let metric = MetricBox{ value: 44 };
    const raw: *!? = *metric as *!?;
    const Wrap = ShadowRestoreWrap(MetricBox);
    expect_eq(Wrap.innerTyped(MetricBox, raw), 88);
    expect_eq(Wrap.readOuter(raw), 44);
});
