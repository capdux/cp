# gix-ignore@0.25.0 (Agent Quickref)

> A crate of the gitoxide project dealing .gitignore files | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-ignore";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Kind`

## Functions
- `export fn bomLen(buf: &[]u8): usize;`
- `export fn truncateNonEscapedTrailingSpaces(buf: &[]u8): &[]u8;`
- `export fn parse(bytes: &[]u8, support_precious: bool): Lines;`
- `export fn patternMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;`
- `export fn matchListRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;`
- `export fn patternIdxMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): usize?;`
