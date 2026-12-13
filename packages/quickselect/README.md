[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# quickselect

> Version: `3.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A tiny and fast selection algorithm in JavaScript (Floyd-Rivest selection).

## Install & Import

```bash
cap add quickselect
```

```cp
import { quickselect } from "quickselect";
```

## Core Exported API

- `export fn quickselect(arr: []f64, k: usize, left_opt: usize?, right_opt: usize?, compare_opt: CompareFn?);`
- `export fn quickselectStep(arr: []f64, k: i64, left_in: i64, right_in: i64, compare: CompareFn);`
- `export fn swap(arr: []f64, i: usize, j: usize);`
- `export fn defaultCompare(a: f64, b: f64): i32;`
