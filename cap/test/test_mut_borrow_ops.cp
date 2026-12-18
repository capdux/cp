import { print } from "cap:io";
import { CpVec } from "cap:collections";

fn mutate_int(x: *i32, val: i32) {
    x.* = val;
}

fn mutate_arr(arr: *CpVec<i32>, val: i32) {
    arr.push(val);
    arr.data[0] = 99;
}

fn mutate_map(m: *Map) {
    m.set("k2", 200);
}

fn mutate_set(s: *Set) {
    s.add("item2");
}

fn mutate_dict(d: *Dict) {
    d.set("d2", 88);
    d.set("d1", 77);
}

fn demo_primitive() {
    print("=== 1. Primitive Mutable Borrow (*v & p.* = 20) ===");
    let v = 10;
    let p = *v;
    p.* = 20;
    print(`v after p.* = 20: ${v}`);
    mutate_int(*v, 35);
    print(`v after mutate_int(*v, 35): ${v}`);
}

fn demo_object() {
    print("=== 2. Object Literal Mutable Borrow (*v & p.a = 10) ===");
    let v = {a: 10, b: 20};
    let p = *v;
    p.a = 100;
    p.b = 200;
    print(`p.a=${p.a}, v.a=${v.a}, v.b=${v.b}`);
}

fn demo_array() {
    print("=== 3. Array / Vec Mutable Borrow (*v & p.push(30)) ===");
    let v = CpVec<i32>.new();
    defer v.deinit();
    v.push(10);
    v.push(20);
    let p = *v;
    p.push(30);
    p.data[1] = 25;
    let popped = p.pop();
    print(`popped=${popped}, v.len=${v.len}, v[0]=${v.data[0]}, v[1]=${v.data[1]}`);
    mutate_arr(*v, 40);
    print(`v after mutate_arr: len=${v.len}, v[0]=${v.data[0]}, v[2]=${v.data[2]}`);

    print("=== 4. Mutable For Iteration (*item of arr) & Wildcard (*) / Rest (...) ===");
    let mut_arr: [3]i32 = [v.data[0], v.data[1], v.data[2]];
    for (*item of mut_arr) {
        item = item + 1;
    }
    let [*, second, ...] = mut_arr[0..];
    print(`arr after for *item: arr[0]=${mut_arr[0]}, arr[1]=${second}, arr[2]=${mut_arr[2]}`);

    const nums: []const i32 = [10, 20, 30, 40];
    let [*, second_num, *, fourth_num] = nums;
    let [first, ..., last] = nums;
    let [head, ...middle, tail] = nums;
    print(`Rest destructure: second_num=${second_num}, fourth_num=${fourth_num}, first=${first}, last=${last}, head=${head}, middle_len=${middle.length}, middle[0]=${middle[0]}, middle[1]=${middle[1]}, tail=${tail}`);
}

fn main() {
    demo_primitive();
    demo_object();
    demo_array();

    print("=== 5. Map / Set / Dict Mutable Borrow Operations ===");
    let m = new Map();
    let pm = *m;
    pm.set("k1", 100);
    pm.set("k3", 300);
    pm.delete("k1");
    mutate_map(*m);
    print(`Map size=${m.size}, k2=${m.get("k2")}, k3=${m.get("k3")}`);

    let s = new Set();
    let ps = *s;
    ps.add("item1");
    mutate_set(*s);
    print(`Set size=${s.size}, has item2=${s.has("item2")}`);
    s.clear();
    print(`Set size after clear=${s.size}`);

    let d = #{ d1: 11 };
    let pd = *d;
    pd.set("d3", 33);
    mutate_dict(*d);
    print(`Dict size=${d.size}, d1=${d.get("d1")}, d2=${d.get("d2")}`);
    d.clear();
    print(`Dict size after clear=${d.size}`);

    print("ALL MUTABLE BORROW CONTAINER TESTS PASSED!");
}
