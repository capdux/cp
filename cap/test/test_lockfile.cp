// cap/test/test_lockfile.cp
import { test, expect_eq } from "cap:test";
import { exec } from "cap:shell";
import { writeFileSync, exists } from "cap:fs";

fn testLockfile(): !void {
    const test_dir = "/tmp/test_lockfile_dir";
    // Setup directory
    * = exec("rm -rf /tmp/test_lockfile_dir");
    * = exec("mkdir -p /tmp/test_lockfile_dir");

    // Scenario 2: Verify `cap install` correctly generates/updates `cap.lock`
    const cap_json = "{\"name\": \"test-pkg\", \"version\": \"1.0.0\", \"dependencies\": {}, \"dev_dependencies\": {}}";
    writeFileSync("/tmp/test_lockfile_dir/cap.json", cap_json);

    const res1 = exec("cd /tmp/test_lockfile_dir && /data/dev/cp/cap/zig-out/cap install");
    expect_eq(res1.exit_code, 0);
    expect_eq(exists("/tmp/test_lockfile_dir/cap.lock"), true);

    // Scenario 1: Verify build fails when `cap.json` and `cap.lock` are inconsistent (dependencies)
    const cap_json_v2 = "{\"name\": \"test-pkg\", \"version\": \"1.0.0\", \"dependencies\": {\"pkg-a\": \"^1.0.1\"}}";
    writeFileSync("/tmp/test_lockfile_dir/cap.json", cap_json_v2);

    // Build should fail due to inconsistency
    const res2 = exec("cd /tmp/test_lockfile_dir && /data/dev/cp/cap/zig-out/cap build");
    expect_eq(res2.exit_code != 0, true);

    // Scenario 4: Verify build fails when `cap.json` and `cap.lock` are inconsistent (dev_dependencies)
    const cap_json_dev_v2 = "{\"name\": \"test-pkg\", \"version\": \"1.0.0\", \"dependencies\": {\"pkg-a\": \"^1.0.0\"}, \"dev_dependencies\": {\"pkg-dev\": \"^1.0.1\"}}";
    writeFileSync("/tmp/test_lockfile_dir/cap.json", cap_json_dev_v2);

    // Build should fail due to inconsistency
    const res4 = exec("cd /tmp/test_lockfile_dir && /data/dev/cp/cap/zig-out/cap build");
    expect_eq(res4.exit_code != 0, true);
    * = exec("rm -rf /tmp/test_lockfile_dir");
}

fn main() {
    test("Lockfile E2E test", () => {
        try testLockfile();
    });
}
