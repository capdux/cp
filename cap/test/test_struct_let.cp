import { print } from "cap:io";

const S = struct {
    pub static fn testFn(): i32 {
        let x: i32 = 1;
        x = x + 1;
        return x;
    }
};

pub fn main() {
    let res: i32 = S.testFn();
    if (res != 2) {
        print("Test failed: res != 2\n");
        return;
    }
    print("test_struct_let passed!\n");
}
