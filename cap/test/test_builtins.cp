// cap/test/test_builtins.cp
import { expect_eq } from "cap:test";

fn main() {
    // Test @print builtin
    @print("Hello from CP Builtins! val={d}", 42);

    // Test array mapping transformation
    let arr: [5]i32 = [1, 2, 3, 4, 5];
    let doubled: [5]i32 = [0; 5];
    let i: usize = 0;
    while (i < arr.len) : (i += 1) {
        doubled[i] = arr[i] * 2;
    }

    expect_eq(doubled[0], 2);
    expect_eq(doubled[1], 4);
    expect_eq(doubled[2], 6);
    expect_eq(doubled[3], 8);
    expect_eq(doubled[4], 10);
}
