import { deflate, inflate } from "cap:pack";

pub fn main()! {
    let original = "Hello CP! High-performance embedded zlib static compression from cap:pack.";
    let compressed = deflate(original);
    if (compressed.len == 0) {
        @panic("deflate failed: empty compressed output");
    }

    let decompressed = inflate(compressed);
    if (decompressed != original) {
        @panic("inflate roundtrip mismatch");
    }

    @print("PASS: zlib static compress & uncompress roundtrip successful!\n");
}
