# domexception@4.0.0 (Agent Quickref)

> An implementation of the WHATWG DOMException class with legacy error codes and WebIDL wrappers | License: MIT
> Import: `import { ... } from "domexception";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DOMExceptionName`
- `export enum GlobalScope`

## Functions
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
- *(+7 more in `src/index.d.cp`)*
