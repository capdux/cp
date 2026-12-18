// cap/test/test_async_tuple.cp
import { expect_eq } from "cap:test";

struct Size {
    w: i32,
    h: i32,
}

class Pair {
    a: i32;
    b: i32;
    fn init(a: i32, b: i32) {
        _.a = a;
        _.b = b;
    }
}

fn get_tuple(): [i32, string] {
    return [42, "hello"];
}

async fn async_pair(): Pair {
    return new Pair(100, 200);
}

async fn main() {
    // Test Tuple destructuring (positional)
    let [x, s] = get_tuple();
    expect_eq(x, 42);
    expect_eq(s, "hello");

    // Test Object-like (Named) struct destructuring
    let obj = Size{ w: 1920, h: 1080 };
    let { w, h } = obj;
    expect_eq(w, 1920);
    expect_eq(h, 1080);

    // Test async/await with Pair & tuple destructuring
    let p = await async_pair();
    let [a, b] = [p.a, p.b];
    expect_eq(a, 100);
    expect_eq(b, 200);
    @print("Async tuple & struct destructuring verified!");
}
