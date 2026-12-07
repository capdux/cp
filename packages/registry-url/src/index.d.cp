// Type definitions for CP

import { IniDoc } from "cap:ini";
export fn normalize(alloc: std.mem.Allocator, url: &[]u8): ![]u8;
export fn registryUrl(alloc: std.mem.Allocator, scope: (&[]u8)?, npmrc_content: (&[]u8)?, npm_config_registry: (&[]u8)?, npm_config_registry_upper: (&[]u8)?): ![]u8;
