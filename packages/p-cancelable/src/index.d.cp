// Type definitions for CP

export enum PromiseState {
    pending,
    canceled,
    resolved,
    rejected
}

export fn PCancelable(comptime T: type): type;
