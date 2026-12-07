// Type definitions for CP

import { Ini } from "cap:ini";
import { which, WhichOptions } from "cap:which";
export class PrefixEnv {
    prefix: (&[]u8)?,
    home: (&[]u8)?,
    appdata: (&[]u8)?,
    destdir: (&[]u8)?,
    ostype: (&[]u8)?,
    platform: &[]u8,
    exec_path: &[]u8,
    npm_path: (&[]u8)?,
    fn fromProcess(): PrefixEnv;
}

export fn getEnv(key: [*:0]&u8!): (&[]u8)?;
export fn parseNpmrcPrefix(alloc: std.mem.Allocator, content: &[]u8): !([]u8)?;
export fn tryConfigPath(alloc: std.mem.Allocator, config_path: &[]u8): ([]u8)?;
export fn tryNpmPath(alloc: std.mem.Allocator): ([]u8)?;
export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn getPrefix(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;
