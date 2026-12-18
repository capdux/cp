import { print } from "cap:io";

let current_node_id: u32 = 0;
let next_local_id: u32 = 1;

fn main(): void? {
    @print("--- Distributed Transparent Routing Test ---");

    // 1. Local Message (Standard)
    let worker = @spawn(() => {
        const msg = @receive();
        * = msg;
        @print("Local Worker: Received message!");
    });
    @reply(worker, { int: 42 });

    // 2. Remote Message (Simulation)
    // We manually craft a PID that points to Node ID 99
    let remote_pid = @self();
    remote_pid.node_id = 99;
    remote_pid.local_id = 777;

    @print("Main: Sending message to REMOTE PID (Node 99, Local 777)...");
    @reply(remote_pid, { int: 100 });

    @print("Main: Finished.");
}
