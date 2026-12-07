# prr@1.0.1 (Agent Quickref)

> A better Object.defineProperty() descriptor configuration builder | License: MIT
> Import: `import { ... } from "prr";` | Full types: `src/index.d.cp`

## Functions
- `export fn parseFlags(spec: &[]u8): DescriptorOptions;`
- `export fn makeOptions(value: JsonValue, opts: DescriptorOptions): PropertyDescriptor;`
- `export fn makeOptionsStr(value: JsonValue, spec: &[]u8): PropertyDescriptor;`
- `export fn prr(store: &mut PropertyStore, key: &[]u8, value: JsonValue, spec: &[]u8): !&mut PropertyStore;`
- `export fn prrOpts(store: &mut PropertyStore, key: &[]u8, value: JsonValue, opts: DescriptorOptions): !&mut PropertyStore;`
- `export fn prrMany(store: &mut PropertyStore, obj: JsonValue, spec: &[]u8): !&mut PropertyStore;`
