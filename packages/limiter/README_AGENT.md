# limiter@4.1.0 (Agent Quickref)

> A generic rate limiter for the web and node.js. Useful for API clients, web crawling, or other tasks that need to be throttled | License: MIT
> Import: `import { ... } from "limiter";` | Full types: `src/index.d.cp`

## Functions
- `export fn getMilliseconds(): f64;`
- `export fn clampWaitMs(ms: f64): u64;`
- `export fn wait(ms: f64);`
- `export fn validateTokens(value: f64, name: &[]u8): void ! LimiterError;`
