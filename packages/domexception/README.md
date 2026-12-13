[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# domexception

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

An implementation of the WHATWG DOMException class with legacy error codes and WebIDL wrappers

## Install & Import

```bash
cap add domexception
```

```cp
import { codeForName } from "domexception";
```

## Core Exported API

- `export class LegacyErrorEntry`
- `export class ModernErrorEntry`
- `export enum DOMExceptionName`
- `export enum GlobalScope`
- `export class DOMException`
- `export fn codeForName(err_name: &[]u8): u16;`
- `export fn nameForCode(err_code: u16): (&[]u8)?;`
- `export fn constantNameForCode(err_code: u16): (&[]u8)?;`
- `export fn descriptionForName(err_name: &[]u8): (&[]u8)?;`
- `export fn isStandardErrorName(err_name: &[]u8): bool;`
- `export fn isExposedIn(scopes: &[]GlobalScope): bool;`
- `export fn indexSizeError(msg: &[]u8): DOMException;`
- `export fn hierarchyRequestError(msg: &[]u8): DOMException;`
- `export fn wrongDocumentError(msg: &[]u8): DOMException;`
- `export fn invalidCharacterError(msg: &[]u8): DOMException;`
- `export fn noModificationAllowedError(msg: &[]u8): DOMException;`
- `export fn notFoundError(msg: &[]u8): DOMException;`
- `export fn notSupportedError(msg: &[]u8): DOMException;`
- `export fn inUseAttributeError(msg: &[]u8): DOMException;`
- `export fn invalidStateError(msg: &[]u8): DOMException;`
- `export fn syntaxError(msg: &[]u8): DOMException;`
- `export fn invalidModificationError(msg: &[]u8): DOMException;`
- `export fn namespaceError(msg: &[]u8): DOMException;`
- `export fn invalidAccessError(msg: &[]u8): DOMException;`
- `export fn typeMismatchError(msg: &[]u8): DOMException;`
- `export fn securityError(msg: &[]u8): DOMException;`
- `export fn networkError(msg: &[]u8): DOMException;`
- `export fn abortError(msg: &[]u8): DOMException;`
- `export fn urlMismatchError(msg: &[]u8): DOMException;`
- `export fn quotaExceededError(msg: &[]u8): DOMException;`
- `export fn timeoutError(msg: &[]u8): DOMException;`
- `export fn invalidNodeTypeError(msg: &[]u8): DOMException;`
- `export fn dataCloneError(msg: &[]u8): DOMException;`
- `export fn encodingError(msg: &[]u8): DOMException;`
- `export fn notAllowedError(msg: &[]u8): DOMException;`
- `export fn operationError(msg: &[]u8): DOMException;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`domexception@4.0.0`) (https://github.com/jsdom/domexception), License: MIT
