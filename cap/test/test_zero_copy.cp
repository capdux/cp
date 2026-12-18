// con/test_zero_copy.cp
import { print } from "cap:io";
import { SharedTensor } from "cap:mem";
import { expect_eq } from "cap:test";

fn main() {
    @print("--- Zero-Copy Shared Memory Test ---");

    // 1. Initialize a Shared Tensor (RefCount=1)
    let st = new SharedTensor(1024);
    expect_eq(st.get_size(), 1024 as usize);
    expect_eq(st.get_ref_count(), 1 as usize);
    @print("Shared Tensor initialized.");

    // 2. Retain reference for zero-copy sharing with worker
    st.retain();
    expect_eq(st.get_ref_count(), 2 as usize);

    // 3. Worker releases its shared reference
    st.release();
    expect_eq(st.get_ref_count(), 1 as usize);

    // 4. Main releases its reference
    st.release();
    @print("Main finished.");
}
