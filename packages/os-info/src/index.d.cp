// Type definitions for CP

import { Info } from "./info.cp";
import { getBitness } from "./bitness.cp";
import { linuxCurrentPlatform, readFileSmall } from "./linux.cp";
import { getArchitecture, unameField, parseMacosSystemVersionPlist, macosInfoFromParts, simplePlatformInfo, emscriptenInfo, unknownPlatformInfo } from "./platforms.cp";
export fn get(alloc: std.mem.Allocator): !Info;
