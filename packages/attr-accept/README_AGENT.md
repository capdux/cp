# attr-accept@4.0.1 (Agent Quickref)

> JavaScript implementation of HTML5 input accept attribute | License: MIT
> Import: `import { ... } from "attr-accept";` | Full types: `src/index.d.cp`

## Functions
- `export fn baseMime(mime: string): string;`
- `export fn matchType(file_name: string, mime_type: string, base_mime: string, raw_type: string): bool;`
- `export fn accept(file: FileWithType?, accepted_files: string?): bool;`
- `export fn acceptList(file: FileWithType?, accepted_files: &[]string): bool;`
