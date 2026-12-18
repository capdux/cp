import { print } from "cap:io";
import { sleep } from "cap:actor";

let current_node_id: u32 = 0;
let next_local_id: u32 = 1;

async fn test_closure() {
    let outer_var = 999;
    
    @spawn(() => {
        // Will this fail to compile because outer_var is not in lambda's ctx?
        @print("Inside closure, outer_var = {}", outer_var);
    });
}

fn main() {
    @spawn(test_closure);
}
