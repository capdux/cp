import { writeFileSync, readFileSync, mkdir } from "cap:fs";
import { print } from "cap:io";
import { expect_eq } from "cap:test";

let current_node_id: u32 = 0;
let next_local_id: u32 = 1;

async fn readFileAsync(path: string): string {
    return readFileSync(path);
}

async fn main(): void? {
    @print("--- Async File System Test ---");

    let test_dir = "/tmp/test_fs_async_cp";
    let test_file = "/tmp/test_fs_async_cp/hello.txt";
    let content = "Async I/O in Native Reactor!";

    mkdir(test_dir);
    writeFileSync(test_file, content);

    let worker = @spawn(async () => {
        @print("Worker: Reading file asynchronously...");
        let data = await readFileAsync("/tmp/test_fs_async_cp/hello.txt");
        expect_eq(data, "Async I/O in Native Reactor!");
        @print("Worker: Read complete. Content: {s}", data);
    });
    * = worker;

    @print("Main: Spawned worker, continuing...");
}
