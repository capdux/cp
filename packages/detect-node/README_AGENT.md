# detect-node@2.1.0 (Agent Quickref)

> Detect Node.JS (as opposite to browser environment) (reliable) (npm detect-node 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "detect-node";` | Full types: `src/index.d.cp`

## Functions
- `export fn detectCompileTimeNode(): bool;`
- `export fn detectNodeFromTag(objectTag: &[]u8): bool;`
- `export fn detectNodeFromEnv(hasProcess: bool, processTag: (&[]u8)?): bool;`
- `export fn detectNode(): bool;`
- `export fn detectBrowserEntry(): bool;`
