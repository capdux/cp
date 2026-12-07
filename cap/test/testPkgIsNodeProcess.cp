// Tests for is-node-process (npm/is-node-process@1.2.0)
import { test, expect } from "cap:test";
import { RuntimeEnv, isNodeProcess, isNodeProcessWith } from "is-node-process";

test("is-node-process: native host returns true", () => {
    expect(isNodeProcess()).toBe(true);
});

test("is-node-process: ReactNative navigator returns true", () => {
    const env = RuntimeEnv{
        navigator_product: "ReactNative",
        has_process: false,
    };
    expect(isNodeProcessWith(env)).toBe(true);
});

test("is-node-process: electron renderer and worker return false", () => {
    expect(isNodeProcessWith(RuntimeEnv{
        has_process: true,
        process_type: "renderer",
        node_version: "20.11.0",
    })).toBe(false);
    expect(isNodeProcessWith(RuntimeEnv{
        has_process: true,
        process_type: "worker",
        node_version: "20.11.0",
    })).toBe(false);
});

test("is-node-process: node process with versions.node returns true", () => {
    expect(isNodeProcessWith(RuntimeEnv{
        has_process: true,
        process_type: null,
        node_version: "20.11.0",
    })).toBe(true);
    expect(isNodeProcessWith(RuntimeEnv{
        has_process: true,
        process_type: "browser",
        node_version: "18.0.0",
    })).toBe(true);
});

test("is-node-process: missing process or empty version returns false", () => {
    expect(isNodeProcessWith(RuntimeEnv{ has_process: false })).toBe(false);
    expect(isNodeProcessWith(RuntimeEnv{ has_process: true, node_version: null })).toBe(false);
    expect(isNodeProcessWith(RuntimeEnv{ has_process: true, node_version: "" })).toBe(false);
});
