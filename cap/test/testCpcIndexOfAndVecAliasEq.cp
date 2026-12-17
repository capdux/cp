import { expect } from "cap:test";

const Vec16 = @Vector(16, u8);
const Vec16Alias = Vec16;

struct ReverseImportGraph {
    entries: [3][]const u8,
    count: usize,

    pub fn indexOf(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i] == key) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasKey(key: []const u8): bool {
        return _.indexOf(key) != null;
    }
}

test("user struct indexOf method is not intercepted by cp_index_of", () => {
    let g = ReverseImportGraph {
        entries: ["alpha", "beta", "gamma"],
        count: 3,
    };

    const idx_beta = g.indexOf("beta");
    expect(idx_beta != null).toBe(true);
    expect(idx_beta.?).toBe(1);

    const idx_missing = g.indexOf("delta");
    expect(idx_missing == null).toBe(true);

    expect(g.hasKey("gamma")).toBe(true);
    expect(g.hasKey("missing")).toBe(false);
});

test("string and uppercase const string indexOf still works via cp_index_of", () => {
    expect("hello world".indexOf("world")).toBe(6);
    expect("hello world".indexOf("xyz")).toBe(-1);

    const MY_STR = "hello world";
    expect(MY_STR.indexOf("world")).toBe(6);

    let s: string = "abcdef";
    expect(s.indexOf("cd")).toBe(2);
});

test("top-level and local @Vector type-alias == and != lower to native vector ops", () => {
    let a: Vec16 = @splat(@as(u8, 65));
    let b: Vec16 = @splat(@as(u8, 65));
    let c: Vec16 = @splat(@as(u8, 66));

    const eq_all = (a == b);
    const mask_all: u16 = @bitCast(eq_all);
    expect(mask_all).toBe(0xFFFF);

    const neq_all = (a != c);
    const has_diff: bool = @reduce(.And, neq_all);
    expect(has_diff).toBe(true);

    const eq_none = (a == c);
    const any_eq: bool = @reduce(.Or, eq_none);
    expect(any_eq).toBe(false);

    // Chained type alias
    let x: Vec16Alias = @splat(@as(u8, 7));
    let y: Vec16Alias = @splat(@as(u8, 7));
    const alias_mask: u16 = @bitCast(x == y);
    expect(alias_mask).toBe(0xFFFF);

    // Function-local @Vector alias
    const LocalVec16 = @Vector(16, u8);
    let p: LocalVec16 = @splat(@as(u8, 42));
    let q: LocalVec16 = @splat(@as(u8, 99));
    const local_neq: u16 = @bitCast(p != q);
    expect(local_neq).toBe(0xFFFF);
});
