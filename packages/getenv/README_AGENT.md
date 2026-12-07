# getenv@2.0.0 (Agent Quickref)

> Get and typecast environment variables | License: MIT
> Import: `import { ... } from "getenv";` | Full types: `src/index.d.cp`

## Functions
- `export fn readProcessEnv(var_name: string): string?;`
- `export fn parseInt(value: string): i64 ! GetEnvError;`
- `export fn parseFloat(value: string): f64 ! GetEnvError;`
- `export fn parseBool(value: string): bool ! GetEnvError;`
- `export fn parseBoolish(value: string): bool ! GetEnvError;`
- `export fn convertValue(value_type: ValueType, value: string): TypedValue ! GetEnvError;`
