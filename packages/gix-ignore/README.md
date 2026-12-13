[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-ignore

> Version: `0.25.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project dealing .gitignore files

## Install & Import

```bash
cap add gix-ignore
```

```cp
import { bomLen } from "gix-ignore";
```

## Core Exported API

- `export enum Kind`
- `export class ParsedLine`
- `export class Lines`
- `export class Match`
- `export class Ignore`
- `export class Search`
- `export fn bomLen(buf: &[]u8): usize;`
- `export fn truncateNonEscapedTrailingSpaces(buf: &[]u8): &[]u8;`
- `export fn parse(bytes: &[]u8, support_precious: bool): Lines;`
- `export fn patternMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;`
- `export fn matchListRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;`
- `export fn patternIdxMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): usize?;`
