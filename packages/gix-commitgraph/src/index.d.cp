// Type definitions for CP

import { Kind as HashKind } from "gix-hash";
import { Graph, GraphResult } from "./graph.cp";
export fn at(alloc: std.mem.Allocator, path_str: &[]u8, object_hash: HashKind, alloc_limit_bytes: usize?): GraphResult;
