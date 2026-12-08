# cranelift-native@0.138.1 (Agent Quickref)

> Host ISA autodetection and Cranelift target flag builder in pure CP (1:1 port of crates.io/cranelift-native) | License: Apache-2.0 WITH LLVM-exception
> Import: `import { ... } from "cranelift-native";` | Full types: `src/index.d.cp`

## Functions
- `export fn builder(allocator: std.mem.Allocator): !IsaBuilder;`
- `export fn builderWithOptions(allocator: std.mem.Allocator, infer_flags: bool): !IsaBuilder;`
- `export fn inferNativeFlags(isa_builder: &mut IsaBuilder): !void;`
- `export fn parseRiscvIsaString(isa_str: &[]u8, isa_builder: &mut IsaBuilder): !void;`
- `export fn isKnownRiscvExtension(ext: &[]u8): bool;`
- `export fn isKnownX86Flag(flag_name: &[]u8): bool;`
