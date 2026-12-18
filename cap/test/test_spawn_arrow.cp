// con/test_spawn_arrow.cp
import { print } from "cap:io";
import { spawn, join } from "cap:parallel";

@parallel(2)
async fn main() {
    @print("--- Spawn Arrow Test ---");

    // Spawn an anonymous async arrow function
    let tag = "spawn_arrow_ok";
    let task = spawn(async () => {
        @print("Hello from spawned arrow!");
        return tag;
    });

    let [res] = await join(task);
    print(res);
}
