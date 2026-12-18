import { println } from "cap:io";
import { HttpServer } from "cap:http";

pub fn main()! {
    println("Testing vendored C library linkage via cap:http...");
    let server = new HttpServer();
    println("Successfully instantiated HttpServer with vendored picohttpparser.");
}
