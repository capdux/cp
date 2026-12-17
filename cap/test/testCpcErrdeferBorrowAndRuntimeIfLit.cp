import std from "std";
import { test, expect_eq } from "cap:test";

error AllocErr { OutOfMemory }

class Node {
    val: i32;
    children: std.ArrayListUnmanaged<*Node>;

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.children.deinit(alloc);
    }
}

fn createNode(alloc: std.mem.Allocator, v: i32) -> AllocErr!*Node {
    let node = alloc.create(Node) catch return AllocErr.OutOfMemory;
    node.* = Node {
        val: v,
        children: .empty,
    };
    return node;
}

fn makeWithErrdefer(alloc: std.mem.Allocator, take_then: bool, fail_after: bool) -> AllocErr!i32 {
    if (take_then) {
        const node = createNode(alloc, 10)?;
        errdefer {
            node.children.deinit(alloc);
            alloc.destroy(node);
        }
        const child = createNode(alloc, 20)?;
        errdefer {
            child.children.deinit(alloc);
            alloc.destroy(child);
        }
        node.children.append(alloc, child) catch return AllocErr.OutOfMemory;
        if (fail_after) {
            return AllocErr.OutOfMemory;
        }
        const res = node.val + node.children.items[0].val;
        child.children.deinit(alloc);
        alloc.destroy(child);
        node.children.deinit(alloc);
        alloc.destroy(node);
        return res;
    } else {
        // Same local name `node` in else branch with its own errdefer
        const node = createNode(alloc, 30)?;
        errdefer {
            node.children.deinit(alloc);
            alloc.destroy(node);
        }
        const child = createNode(alloc, 40)?;
        errdefer {
            child.children.deinit(alloc);
            alloc.destroy(child);
        }
        node.children.append(alloc, child) catch return AllocErr.OutOfMemory;
        if (fail_after) {
            return AllocErr.OutOfMemory;
        }
        const res = node.val + node.children.items[0].val;
        child.children.deinit(alloc);
        alloc.destroy(child);
        node.children.deinit(alloc);
        alloc.destroy(node);
        return res;
    }
}

fn runtimeFeatureCount(n_features: usize, fit_intercept: bool) -> usize {
    const a = n_features + (if (fit_intercept) 1 else 0);
    const b = (if (fit_intercept) 1 else 0) + n_features;
    if (a != b) {
        return 0;
    }
    return a;
}

fn runtimeFloatAccum(base: f64, cond: bool) -> f64 {
    let yi: f64 = base;
    yi += if (cond) 250.0 else -220.0;
    return yi;
}

fn runtimeUntypedAndTypedIf(cond: bool) -> f64 {
    const d = if (cond) 1.0 else 0.0;
    const k = if (cond) 10 else -5;
    const u: usize = if (cond) 1 else 0;
    return d + @as(f64, @floatFromInt(k)) + @as(f64, @floatFromInt(u));
}

test("errdefer destroy does not poison happy-path uses and if/else branch isolation", () => {
    const alloc = std.testing.allocator;
    const r1 = try makeWithErrdefer(alloc, true, false);
    expect_eq(r1, 30);

    const r2 = try makeWithErrdefer(alloc, false, false);
    expect_eq(r2, 70);

    const err_res = makeWithErrdefer(alloc, true, true);
    expect_eq(err_res == AllocErr.OutOfMemory, true);
});

test("runtime if numeric literal typing in binary arithmetic and compound assign", () => {
    expect_eq(runtimeFeatureCount(5, true), 6);
    expect_eq(runtimeFeatureCount(5, false), 5);

    expect_eq(runtimeFloatAccum(10.0, true), 260.0);
    expect_eq(runtimeFloatAccum(10.0, false), -210.0);

    expect_eq(runtimeUntypedAndTypedIf(true), 12.0);
    expect_eq(runtimeUntypedAndTypedIf(false), -5.0);
});
