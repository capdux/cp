[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lowlight

> Version: `3.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Virtual syntax highlighting for virtual DOMs and non-HTML things (HAST AST emitter over highlight.js)

## Install & Import

```bash
cap add lowlight
```

```cp
import { classifyGrammar } from "lowlight";
```

## Core Exported API

- `export class HighlightOptions`
- `export class AutoOptions`
- `export enum GrammarKind`
- `export class AliasEntry`
- `export class DefaultAlias`
- `export class Lowlight`
- `export fn classifyGrammar(lang: &[]u8): GrammarKind;`
- `export fn scopeForTokenKind(kind: u8): (&[]u8)?;`
- `export fn highlightCss(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightXml(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightDiff(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightYaml(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightMarkdown(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightWithHljs(emitter: &mut HastEmitter, src: &[]u8, lang_code: u8): !usize;`
- `export fn createLowlight(alloc: std.mem.Allocator, grammars: (&[]&[]u8)?): !Lowlight;`
