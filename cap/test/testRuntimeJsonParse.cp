// Regression test for task-captun-20270102-selfhost-json-parse:
// Verifies __cp_runtime.zig exposes full JSON.parse + JsonParser + JsonValue DOM
// and lib/crypto/jwt.cp Jwt.verifyHs256 works end-to-end under self-hosted cpc_cp.

import std from "std";
import { test, expect, expect_eq } from "cap:test";
import { Jwt } from "cap:crypto";

fn main()! {
    test("JSON.parse DOM + FastJsonScanner + Jwt.verifyHs256 end-to-end", fn()! {
        const alloc = std.heap.page_allocator;
        const tok = Jwt.signHs256("{\"sub\":\"42\",\"roles\":[\"admin\",\"dev\"],\"ok\":true,\"n\":3.5}", "secret-key");
        const verified = Jwt.verifyHs256(tok, "secret-key");
        expect(verified != null);
        if (v := verified) {
            expect_eq(v.alg, "HS256");
            const doc = JSON.parse(alloc, v.payload_json)?;
            expect(doc.isObject());
            expect_eq(doc.len(), 4);
            expect_eq(doc.get("sub").?.asString().?, "42");
            expect(doc.get("ok").?.asBool().? == true);
            expect(doc.get("n").?.asNumber().? == 3.5);
            const roles = doc.get("roles").?;
            expect(roles.isArray());
            expect_eq(roles.len(), 2);
            expect_eq(roles.getIndex(0).?.asString().?, "admin");
            expect_eq(roles.getIndex(1).?.asString().?, "dev");
        }
    });
}
