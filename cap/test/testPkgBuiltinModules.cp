// Tests for builtin-modules (npm/builtin-modules@5.5.0)
import { test, expect } from "cap:test";
import { BUILTIN_MODULES, builtinModules, isBuiltin, isNodePrefixOnly } from "builtin-modules";

test("builtin-modules: full list and lookup", () => {
    const mods = builtinModules();
    expect(mods.len == 119).toBe(true);
    expect(BUILTIN_MODULES.len == 119).toBe(true);
    expect(isBuiltin("fs")).toBe(true);
    expect(isBuiltin("node:fs")).toBe(true);
    expect(isBuiltin("node:fs/promises")).toBe(true);
    expect(isBuiltin("node:test")).toBe(true);
    expect(isBuiltin("node:sqlite")).toBe(true);
    expect(isBuiltin("lodash")).toBe(false);
    expect(isNodePrefixOnly("node:test")).toBe(true);
    expect(isNodePrefixOnly("node:sqlite")).toBe(true);
    expect(isNodePrefixOnly("node:fs")).toBe(false);
});
