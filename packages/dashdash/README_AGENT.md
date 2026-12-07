# dashdash@2.0.0 (Agent Quickref)

> Light, featureful and explicit CLI option parsing library with help formatting and bash completion | License: MIT
> Import: `import { ... } from "dashdash";` | Full types: `src/index.d.cp`

## Functions
- `export fn textwrap(allocator: std.mem.Allocator, input: &[]u8, width: usize): ![][]u8;`
- `export fn appendSpaces(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), count: usize): !void;`
- `export fn sortStringsLex(_ctx: void, a: []u8, b: []u8): bool;`
- `export fn sortNamesByLen(_ctx: void, a: &[]u8, b: &[]u8): bool;`
- `export fn renderTemplate(allocator: std.mem.Allocator, tmpl: &[]u8, vars: &[]EnvEntry): ![]u8;`
- `export fn createParser(allocator: std.mem.Allocator, config: ParserConfig): !OptionParser;`
- `export fn parse(allocator: std.mem.Allocator, config: ParserConfig, inputs: ParseInputs): !ParsedOpts;`
- `export fn synopsisFromOpt(allocator: std.mem.Allocator, o: OptionSpec): !([]u8)?;`
- `export fn bashCompletionSpecFromOptions(allocator: std.mem.Allocator, options: &[]OptionSpec, args: BashCompletionArgs): ![]u8;`
- `export fn bashCompletionFromOptions(allocator: std.mem.Allocator, options: &[]OptionSpec, args: BashCompletionArgs): ![]u8;`
