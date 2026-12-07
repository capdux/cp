// Tests for parse-passwd (npm/parse-passwd@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { PasswdEntry, parsePasswd, parseUserLine } from "parse-passwd";

test("parse-passwd: parses entries and ignores comments and blank lines", () => {
    const alloc = std.testing.allocator;
    const content =
        "# comment line\n\n" ++
        "root:*:0:0:System Administrator:/var/root:/bin/sh\n" ++
        "doowb:*:123:123:Brian Woodward:/Users/doowb:/bin/bash\n" ++
        "# another comment\n" ++
        "nobody:*:-2:-2:Unprivileged User:/var/empty:/usr/bin/false\n";

    const users = try parsePasswd(alloc, content);
    defer alloc.free(users);

    expect(users.len).toBe(3);

    expect(std.mem.eql(u8, users[0].username, "root")).toBe(true);
    expect(std.mem.eql(u8, users[0].password.?, "*")).toBe(true);
    expect(std.mem.eql(u8, users[0].uid.?, "0")).toBe(true);
    expect(std.mem.eql(u8, users[0].gid.?, "0")).toBe(true);
    expect(std.mem.eql(u8, users[0].gecos.?, "System Administrator")).toBe(true);
    expect(std.mem.eql(u8, users[0].homedir.?, "/var/root")).toBe(true);
    expect(std.mem.eql(u8, users[0].shell.?, "/bin/sh")).toBe(true);

    expect(std.mem.eql(u8, users[1].username, "doowb")).toBe(true);
    expect(std.mem.eql(u8, users[1].uid.?, "123")).toBe(true);
    expect(std.mem.eql(u8, users[1].gecos.?, "Brian Woodward")).toBe(true);
    expect(std.mem.eql(u8, users[1].homedir.?, "/Users/doowb")).toBe(true);
    expect(std.mem.eql(u8, users[1].shell.?, "/bin/bash")).toBe(true);

    expect(std.mem.eql(u8, users[2].username, "nobody")).toBe(true);
    expect(std.mem.eql(u8, users[2].shell.?, "/usr/bin/false")).toBe(true);
});

test("parse-passwd: partial fields and empty input", () => {
    const alloc = std.testing.allocator;
    const empty = try parsePasswd(alloc, "\n# only comment\n");
    defer alloc.free(empty);
    expect(empty.len).toBe(0);

    expect(parseUserLine("") == null).toBe(true);
    expect(parseUserLine("#comment") == null).toBe(true);

    const partial = parseUserLine("alice:x:1000").?;
    expect(std.mem.eql(u8, partial.username, "alice")).toBe(true);
    expect(std.mem.eql(u8, partial.password.?, "x")).toBe(true);
    expect(std.mem.eql(u8, partial.uid.?, "1000")).toBe(true);
    expect(partial.gid == null).toBe(true);
    expect(partial.shell == null).toBe(true);
});
