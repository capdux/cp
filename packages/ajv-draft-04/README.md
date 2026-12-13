[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ajv-draft-04

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Ajv JSON Schema Draft-04 validator with id schemaId and boolean exclusiveMinimum/exclusiveMaximum (npm/ajv-draft-04@1.0.0)

## Install & Import

```bash
cap add ajv-draft-04
```

```cp
import { checkMaximum } from "ajv-draft-04";
```

## Core Exported API

- `export class AjvOptions`
- `export class ValidationError`
- `export class LimitCheckResult`
- `export class AjvDraft04`
- `export fn checkMaximum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;`
- `export fn checkMinimum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;`
- `export fn jsonNumber(v: std.json.Value): f64?;`
- `export fn matchesJsonType(v: std.json.Value, expected: &[]u8): bool;`
