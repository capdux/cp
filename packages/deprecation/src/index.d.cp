// Type definitions for CP

export class Deprecation {
    name: string,
    message: string,
    fn init(message: string): Deprecation;
    fn isDeprecation(): bool;
}

