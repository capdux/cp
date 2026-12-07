# d@1.0.2 (Agent Quickref)

> Property descriptor factory | License: ISC
> Import: `import { ... } from "d";` | Full types: `src/index.d.cp`

## Functions
- `export fn containsChar(s: &[]u8, ch: u8): bool;`
- `export fn parseDataFlags(flags: (&[]u8)?): DescriptorFlags;`
- `export fn parseAccessorFlags(flags: (&[]u8)?): DescriptorFlags;`
- `export fn d(flags: (&[]u8)?, value: JsonValue): DataDescriptor;`
- `export fn dDefault(value: JsonValue): DataDescriptor;`
- `export fn gs(flags: (&[]u8)?, getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;`
- `export fn gsDefault(getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;`
