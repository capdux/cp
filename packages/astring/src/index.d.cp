// Type definitions for CP

import { AstArena } from "./ast.cp";
import { GenerateOptions, State } from "./state.cp";
import { generateNode } from "./generator.cp";
export fn generate(alloc: std.mem.Allocator, arena: &AstArena, root_idx: usize, opts: GenerateOptions): ![]u8;
