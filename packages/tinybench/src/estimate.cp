// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Point estimates, confidence intervals, bootstrap distributions, and relative change estimates.
// Mirrors `criterion/src/estimate.rs`.

import { TextBuf, LargeBuf } from "./error.cp";
import { formatFixed } from "./format.cp";
import { Distribution, Sample, ConfidenceBounds } from "./stats_core.cp";

const FEATURE_STD: bool = true;

/// Statistical estimator kind matching `criterion::estimate::Statistic`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Statistic {
    /// Typical value (slope when linear sampling is used, otherwise mean).
    Typical,
    /// OLS regression slope.
    Slope,
    /// Arithmetic mean.
    Mean,
    /// Median (50th percentile).
    Median,
    /// Median absolute deviation.
    MedianAbsDev,
    /// Sample standard deviation.
    StdDev,

    /// Returns the human-readable lowercase label for this statistic.
    pub fn label(): []const u8 {
        match (_) {
            Statistic.Typical => return "typical",
            Statistic.Slope => return "slope",
            Statistic.Mean => return "mean",
            Statistic.Median => return "median",
            Statistic.MedianAbsDev => return "MAD",
            Statistic.StdDev => return "std_dev",
        }
    }
}

/// Confidence interval around a point estimate.
/// Mirrors `criterion::estimate::ConfidenceInterval`.
@[Copy, Clone, PartialEq, Debug]
pub struct ConfidenceInterval {
    pub confidence_level: f64;
    pub lower_bound: f64;
    pub upper_bound: f64;

    /// Constructs a new `ConfidenceInterval`.
    pub static fn create(confidence_level: f64, lower_bound: f64, upper_bound: f64): ConfidenceInterval {
        return ConfidenceInterval {
            confidence_level: confidence_level,
            lower_bound: lower_bound,
            upper_bound: upper_bound,
        };
    }

    /// Constructs a zeroed default `ConfidenceInterval` at 95% confidence.
    pub static fn zero(): ConfidenceInterval {
        return ConfidenceInterval {
            confidence_level: 0.95,
            lower_bound: 0.0,
            upper_bound: 0.0,
        };
    }

    /// Returns the width `upper_bound - lower_bound` of the confidence interval.
    pub fn width(): f64 {
        return _.upper_bound - _.lower_bound;
    }

    /// Returns true if `value` lies within `[lower_bound, upper_bound]`.
    pub fn contains(value: f64): bool {
        return value >= _.lower_bound && value <= _.upper_bound;
    }

    /// Serializes this `ConfidenceInterval` into JSON format matching `estimates.json`.
    pub fn toJson(): TextBuf {
        let out = TextBuf.fromSlice("{\"confidence_level\":");
        out.pushBuf(formatFixed(_.confidence_level, 4));
        out.pushSlice(",\"lower_bound\":");
        out.pushBuf(formatFixed(_.lower_bound, 6));
        out.pushSlice(",\"upper_bound\":");
        out.pushBuf(formatFixed(_.upper_bound, 6));
        out.pushByte(125); // '}'
        return out;
    }
}

/// Point estimate with bootstrap standard error and confidence interval.
/// Mirrors `criterion::estimate::Estimate`.
@[Copy, Clone, PartialEq, Debug]
pub struct Estimate {
    pub confidence_interval: ConfidenceInterval;
    pub point_estimate: f64;
    pub standard_error: f64;

    /// Constructs a new `Estimate`.
    pub static fn create(ci: ConfidenceInterval, point: f64, std_err: f64): Estimate {
        return Estimate {
            confidence_interval: ci,
            point_estimate: point,
            standard_error: std_err,
        };
    }

    /// Constructs a zeroed `Estimate`.
    pub static fn zero(): Estimate {
        return Estimate {
            confidence_interval: ConfidenceInterval.zero(),
            point_estimate: 0.0,
            standard_error: 0.0,
        };
    }

    /// Builds an `Estimate` from a bootstrap `Distribution`, a `point_estimate`,
    /// and a `confidence_level`.
    pub static fn fromDistribution(
        dist: Distribution,
        point_estimate: f64,
        confidence_level: f64
    ): Estimate {
        const bounds: ConfidenceBounds = dist.confidenceInterval(confidence_level);
        const ci = ConfidenceInterval.create(confidence_level, bounds.lower, bounds.upper);
        const se = dist.stdDev();
        return Estimate {
            confidence_interval: ci,
            point_estimate: point_estimate,
            standard_error: se,
        };
    }

    /// Returns the relative margin of error `(upper - lower) / (2 * point_estimate)`.
    pub fn relativeMarginOfError(): f64 {
        if (_.point_estimate == 0.0) { return 0.0; }
        return (_.confidence_interval.width() * 0.5) / _.point_estimate;
    }

    /// Serializes this `Estimate` to JSON matching `criterion/src/estimate.rs`.
    pub fn toJson(): TextBuf {
        let out = TextBuf.fromSlice("{\"confidence_interval\":");
        out.pushBuf(_.confidence_interval.toJson());
        out.pushSlice(",\"point_estimate\":");
        out.pushBuf(formatFixed(_.point_estimate, 6));
        out.pushSlice(",\"standard_error\":");
        out.pushBuf(formatFixed(_.standard_error, 6));
        out.pushByte(125);
        return out;
    }
}

/// Complete set of bootstrap distributions for a single benchmark run.
/// Mirrors `criterion::estimate::Distributions`.
@[Copy, Clone, PartialEq, Debug]
pub struct Distributions {
    pub mean: Distribution;
    pub has_slope: bool;
    pub slope: Distribution;
    pub median: Distribution;
    pub median_abs_dev: Distribution;
    pub std_dev: Distribution;

    /// Creates an empty `Distributions` container.
    pub static fn empty(): Distributions {
        return Distributions {
            mean: Distribution.empty(),
            has_slope: false,
            slope: Distribution.empty(),
            median: Distribution.empty(),
            median_abs_dev: Distribution.empty(),
            std_dev: Distribution.empty(),
        };
    }

    /// Returns the typical distribution: `slope` if available, else `mean`.
    /// Mirrors `Distributions::typical`.
    pub fn typical(): Distribution {
        if (_.has_slope) {
            return _.slope;
        }
        return _.mean;
    }

    /// Returns the distribution corresponding to the requested `Statistic`.
    pub fn get(stat: Statistic): Distribution {
        match (stat) {
            Statistic.Typical => return _.typical(),
            Statistic.Slope => return _.slope,
            Statistic.Mean => return _.mean,
            Statistic.Median => return _.median,
            Statistic.MedianAbsDev => return _.median_abs_dev,
            Statistic.StdDev => return _.std_dev,
        }
    }
}

/// Complete set of point estimates and confidence intervals for a single benchmark run.
/// Mirrors `criterion::estimate::Estimates`.
@[Copy, Clone, PartialEq, Debug]
pub struct Estimates {
    pub mean: Estimate;
    pub median: Estimate;
    pub median_abs_dev: Estimate;
    pub has_slope: bool;
    pub slope: Estimate;
    pub std_dev: Estimate;

    /// Creates a zeroed `Estimates` struct.
    pub static fn zero(): Estimates {
        return Estimates {
            mean: Estimate.zero(),
            median: Estimate.zero(),
            median_abs_dev: Estimate.zero(),
            has_slope: false,
            slope: Estimate.zero(),
            std_dev: Estimate.zero(),
        };
    }

    /// Returns the typical estimate: `slope` if present, otherwise `mean`.
    /// Mirrors `Estimates::typical`.
    pub fn typical(): Estimate {
        if (_.has_slope) {
            return _.slope;
        }
        return _.mean;
    }

    /// Returns the estimate for the given `Statistic`.
    pub fn get(stat: Statistic): Estimate {
        match (stat) {
            Statistic.Typical => return _.typical(),
            Statistic.Slope => return _.slope,
            Statistic.Mean => return _.mean,
            Statistic.Median => return _.median,
            Statistic.MedianAbsDev => return _.median_abs_dev,
            Statistic.StdDev => return _.std_dev,
        }
    }

    /// Serializes `Estimates` into a JSON document matching Criterion's `estimates.json`.
    @cfg(FEATURE_STD)
    pub fn toJsonDocument(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushSlice("{\"mean\":");
        out.pushText(_.mean.toJson());
        out.pushSlice(",\"median\":");
        out.pushText(_.median.toJson());
        out.pushSlice(",\"median_abs_dev\":");
        out.pushText(_.median_abs_dev.toJson());
        if (_.has_slope) {
            out.pushSlice(",\"slope\":");
            out.pushText(_.slope.toJson());
        } else {
            out.pushSlice(",\"slope\":null");
        }
        out.pushSlice(",\"std_dev\":");
        out.pushText(_.std_dev.toJson());
        out.pushByte(125);
        return out;
    }
}

/// Bootstrap distributions of relative change `(new - base) / base` for mean and median.
/// Mirrors `criterion::estimate::ChangeDistributions`.
@[Copy, Clone, PartialEq, Debug]
pub struct ChangeDistributions {
    pub mean: Distribution;
    pub median: Distribution;

    /// Creates an empty `ChangeDistributions`.
    pub static fn empty(): ChangeDistributions {
        return ChangeDistributions {
            mean: Distribution.empty(),
            median: Distribution.empty(),
        };
    }

    /// Returns the change distribution for the given `Statistic` (mean or median).
    pub fn get(stat: Statistic): Distribution {
        match (stat) {
            Statistic.Median => return _.median,
            _ => return _.mean,
        }
    }
}

/// Relative change estimates for mean and median between a baseline and candidate run.
/// Mirrors `criterion::estimate::ChangeEstimates`.
@[Copy, Clone, PartialEq, Debug]
pub struct ChangeEstimates {
    pub mean: Estimate;
    pub median: Estimate;

    /// Creates a zeroed `ChangeEstimates`.
    pub static fn zero(): ChangeEstimates {
        return ChangeEstimates {
            mean: Estimate.zero(),
            median: Estimate.zero(),
        };
    }

    /// Returns the change estimate for the requested `Statistic`.
    pub fn get(stat: Statistic): Estimate {
        match (stat) {
            Statistic.Median => return _.median,
            _ => return _.mean,
        }
    }

    /// Serializes `ChangeEstimates` into JSON matching `change/estimates.json`.
    @cfg(FEATURE_STD)
    pub fn toJsonDocument(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushSlice("{\"mean\":");
        out.pushText(_.mean.toJson());
        out.pushSlice(",\"median\":");
        out.pushText(_.median.toJson());
        out.pushByte(125);
        return out;
    }
}

/// Builds a full `Estimates` struct from `Distributions`, raw point estimates,
/// and a `confidence_level`. Mirrors `criterion::estimate::build_estimates`.
pub fn buildEstimates(
    distributions: Distributions,
    mean_point: f64,
    std_dev_point: f64,
    median_point: f64,
    mad_point: f64,
    has_slope: bool,
    slope_point: f64,
    confidence_level: f64
): Estimates {
    let slope_est = Estimate.zero();
    if (has_slope) {
        slope_est = Estimate.fromDistribution(distributions.slope, slope_point, confidence_level);
    }
    return Estimates {
        mean: Estimate.fromDistribution(distributions.mean, mean_point, confidence_level),
        median: Estimate.fromDistribution(distributions.median, median_point, confidence_level),
        median_abs_dev: Estimate.fromDistribution(distributions.median_abs_dev, mad_point, confidence_level),
        has_slope: has_slope,
        slope: slope_est,
        std_dev: Estimate.fromDistribution(distributions.std_dev, std_dev_point, confidence_level),
    };
}

/// Builds `ChangeEstimates` from `ChangeDistributions`, relative mean/median points,
/// and a `confidence_level`. Mirrors `criterion::estimate::build_change_estimates`.
pub fn buildChangeEstimates(
    distributions: ChangeDistributions,
    mean_point: f64,
    median_point: f64,
    confidence_level: f64
): ChangeEstimates {
    return ChangeEstimates {
        mean: Estimate.fromDistribution(distributions.mean, mean_point, confidence_level),
        median: Estimate.fromDistribution(distributions.median, median_point, confidence_level),
    };
}
