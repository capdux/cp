[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lowlight

> 版本：`3.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Virtual syntax highlighting for virtual DOMs and non-HTML things (HAST AST emitter over highlight.js)

## 安装与导入

```bash
cap add lowlight
```

```cp
import { classifyGrammar } from "lowlight";
```

## 核心导出 API

- `export enum GrammarKind`
- `export fn classifyGrammar(lang: &[]u8): GrammarKind;`
- `export fn scopeForTokenKind(kind: u8): (&[]u8)?;`
- `export fn highlightCss(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightXml(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightDiff(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightYaml(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightMarkdown(emitter: &mut HastEmitter, src: &[]u8): !usize;`
- `export fn highlightWithHljs(emitter: &mut HastEmitter, src: &[]u8, lang_code: u8): !usize;`
- `export fn createLowlight(alloc: std.mem.Allocator, grammars: (&[]&[]u8)?): !Lowlight;`
