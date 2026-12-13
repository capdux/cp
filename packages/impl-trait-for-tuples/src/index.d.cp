// Type definitions for CP

import { MinMax } from "./utils.cp";
import { TraitDef, fullAutomaticImpl } from "./full_automatic.cp";
import { SemiImplDef, semiAutomaticImpl } from "./semi_automatic.cp";
export fn implForTuplesFull(allocator: std.mem.Allocator, args: &[]u8, def: TraitDef): ![]u8;
export fn implForTuplesSemi(allocator: std.mem.Allocator, args: &[]u8, def: SemiImplDef): ![]u8;
