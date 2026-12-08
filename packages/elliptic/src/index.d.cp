// Type definitions for CP

import { EC } from "./ec.cp";
import { EdDSA } from "./eddsa.cp";
import { randomBytesBuf } from "./utils.cp";
export fn ec(curve_name: string): !EC;
export fn eddsa(curve_name: string): !EdDSA;
export fn rand(alloc: std.mem.Allocator, len: usize): ![]u8;
