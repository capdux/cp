// cap/test/testPkgIsCi.cp — Tests for is-ci (crates.io/is_ci@1.2.0)
import { test, expect } from "cap:test";
import {
    is_ci,
    isCi,
    cached,
    uncached,
    resetCache,
    uncachedFromEntries,
    cliExitCode,
    EnvEntry,
    CI_PRESENCE_VARS,
    HEROKU_NODE_SUFFIX,
} from "is-ci";

test("is-ci: CI variable values", () => {
    const e_true = [EnvEntry { key: "CI", value: "true" }];
    expect(uncachedFromEntries(e_true[0..])).toBe(true);

    const e_one = [EnvEntry { key: "CI", value: "1" }];
    expect(uncachedFromEntries(e_one[0..])).toBe(true);

    const e_wood = [EnvEntry { key: "CI", value: "woodpecker" }];
    expect(uncachedFromEntries(e_wood[0..])).toBe(true);

    const e_false = [EnvEntry { key: "CI", value: "false" }];
    expect(uncachedFromEntries(e_false[0..])).toBe(false);

    const e_empty: []const EnvEntry = e_false[0..0];
    expect(uncachedFromEntries(e_empty)).toBe(false);
});

test("is-ci: Heroku NODE suffix and presence variables", () => {
    const heroku = [
        EnvEntry { key: "NODE", value: "/app/.heroku/node//heroku/node/bin/node" },
    ];
    expect(uncachedFromEntries(heroku[0..])).toBe(true);

    const non_heroku = [
        EnvEntry { key: "NODE", value: "/usr/local/bin/node" },
    ];
    expect(uncachedFromEntries(non_heroku[0..])).toBe(false);

    const gh = [EnvEntry { key: "GITHUB_ACTION", value: "run" }];
    expect(uncachedFromEntries(gh[0..])).toBe(true);

    const bamboo = [EnvEntry { key: "bamboo.buildKey", value: "PROJ-1" }];
    expect(uncachedFromEntries(bamboo[0..])).toBe(true);

    const shippable = [EnvEntry { key: "SHIPPABLE", value: "" }];
    expect(uncachedFromEntries(shippable[0..])).toBe(true);

    expect(CI_PRESENCE_VARS.len == 35).toBe(true);
    expect(HEROKU_NODE_SUFFIX.len > 0).toBe(true);
});

test("is-ci: cached, uncached, is_ci, and cliExitCode consistency", () => {
    resetCache();
    const u = uncached();
    const c1 = cached();
    const c2 = cached();
    expect(c1 == u).toBe(true);
    expect(c2 == c1).toBe(true);
    expect(is_ci() == u).toBe(true);
    expect(isCi() == u).toBe(true);
    const code = cliExitCode();
    const expected: i32 = if (u) 0 else 1;
    expect(code == expected).toBe(true);
});
