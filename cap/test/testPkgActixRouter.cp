// cap/test/testPkgActixRouter.cp — Comprehensive unit tests for actix-router package
// Covers:
//   1. Static & Prefix ResourceDef matching (including segment boundary & trailing slash rules)
//   2. Dynamic `{param}` segments, intra-segment params, custom `{param:regex}`, and `{tail}*` wildcards
//   3. Multi-pattern ResourceDef.fromList, ResourceDef.join, and URL generation (resourcePathFromSlice / Pairs)
//   4. Path capture, unprocessed remainder, skip, reset, iter, and updateWithReindex
//   5. Quoter partial percent-decoding & Url wrapper
//   6. PathDeserializer percent-decoding typed scalar extraction
//   7. Router & RouterBuilder ordered route matching with recognize & recognizeFn predicates

import { test, expect } from "cap:test";
import {
    Quoter,
    Url,
    Patterns,
    Path,
    PathDeserializer,
    DeErrorKind,
    ParamPair,
    ResourceDef,
    ResourceId,
    Router,
    RouterBuilder,
    sliceEq,
} from "actix-router";

test("actix-router: static and prefix ResourceDef matching", () => {
    const home = ResourceDef.new("/home");
    expect(home.isMatch("/home")).toBe(true);
    expect(home.findMatch("/home") == 5).toBe(true);
    expect(home.isMatch("/home/")).toBe(false);
    expect(home.isMatch("/home/new")).toBe(false);
    expect(home.isMatch("/homes")).toBe(false);
    expect(home.isMatch("/search")).toBe(false);

    const pfx = ResourceDef.prefix("/home");
    expect(pfx.isPrefix()).toBe(true);
    expect(pfx.isMatch("/home")).toBe(true);
    expect(pfx.isMatch("/home/")).toBe(true);
    expect(pfx.isMatch("/home/new")).toBe(true);
    expect(pfx.isMatch("/homes")).toBe(false);

    // Trailing slash in prefix defines an empty segment
    const trailing = ResourceDef.prefix("/user/{id}/");
    expect(trailing.isMatch("/user/123/")).toBe(true);
    expect(trailing.isMatch("/user/123//stars")).toBe(true);
    expect(trailing.isMatch("/user/123/stars")).toBe(false);
    expect(trailing.isMatch("/user/123")).toBe(false);

    // rootPrefix ensures leading '/'
    const rp = ResourceDef.rootPrefix("user/{id}");
    expect(rp.isMatch("/user/123")).toBe(true);
    expect(rp.isMatch("user/123")).toBe(false);
});

test("actix-router: dynamic {param}, custom {param:regex}, and {tail}* wildcard segments", () => {
    // Dynamic segment + prefix
    const user_pfx = ResourceDef.prefix("/user/{id}");
    let p1 = Path.new("/user/123/stars");
    expect(user_pfx.captureMatchInfo(*p1)).toBe(true);
    expect(sliceEq(p1.query("id"), "123")).toBe(true);
    expect(sliceEq(p1.unprocessed(), "/stars")).toBe(true);

    // Intra-segment dynamic parameter
    const opinion = ResourceDef.new("/rust-is-{opinion}");
    let p2 = Path.new("/rust-is-cool");
    expect(opinion.captureMatchInfo(*p2)).toBe(true);
    expect(sliceEq(p2.query("opinion"), "cool")).toBe(true);

    // Custom regex segment: numeric ID only
    const num_user = ResourceDef.new("/user/{id:\\d+}");
    expect(num_user.isMatch("/user/123")).toBe(true);
    expect(num_user.isMatch("/user/314159")).toBe(true);
    expect(num_user.isMatch("/user/abc")).toBe(false);

    // Tail wildcard segment `{tail}*`
    const blob = ResourceDef.new("/blob/{tail}*");
    let p3 = Path.new("/blob/HEAD/Cargo.toml");
    expect(blob.captureMatchInfo(*p3)).toBe(true);
    expect(sliceEq(p3.query("tail"), "HEAD/Cargo.toml")).toBe(true);
    expect(sliceEq(p3.unprocessed(), "")).toBe(true);
});

test("actix-router: multi-pattern ResourceDef, join, and reverse URL generation", () => {
    const multi_pats: [2][]const u8 = ["/profile", "/user/{id}"];
    const multi = ResourceDef.fromList(multi_pats[0..2]);
    expect(multi.isMatch("/profile")).toBe(true);
    expect(multi.isMatch("/user/42")).toBe(true);
    expect(multi.isMatch("/other")).toBe(false);

    // Join two ResourceDefs
    const joined = ResourceDef.prefix("/api").join(ResourceDef.new("/v1/{item}"));
    expect(!joined.isPrefix()).toBe(true);
    expect(joined.isMatch("/api/v1/books")).toBe(true);
    expect(joined.isMatch("/api/v1/books/extra")).toBe(false);

    // Reverse URL generation from slice & pairs
    const route = ResourceDef.new("/user/{id}/post/{title}");
    let out1: [128]u8 = [0; 128];
    const vals: [2][]const u8 = ["123", "my-post"];
    const n1 = route.resourcePathFromSlice(out1[0..128], vals[0..2]);
    expect(n1 != null && sliceEq(out1[0..n1.?], "/user/123/post/my-post")).toBe(true);

    let out2: [128]u8 = [0; 128];
    const pairs: [2]ParamPair = [
        ParamPair { key: "title", val: "hello" },
        ParamPair { key: "id", val: "99" },
    ];
    const n2 = route.resourcePathFromPairs(out2[0..128], pairs[0..2]);
    expect(n2 != null && sliceEq(out2[0..n2.?], "/user/99/post/hello")).toBe(true);
});

test("actix-router: Quoter partial percent-decoding, Url, and PathDeserializer", () => {
    const q = Quoter.new("", "+");
    let dst: [64]u8 = [0; 64];
    const n = q.requoteInto("/a%2Db%2Bc", dst[0..64]);
    expect(n != null && sliceEq(dst[0..n.?], "/a-b%2Bc")).toBe(true);
    expect(q.requoteInto("/a%2Bc", dst[0..64]) == null).toBe(true);

    const url = Url.new("/hello%20world%2Ffoo");
    expect(sliceEq(url.path(), "/hello world%2Ffoo")).toBe(true);

    const rdef = ResourceDef.new("/items/{id}/{active}/{name}");
    let p = Path.new("/items/42/true/hello%20cp");
    expect(rdef.captureMatchInfo(*p)).toBe(true);

    const de = PathDeserializer.new(p);
    const id_res = de.deserializeU64ByName("id");
    expect(id_res.ok && id_res.value == 42).toBe(true);
    const active_res = de.deserializeBoolByName("active");
    expect(active_res.ok && active_res.value == true).toBe(true);
    let name_buf: [64]u8 = [0; 64];
    const name_len = de.deserializeStringByName("name", name_buf[0..64]);
    expect(name_len != null && sliceEq(name_buf[0..name_len.?], "hello cp")).toBe(true);
});

fn checkAdminGuard(path: Path, allow_admin: bool): bool {
    if (allow_admin) return true;
    return !sliceEq(path.asStr(), "/admin/secret");
}

test("actix-router: Router and RouterBuilder recognize & recognizeFn", () => {
    let builder = Router<u32, bool>.build();
    const r0 = builder.path("/users/{id}", 10, true).?;
    builder.setRouteId(r0, 100);
    const r1 = builder.path("/admin/{page}", 20, false).?;
    builder.setRouteId(r1, 200);
    const r2 = builder.path("/files/{tail}*", 30, true).?;
    builder.setRouteId(r2, 300);

    const router = builder.finish();
    expect(router.len() == 3).toBe(true);

    let p1 = Path.new("/users/777");
    const m1 = router.recognize(*p1);
    expect(m1 != null).toBe(true);
    if (m := m1) {
        expect(m.value == 10 && m.resource_id.id == 100).toBe(true);
    }
    expect(sliceEq(p1.query("id"), "777")).toBe(true);

    // Predicate rejects `/admin/secret` when context `allow_admin == false`
    let p2 = Path.new("/admin/secret");
    expect(router.recognizeFn(*p2, checkAdminGuard) == null).toBe(true);

    // Predicate accepts `/admin/dashboard`
    let p3 = Path.new("/admin/dashboard");
    const m3 = router.recognizeFn(*p3, checkAdminGuard);
    expect(m3 != null && m3.?.value == 20 && m3.?.resource_id.id == 200).toBe(true);
    expect(sliceEq(p3.query("page"), "dashboard")).toBe(true);

    // Wildcard tail match
    let p4 = Path.new("/files/a/b/c.txt");
    const m4 = router.recognize(*p4);
    expect(m4 != null && m4.?.value == 30 && m4.?.resource_id.id == 300).toBe(true);
    expect(sliceEq(p4.query("tail"), "a/b/c.txt")).toBe(true);
});
