const std = @import("std");
import * as kh from "../../packages/khronos-api/src/index.cp";

fn main(): !void {
    if (kh.ALL_SPECS.len != 8) return error.WrongSpecCount;
    const gl = kh.findSpec("gl").?;
    if (!std.mem.eql(u8, gl.path, "api/xml/gl.xml")) return error.WrongGlPath;
    const wgl2 = kh.findSpec("webgl2").?;
    if (!std.mem.eql(u8, wgl2.id, "webgl2")) return error.WrongWebgl2;
    if (kh.findSpec("unknown") != null) return error.UnexpectedSpec;
    std.debug.print("testPkgKhronosApi: PASS\n", .{});
}
