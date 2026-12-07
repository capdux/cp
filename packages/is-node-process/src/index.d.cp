// Type definitions for CP

export class RuntimeEnv {
    navigator_product: (&[]u8)?,
    has_process: bool,
    process_type: (&[]u8)?,
    node_version: (&[]u8)?,
}

export fn isNodeProcessWith(env: RuntimeEnv): bool;
export fn isNodeProcess(): bool;
