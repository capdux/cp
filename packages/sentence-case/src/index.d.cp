// Type definitions for CP

import { decodeCodepoint } from "cap:utf8";
import { Options as NoCaseOptions, split, freeWords } from "../../no-case/src/index.cp";
import { upperCase, localeUpperCase } from "../../upper-case/src/index.cp";
import { lowerCase, localeLowerCase } from "../../lower-case/src/index.cp";
export fn sentenceCase(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;
