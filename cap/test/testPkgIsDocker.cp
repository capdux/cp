// Tests for is-docker (crates.io/is-docker@0.2.0)
import { test, expect } from "cap:test";
import { isDocker, isDockerFrom, hasDockerEnvFile, hasDockerInCgroup } from "is-docker";

test("is-docker: isDockerFrom detects /.dockerenv or cgroup", () => {
    expect(isDockerFrom(true, "")).toBe(true);
    expect(isDockerFrom(false, "12:devices:/docker/abc123\n")).toBe(true);
    expect(isDockerFrom(false, "0::/user.slice/user-1000.slice\n")).toBe(false);
    expect(isDockerFrom(false, "")).toBe(false);
});

test("is-docker: isDocker returns consistent cached boolean", () => {
    const first = isDocker();
    const second = isDocker();
    expect(first == second).toBe(true);
    const direct = hasDockerEnvFile() || hasDockerInCgroup();
    expect(first == direct).toBe(true);
});
