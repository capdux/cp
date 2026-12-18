import { print } from "cap:io";

let current_node_id: u32 = 0;
let next_local_id: u32 = 1;

fn main(): void? {
    @print("--- Actor Concurrency Test ---");

    let worker = @spawn(() => {
        const msg = @receive();
        * = msg;
        @print("Worker: Received ping, replying pong...");
    });

    @print("Main: Sending ping to worker...");
    @reply(worker, { int: 1 });

    @print("Main: Finished.");
}