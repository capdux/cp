import { Mailbox, MailboxListIter } from "cap:mail";
import { test, expect, expect_eq } from "cap:test";

fn getOptValue(flag: bool): i32? {
    if (flag) return 123;
    return null;
}

fn strEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("lambda wrapper hygiene allows `if (ptr := opt)` without shadowing", () => {
    const opt: i32? = getOptValue(true);
    let captured: i32 = 0;
    if (ptr := opt) {
        captured = ptr;
    }
    expect_eq(captured, 123);

    const none_opt: i32? = getOptValue(false);
    let hit_none = false;
    if (ptr := none_opt) {
        captured = ptr;
    } else {
        hit_none = true;
    }
    expect(hit_none);
});

test("lambda wrapper hygiene allows `const ptr = 42` directly in test body", () => {
    const ptr = 42;
    expect_eq(ptr, 42);
});

test("modular import and re-export preserve explicit `Mailbox` symbol", () => {
    const mb = Mailbox.parse("\"Ada, Lovelace\" <ada@cp-lang.dev>").?;
    expect(strEq(mb.display_name.?, "Ada, Lovelace"));
    expect(strEq(mb.address, "ada@cp-lang.dev"));
    expect(strEq(mb.local_part, "ada"));
    expect(strEq(mb.domain, "cp-lang.dev"));

    let it = MailboxListIter.init("first@example.com, Second <second@example.org>");
    const m1: Mailbox = it.next().?;
    const m2: Mailbox = it.next().?;
    expect(strEq(m1.address, "first@example.com"));
    expect(strEq(m2.display_name.?, "Second"));
    expect(strEq(m2.address, "second@example.org"));
    expect(it.next() == null);
});
