# ajv-draft-04@1.0.0 (Agent Quickref)

> Ajv JSON Schema Draft-04 validator with id schemaId and boolean exclusiveMinimum/exclusiveMaximum (npm/ajv-draft-04@1.0.0) | License: MIT
> Import: `import { ... } from "ajv-draft-04";` | Full types: `src/index.d.cp`

## Functions
- `export fn checkMaximum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;`
- `export fn checkMinimum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;`
- `export fn jsonNumber(v: std.json.Value): f64?;`
- `export fn matchesJsonType(v: std.json.Value, expected: &[]u8): bool;`
