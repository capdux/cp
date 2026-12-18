import { console } from "cap:io";
import { readFileSync, writeFileSync } from "cap:fs";
import { Response } from "cap:http";
import { Agent } from "cap:beam";

// Multi-library test suite

class ComplexAgent extends Agent {
    fn onMessage(action_id: u32, payload: string) {
        * = payload;
        @print("Agent received action {d}", action_id);
        
        writeFileSync("/tmp/test_all_libs.txt", "Production-grade CP-BEAM");
        const data = readFileSync("/tmp/test_all_libs.txt");
        @print("FS Test OK: {s}", data);
        
        const res = new Response("ok");
        @print("HTTP Test OK: {s}", res.body);
    }
}
fn main() {
    @print("--- CP SDK Multi-Library Test Run ---");
}
