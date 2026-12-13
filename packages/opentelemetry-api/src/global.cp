// Global OpenTelemetry Registry: global TracerProvider, MeterProvider, LoggerProvider,
// TextMapPropagator, and ErrorHandler.
// Port of crates.io/opentelemetry_api/src/global/{mod,trace,metrics,logs,propagation,error_handler}.rs.

import { TracerProvider, Tracer } from "./trace_api.cp";
import { MeterProvider, Meter } from "./metrics_api.cp";
import { LoggerProvider, Logger } from "./logs_api.cp";
import { TextMapCompositePropagator } from "./propagation.cp";

/// Category of global OpenTelemetry runtime error.
pub enum GlobalErrorKind {
    Trace,
    Metrics,
    Logs,
    Propagation,
    Other,

    pub fn name(): string {
        match (_) {
            .Trace => return "Trace",
            .Metrics => return "Metrics",
            .Logs => return "Logs",
            .Propagation => return "Propagation",
            .Other => return "Other",
        }
    }
}

/// Recorded global OpenTelemetry error entry.
pub struct GlobalErrorRecord {
    pub kind: GlobalErrorKind,
    pub message: string,
}

/// Error handling policy for the global registry.
pub enum ErrorHandlerPolicy {
    Record,
    Ignore,
}

/// Global OpenTelemetry provider & propagator registry.
pub struct GlobalRegistry {
    pub tracer_provider: TracerProvider,
    pub meter_provider: MeterProvider,
    pub logger_provider: LoggerProvider,
    pub propagator: TextMapCompositePropagator,
    pub error_policy: ErrorHandlerPolicy,
    pub error_log: std.ArrayListUnmanaged(GlobalErrorRecord),

    pub static fn init(): GlobalRegistry {
        return GlobalRegistry {
            tracer_provider: TracerProvider.new(),
            meter_provider: MeterProvider.new(),
            logger_provider: LoggerProvider.new(),
            propagator: TextMapCompositePropagator.w3cDefault(),
            error_policy: ErrorHandlerPolicy.Record,
            error_log: std.ArrayListUnmanaged(GlobalErrorRecord).empty,
        };
    }

    pub static fn noop(): GlobalRegistry {
        return GlobalRegistry {
            tracer_provider: TracerProvider.noop(),
            meter_provider: MeterProvider.noop(),
            logger_provider: LoggerProvider.noop(),
            propagator: TextMapCompositePropagator.w3cDefault(),
            error_policy: ErrorHandlerPolicy.Ignore,
            error_log: std.ArrayListUnmanaged(GlobalErrorRecord).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.error_log.deinit(allocator);
    }

    pub fn setTracerProvider(*_, provider: TracerProvider) {
        _.tracer_provider = provider;
    }

    pub fn setMeterProvider(*_, provider: MeterProvider) {
        _.meter_provider = provider;
    }

    pub fn setLoggerProvider(*_, provider: LoggerProvider) {
        _.logger_provider = provider;
    }

    pub fn setTextMapPropagator(*_, propagator: TextMapCompositePropagator) {
        _.propagator = propagator;
    }

    pub fn setErrorHandlerPolicy(*_, policy: ErrorHandlerPolicy) {
        _.error_policy = policy;
    }

    pub fn tracer(*_, name: string): Tracer {
        return _.tracer_provider.tracer(name);
    }

    pub fn meter(*_, name: string): Meter {
        return _.meter_provider.meter(name);
    }

    pub fn logger(name: string): Logger {
        return _.logger_provider.logger(name);
    }

    pub fn handleError(*_, allocator: std.mem.Allocator, kind: GlobalErrorKind, message: string): !void {
        match (_.error_policy) {
            .Ignore => { return; },
            .Record => {
                try _.error_log.append(allocator, GlobalErrorRecord { kind: kind, message: message });
            },
        }
    }

    pub fn errorCount(): usize {
        return _.error_log.items.len;
    }

    pub fn clearErrors(*_) {
        _.error_log.clearRetainingCapacity();
    }
}
