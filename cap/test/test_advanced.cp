fn main(): void? {
    let msg = "Hello CP";
    let len: usize = msg.len;
    let [a, b] = [100, 200];
    @print("SUCCESS: Str={s} Len={d} a={d} b={d}", msg, len, a, b);
}