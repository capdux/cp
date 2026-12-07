// Type definitions for CP

export class Number0 {
    value: i64,
}

export class Number1 {
    value: i64,
}

export fn add(a: Number0, b: Number0): Number0;
export fn add10(a: Number1, b: Number0): Number1;
export fn sub(a: Number0, b: Number0): Number0;
export fn sub11(a: Number1, b: Number1): Number0;
export fn get0(x: Number0): i64;
export fn get1(x: Number1): i64;
export fn add1(x: i64): Number1;
export fn sub1(x: Number1): Number0;
export fn neg(x: Number0): Number0;
export fn add0(x: i64): Number0;
export fn inc(x: Number0): Number0;
export fn inc1(x: Number1): Number1;
