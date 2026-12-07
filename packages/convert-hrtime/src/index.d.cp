// Type definitions for CP

export class Hrtime {
    seconds: f64,
    milliseconds: f64,
    nanoseconds: i128,
}

export fn convertHrtime(nanoseconds: i128): Hrtime;
