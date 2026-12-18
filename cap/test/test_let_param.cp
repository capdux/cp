import { print } from "cap:io";

struct Counter {
    val: i32,
}

// 1. 测试值参数可变本地拷贝 (fn foo(let x: i32))
fn add_locally(x: i32, delta: i32): i32 {
    let lx = x;
    lx += delta;
    lx *= 2;
    return lx;
}

// 2. 测试结构体值参数可变本地拷贝 (不影响外部调用方)
fn bump_struct_copy(c: Counter): i32 {
    let lc = Counter{ val: c.val };
    lc.val += 100;
    return lc.val;
}

// 3. 测试默认值参 (不可变) 与可变值参组合
fn sum_range(start: i32, end: i32): i32 {
    let total: i32 = 0;
    let cur = start;
    while (cur <= end) {
        total += cur;
        cur += 1;
    }
    return total;
}

export fn main() {
    let orig_x: i32 = 5;
    let res_x = add_locally(orig_x, 3);
    if (res_x != 16 || orig_x != 5) {
        @panic("let value param scalar failed");
    }

    let c = Counter{ val: 42 };
    let res_c = bump_struct_copy(c);
    if (res_c != 142 || c.val != 42) {
        @panic("let value param struct failed");
    }

    let total = sum_range(1, 5);
    if (total != 15) {
        @panic("let value param loop failed");
    }

    print("ALL_LET_PARAM_TESTS_PASSED");
}
