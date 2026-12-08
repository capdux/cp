# lowlight@3.3.0 (Agent Quickref)

> Virtual syntax highlighting for virtual DOMs and non-HTML things (HAST AST emitter over highlight.js) | License: MIT
> Import: `import { ... } from "lowlight";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum GrammarKind`

## Functions
- `export fn classifyGrammar(lang: &[]u8): GrammarKind;`
- `export fn scopeForTokenKind(kind: u8): (&[]u8)?;`
- `export fn highlightCss(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightXml(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightDiff(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightYaml(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightMarkdown(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightWithHljs(emitter: &mut HastEmitter, src: &[]u8, lang_code: u8): !usize;`
- `export fn createLowlight(alloc: std.mem.Allocator, grammars: (&[]&[]u8)?): !Lowlight;`
