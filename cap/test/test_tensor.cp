// con/test_tensor.cp
import { print } from "cap:io";
import { SharedTensor } from "cap:mem";
import { expect_eq } from "cap:test";

fn main() {
    @print("--- Tensor and Arena Test ---");

    // Test Tensor Initialization via cap:mem SharedTensor
    let t = new SharedTensor(2 * 3 * 4);
    expect_eq(t.get_size(), 24 as usize);
    expect_eq(t.get_ref_count(), 1 as usize);
    t.release();

    // Test Agent-Local Allocation
    let buffer: [*]u8 = @alloc(100);
    let slice = unsafe { buffer[0..100] };
    slice[0] = 42;
    expect_eq(slice[0], 42 as u8);
    @print("Allocated buffer size: 100");
}
