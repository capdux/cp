// Type definitions for CP

import { cp_datafusion_version, cp_datafusion_ctx_new, cp_datafusion_ctx_free, cp_datafusion_sql_explain, cp_datafusion_sql_to_pretty, cp_datafusion_sql_scalar_i64, cp_datafusion_register_csv, cp_datafusion_free } from "./_datafusion.cp";
export error DataFusionError { InitFailed, QueryFailed, OutOfMemory }

export fn version(): &[]u8;
export class SessionContext {
    handle: (&mut anyopaque)?,
    fn init(): !SessionContext;
    fn deinit(_: auto);
    fn explain(alloc: std.mem.Allocator, sql: &[]u8): ![]u8;
    fn sqlPretty(alloc: std.mem.Allocator, sql: &[]u8): ![]u8;
    fn sqlScalarI64(sql: &[]u8): !i64;
    fn registerCsv(name: &[]u8, path: &[]u8): !void;
}

