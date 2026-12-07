// packages/kasuari/src/error.cp
// Solver error types matching crates.io/kasuari@0.4.13.

/// Unified Zig/CP error set for fallible Cassowary solver operations.
pub const SolverError = error{
    DuplicateConstraint,
    UnsatisfiableConstraint,
    UnknownConstraint,
    DuplicateEditVariable,
    BadRequiredStrength,
    UnknownEditVariable,
    ObjectiveUnbounded,
    DualOptimizeFailed,
    FailedToFindLeavingRow,
    EditConstraintNotInSystem,
    OutOfMemory,
};

/// Internal solver invariant violation errors (`kasuari::InternalSolverError`).
pub enum InternalSolverError {
    ObjectiveUnbounded,
    DualOptimizeFailed,
    FailedToFindLeavingRow,
    EditConstraintNotInSystem,

    pub fn message(): string {
        return switch (_) {
            .ObjectiveUnbounded => "The objective is unbounded.",
            .DualOptimizeFailed => "Dual optimize failed.",
            .FailedToFindLeavingRow => "Failed to find leaving row.",
            .EditConstraintNotInSystem => "Edit constraint not in system.",
        };
    }

    pub fn toSolverError(): SolverError {
        return switch (_) {
            .ObjectiveUnbounded => SolverError.ObjectiveUnbounded,
            .DualOptimizeFailed => SolverError.DualOptimizeFailed,
            .FailedToFindLeavingRow => SolverError.FailedToFindLeavingRow,
            .EditConstraintNotInSystem => SolverError.EditConstraintNotInSystem,
        };
    }
}

/// Errors returned by `Solver.addConstraint` (`kasuari::AddConstraintError`).
pub union(enum) AddConstraintError {
    DuplicateConstraint: void,
    UnsatisfiableConstraint: void,
    InternalSolverError: InternalSolverError,

    pub fn message(): string {
        return switch (_) {
            .DuplicateConstraint => "The constraint specified has already been added to the solver.",
            .UnsatisfiableConstraint => "The constraint is required, but it is unsatisfiable in conjunction with the existing constraints.",
            .InternalSolverError => |e| e.message(),
        };
    }

    pub fn isDuplicate(): bool {
        return switch (_) {
            .DuplicateConstraint => true,
            else => false,
        };
    }

    pub fn isUnsatisfiable(): bool {
        return switch (_) {
            .UnsatisfiableConstraint => true,
            else => false,
        };
    }
}

/// Errors returned by `Solver.removeConstraint` (`kasuari::RemoveConstraintError`).
pub union(enum) RemoveConstraintError {
    UnknownConstraint: void,
    InternalSolverError: InternalSolverError,

    pub fn message(): string {
        return switch (_) {
            .UnknownConstraint => "The constraint specified was not already in the solver, so cannot be removed.",
            .InternalSolverError => |e| e.message(),
        };
    }

    pub fn isUnknown(): bool {
        return switch (_) {
            .UnknownConstraint => true,
            else => false,
        };
    }
}

/// Errors returned by `Solver.addEditVariable` (`kasuari::AddEditVariableError`).
pub enum AddEditVariableError {
    DuplicateEditVariable,
    BadRequiredStrength,

    pub fn message(): string {
        return switch (_) {
            .DuplicateEditVariable => "The specified variable is already marked as an edit variable in the solver.",
            .BadRequiredStrength => "The specified strength was `REQUIRED`. This is illegal for edit variable strengths.",
        };
    }
}

/// Errors returned by `Solver.removeEditVariable` (`kasuari::RemoveEditVariableError`).
pub union(enum) RemoveEditVariableError {
    UnknownEditVariable: void,
    InternalSolverError: InternalSolverError,

    pub fn message(): string {
        return switch (_) {
            .UnknownEditVariable => "The specified variable was not an edit variable in the solver, so cannot be removed.",
            .InternalSolverError => |e| e.message(),
        };
    }
}

/// Errors returned by `Solver.suggestValue` (`kasuari::SuggestValueError`).
pub union(enum) SuggestValueError {
    UnknownEditVariable: void,
    InternalSolverError: InternalSolverError,

    pub fn message(): string {
        return switch (_) {
            .UnknownEditVariable => "The specified variable was not an edit variable in the solver, so cannot have its value suggested.",
            .InternalSolverError => |e| e.message(),
        };
    }
}
