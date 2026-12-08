import { mkdir, writeFileSync, remove } from "cap:fs";
import {
    loadConfig,
    LoadConfigOptions,
    getJsonField,
    loadDotenv,
    DotenvOptions,
    parseEnvSource,
    interpolateEnv,
    mergeEventType,
    WatchEventKind,
    isGigetSource,
    updateConfigFile,
    UpdateConfigOptions,
    SUPPORTED_EXTENSIONS,
} from "../../packages/c12/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Dotenv parsing + nested ${VAR:-default} interpolation + cycle protection + *_FILE
    {
        const root = "/tmp/test_c12_env";
        mkdir(root);
        writeFileSync("/tmp/test_c12_env/secret.txt", "  top-secret-token\n");
        defer remove("/tmp/test_c12_env/secret.txt");
        writeFileSync("/tmp/test_c12_env/.env",
            "HOST=localhost\n" ++
            "PORT=8080\n" ++
            "URL=http://${HOST}:${PORT}/${MISSING:-api}\n" ++
            "ESCAPED=\\$LITERAL\n" ++
            "API_KEY_FILE=/tmp/test_c12_env/secret.txt\n"
        );
        defer remove("/tmp/test_c12_env/.env");

        let env = try loadDotenv(alloc, DotenvOptions{
            cwd: root,
            interpolate: true,
            expand_file_references: true,
        }, null);
        defer env.deinit(alloc);

        try std.testing.expectEqualStrings("http://localhost:8080/api", env.get("URL").?);
        try std.testing.expectEqualStrings("$LITERAL", env.get("ESCAPED").?);
        try std.testing.expectEqualStrings("top-secret-token", env.get("API_KEY").?);
    }

    // 2. Layered loadConfig: overrides > main > rc > package.json > extends > defaults + $env + omit$Keys
    {
        const root = "/tmp/test_c12_cfg";
        const base = "/tmp/test_c12_cfg/base";
        mkdir(root);
        mkdir(base);

        writeFileSync("/tmp/test_c12_cfg/base/app.config.json",
            "{\"port\": 3000, \"fromBase\": true, \"nested\": {\"a\": 1, \"b\": 2}}\n"
        );
        defer remove("/tmp/test_c12_cfg/base/app.config.json");

        writeFileSync("/tmp/test_c12_cfg/app.config.jsonc",
            "{\n  // main config\n  \"extends\": \"./base\",\n  \"nested\": { \"b\": 20 },\n  \"$production\": { \"port\": 9000 },\n  \"$meta\": { \"name\": \"main\" }\n}\n"
        );
        defer remove("/tmp/test_c12_cfg/app.config.jsonc");

        writeFileSync("/tmp/test_c12_cfg/.apprc", "rcFlag=true\nport=4000\n");
        defer remove("/tmp/test_c12_cfg/.apprc");

        writeFileSync("/tmp/test_c12_cfg/package.json", "{\"name\":\"demo\",\"app\":{\"fromPkg\":\"yes\"}}\n");
        defer remove("/tmp/test_c12_cfg/package.json");

        const envs: [1][]const u8 = ["production"];
        let res = try loadConfig(alloc, LoadConfigOptions{
            cwd: root,
            name: "app",
            package_json_key: "app",
            env_names: &envs,
            omit_dollar_keys: true,
        });

        try std.testing.expect(res.config_file != null);
        try std.testing.expectEqual(@as(f64, 9000), getJsonField(res.config, "port").?.num_val);
        try std.testing.expectEqual(true, getJsonField(res.config, "fromBase").?.bool_val);
        try std.testing.expectEqual(true, getJsonField(res.config, "rcFlag").?.bool_val);
        try std.testing.expectEqualStrings("yes", getJsonField(res.config, "fromPkg").?.str_val);
        try std.testing.expect(getJsonField(res.config, "$production") == null);
        const nested = getJsonField(res.config, "nested").?;
        try std.testing.expectEqual(@as(f64, 1), getJsonField(nested, "a").?.num_val);
        try std.testing.expectEqual(@as(f64, 20), getJsonField(nested, "b").?.num_val);
        try std.testing.expect(res.layers.len >= 3);
    }

    // 3. Watch event merging, giget detection, and updateConfigFile
    {
        try std.testing.expectEqual(@as(usize, 12), SUPPORTED_EXTENSIONS.len);
        try std.testing.expect(isGigetSource("github:unjs/c12"));
        try std.testing.expect(!isGigetSource("./local"));

        try std.testing.expect(mergeEventType(.created, .removed) == null);
        try std.testing.expectEqual(WatchEventKind.updated, mergeEventType(.removed, .created).?);

        const upd_dir = "/tmp/test_c12_upd";
        mkdir(upd_dir);
        defer remove("/tmp/test_c12_upd/my.config.json");
        let upd1 = try updateConfigFile(alloc, UpdateConfigOptions{
            cwd: upd_dir,
            config_file: "my.config",
        }, "{\"updated\":true}\n");
        defer upd1.deinit(alloc);
        try std.testing.expect(upd1.created);

        let upd2 = try updateConfigFile(alloc, UpdateConfigOptions{
            cwd: upd_dir,
            config_file: "my.config",
        }, "{\"updated\":false}\n");
        defer upd2.deinit(alloc);
        try std.testing.expect(!upd2.created);
    }

    std.debug.print("testPkgC12: ALL PASSED\n", .{});
}
