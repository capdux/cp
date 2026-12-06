[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dissimilar

> 版本：`1.0.11` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Diff library with semantic cleanup, based on Google's diff-match-patch (1:1 port of crates.io/dissimilar)

## 安装与导入

```bash
cap add dissimilar
```

```cp
import { pushBytes } from "dissimilar";
```

## 核心导出 API

- `export enum ChunkKind`
- `export enum DiffKind`
- `export fn pushBytes(out: &mut []u8, bytes: &[]u8);`
- `export fn pushEscapedBytes(out: &mut []u8, bytes: &[]u8);`
- `export fn vecInsertDiff(vec: &mut []Diff, index: usize, item: Diff);`
- `export fn vecRemoveDiff(vec: &mut []Diff, index: usize): Diff;`
- `export fn vecDrainDiff(vec: &mut []Diff, start: usize, end: usize);`
- `export fn vecTruncateDiff(vec: &mut []Diff, new_len: usize);`
- `export fn vecExtendDiff(dst: &mut []Diff, src: []Diff);`
- `export fn diff(text1: &[]u8, text2: &[]u8): []Chunk;`
- `export fn diffMain(input1: Range, input2: Range): Solution;`
- `export fn compute(text1: Range, text2: Range): []Diff;`
- `export fn bisect(text1: Range, text2: Range): []Diff;`
- `export fn bisectSplit(text1: Range, text2: Range, x: usize, y: usize): []Diff;`
- `export fn commonPrefix(text1: Range, text2: Range): usize;`
- `export fn commonSuffix(text1: Range, text2: Range): usize;`
- `export fn commonOverlap(input1: Range, input2: Range): usize;`
- `export fn isSegmentationBoundary(doc: &[]u32, pos: usize): bool;`
- `export fn boundaryDown(doc: &[]u32, pos: usize): usize;`
- `export fn boundaryUp(doc: &[]u32, pos: usize): usize;`
- `export fn skipOverlap(prev: Range, range: &mut Range);`
- `export fn cleanupCharBoundary(solution: &mut Solution);`
- `export fn cleanupSemantic(solution: &mut Solution);`
- `export fn cleanupSemanticLossless(solution: &mut Solution);`
- `export fn isAsciiAlphanumeric(ch: u32): bool;`
- `export fn isAsciiWhitespace(ch: u32): bool;`
- `export fn isControl(ch: u32): bool;`
- `export fn cleanupSemanticScore(one: Range, two: Range): usize;`
- `export fn cleanupMerge(solution: &mut Solution);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`dissimilar@1.0.11`)，许可证：Apache-2.0
