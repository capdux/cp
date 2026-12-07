// Type definitions for CP

import { PlatformInfo } from "cap:platform";
export fn getUserAgentWith(nav_ua: (&[]u8)?, ver: (&[]u8)?, plat: &[]u8, arch: &[]u8, buf: []u8): &[]u8;
export fn getUserAgent(buf: []u8): &[]u8;
