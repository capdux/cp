// Type definitions for CP

import { eqIgnoreCase, isDigit, trim } from "cap:ascii";
import { URL } from "cap:url";
export class MultiSpec {
    key: string,
    var_name: string,
    fallback: string?,
    value_type: ValueType,
}

export class MultiEntry {
    key: string,
    value: TypedValue,
}

export class GetEnv {
    fallbacks_disabled: bool,
    throw_error: bool,
    fn init(): GetEnv;
    fn disableFallbacks(_: auto);
    fn enableFallbacks(_: auto);
    fn disableErrors(_: auto);
    fn enableErrors(_: auto);
    fn rawValue(var_name: string, fallback: string?): string? ! GetEnvError;
    fn str(var_name: string, fallback: string?): string? ! GetEnvError;
    fn int(var_name: string, fallback: string?): i64? ! GetEnvError;
    fn float(var_name: string, fallback: string?): f64? ! GetEnvError;
    fn boolean(var_name: string, fallback: string?): bool? ! GetEnvError;
    fn boolish(var_name: string, fallback: string?): bool? ! GetEnvError;
    fn url(var_name: string, fallback: string?): URL? ! GetEnvError;
    fn array(alloc: std.mem.Allocator, var_name: string, value_type: ValueType, fallback: string?, separator: u8): []TypedValue ! GetEnvError;
    fn multi(alloc: std.mem.Allocator, specs: &[]MultiSpec): []MultiEntry ! GetEnvError;
}

export fn readProcessEnv(var_name: string): string?;
export fn parseInt(value: string): i64 ! GetEnvError;
export fn parseFloat(value: string): f64 ! GetEnvError;
export fn parseBool(value: string): bool ! GetEnvError;
export fn parseBoolish(value: string): bool ! GetEnvError;
export fn convertValue(value_type: ValueType, value: string): TypedValue ! GetEnvError;
