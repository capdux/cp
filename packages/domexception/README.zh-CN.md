[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# domexception

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

An implementation of the WHATWG DOMException class with legacy error codes and WebIDL wrappers

## 安装与导入

```bash
cap add domexception
```

```cp
import { codeForName } from "domexception";
```

## 核心导出 API

- `export enum DOMExceptionName`
- `export enum GlobalScope`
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
## 上游来源与许可证说明

- **上游生态**：`npm` (`domexception@4.0.0`)，许可证：MIT
