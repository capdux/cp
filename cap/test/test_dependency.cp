// test_dependency.cp
import { alignUp } from "cap:math";
import { print } from "cap:io";
import { expect_eq } from "cap:test";

fn main() {
    let result = alignUp(13, 8);
    expect_eq(result, 16 as u64);
    print("Result from dependency verified!");
}
