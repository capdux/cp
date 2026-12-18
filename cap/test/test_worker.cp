const std = @import("std");
import { print } from "cap:io";

async fn worker_job() {
    @print("Hello from spawned worker thread!");
}

async fn main() {
    @worker_spawn(worker_job);
    @print("Main thread finishing up...");
    // Sleep a bit so main doesn't exit before worker prints
    const ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 50000000 };
    * = std.os.linux.nanosleep(&ts, null);
}
