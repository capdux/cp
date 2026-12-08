// Type definitions for CP

import { Environment as Env } from "./environment.cp";
import { Value as Val } from "./value/value_core.cp";
import { Result as Res } from "./error.cp";
export fn render(alloc: std.mem.Allocator, template_source: &[]u8, ctx: Val): Res([]u8);
