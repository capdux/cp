// Type definitions for CP

export enum ThunkState {
    idle,
    running,
    finished
}

export fn Thunk(comptime Ctx: type, comptime T: type): type;
