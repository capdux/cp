// Type definitions for CP

import {  } from "../../libsecp256k1-gen-ecmult/src/index.cp";
export fn generateTo(allocator: std.mem.Allocator, rows: &[]&[]AffineStorage): ![]u8;
