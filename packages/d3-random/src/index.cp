// Source: npm/d3-random@3.0.2 (https://github.com/d3/d3-random, ISC) | Upstream LOC: 331 -> CP LOC: 810 (244.7%)

const std = @import("std");

/// Error set returned when invalid distribution parameters are supplied.
pub const RandomError = error{
    /// Raised by `randomPareto` when `alpha < 0`.
    InvalidAlpha,
    /// Raised by `randomBernoulli` or `randomGeometric` when `p < 0` or `p > 1`.
    InvalidP,
    /// Raised by `randomGamma` when `k < 0`.
    InvalidK,
};

/// LCG multiplier constant from Numerical Recipes (`0x19660D`).
pub const LCG_MUL: u32 = 0x19660D;
/// LCG increment constant from Numerical Recipes (`0x3C6EF35F`).
pub const LCG_INC: u32 = 0x3C6EF35F;
/// Reciprocal of `2^32` (`1 / 0x100000000`).
pub const LCG_EPS: f64 = 1.0 / 4294967296.0;

/// Linear congruential generator (LCG) producing uniform pseudorandom numbers
/// in the half-open interval `[0, 1)`.
///
/// Mirrors `d3.randomLcg(seed)`.
pub struct RandomLcg {
    state: u32,

    /// Creates a new LCG seeded with `seed`.
    ///
    /// If `0 <= seed < 1`, `seed` is scaled by `2^32`; otherwise `|seed|` is
    /// truncated to a 32-bit integer, matching upstream `d3-random` semantics.
    pub static fn init(seed: f64): RandomLcg {
        const raw: f64 = if (seed >= 0.0 && seed < 1.0) seed / LCG_EPS else @abs(seed);
        const truncVal: i64 = @intFromFloat(@trunc(raw));
        const initState: u32 = @truncate(@as(u64, @bitCast(truncVal)));
        return RandomLcg{ state: initState };
    }

    /// Advances the generator and returns the next uniform value in `[0, 1)`.
    pub fn next(*_): f64 {
        _.state = _.state *% LCG_MUL +% LCG_INC;
        return LCG_EPS * @as(f64, @floatFromInt(_.state));
    }
}

/// Convenience constructor for `RandomLcg` matching `d3.randomLcg(seed)`.
pub fn randomLcg(seed: f64): RandomLcg {
    return RandomLcg.init(seed);
}

/// Callback type for a custom uniform `[0, 1)` random number source.
pub type CustomSourceFn = *const fn (*anyopaque): f64;

/// Pluggable uniform `[0, 1)` random number source used by all `d3-random`
/// distributions (equivalent to `.source(fn)` in JavaScript).
pub struct RandomSource {
    lcg: RandomLcg,
    customFn: CustomSourceFn?,
    customCtx: (*anyopaque)?,

    /// Creates a `RandomSource` backed by `RandomLcg` with the given `seed`.
    pub static fn fromLcg(seed: f64): RandomSource {
        return RandomSource{
            lcg: RandomLcg.init(seed),
            customFn: null,
            customCtx: null,
        };
    }

    /// Creates a `RandomSource` backed by an existing `RandomLcg` state.
    pub static fn fromLcgInstance(gen: RandomLcg): RandomSource {
        return RandomSource{
            lcg: gen,
            customFn: null,
            customCtx: null,
        };
    }

    /// Creates a `RandomSource` backed by a custom callback function and context.
    pub static fn fromCustom(callback: CustomSourceFn, ctx: *anyopaque): RandomSource {
        return RandomSource{
            lcg: RandomLcg.init(0.0),
            customFn: callback,
            customCtx: ctx,
        };
    }

    /// Draws the next uniform pseudorandom number in `[0, 1)`.
    pub fn next(*_): f64 {
        if (func := _.customFn) {
            if (ctx := _.customCtx) {
                return func(ctx);
            }
        }
        return _.lcg.next();
    }
}

/// Continuous uniform distribution over `[min, max)`.
///
/// Mirrors `d3.randomUniform(min, max)`.
pub struct RandomUniform {
    src: *RandomSource,
    min: f64,
    span: f64,

    /// Creates a uniform distribution over `[min, max)`.
    pub static fn init(src: *RandomSource, min: f64, max: f64): RandomUniform {
        return RandomUniform{
            src: src,
            min: min,
            span: max - min,
        };
    }

    /// Creates a uniform distribution over `[0, max)`.
    pub static fn initMax(src: *RandomSource, max: f64): RandomUniform {
        return RandomUniform{
            src: src,
            min: 0.0,
            span: max,
        };
    }

    /// Creates a standard uniform distribution over `[0, 1)`.
    pub static fn initDefault(src: *RandomSource): RandomUniform {
        return RandomUniform{
            src: src,
            min: 0.0,
            span: 1.0,
        };
    }

    /// Returns a new `RandomUniform` bound to a different `RandomSource`.
    pub fn withSource(src: *RandomSource): RandomUniform {
        return RandomUniform{
            src: src,
            min: _.min,
            span: _.span,
        };
    }

    /// Draws the next sample in `[min, max)`.
    pub fn next(*_): f64 {
        return _.src.next() * _.span + _.min;
    }
}

/// Convenience constructor matching `d3.randomUniform.source(src)(min, max)`.
pub fn randomUniform(src: *RandomSource, min: f64, max: f64): RandomUniform {
    return RandomUniform.init(src, min, max);
}

/// Discrete uniform integer distribution over `[floor(min), floor(max))`.
///
/// Mirrors `d3.randomInt(min, max)`.
pub struct RandomInt {
    src: *RandomSource,
    min: f64,
    span: f64,

    /// Creates an integer uniform distribution over `[floor(min), floor(max))`.
    pub static fn init(src: *RandomSource, min: f64, max: f64): RandomInt {
        const minF = @floor(min);
        const maxF = @floor(max) - minF;
        return RandomInt{
            src: src,
            min: minF,
            span: maxF,
        };
    }

    /// Creates an integer uniform distribution over `[0, floor(max))`.
    pub static fn initMax(src: *RandomSource, max: f64): RandomInt {
        return RandomInt.init(src, 0.0, max);
    }

    /// Returns a new `RandomInt` bound to a different `RandomSource`.
    pub fn withSource(src: *RandomSource): RandomInt {
        return RandomInt{
            src: src,
            min: _.min,
            span: _.span,
        };
    }

    /// Draws the next integer sample as `f64` (matching JavaScript `Math.floor`).
    pub fn nextFloat(*_): f64 {
        return @floor(_.src.next() * _.span + _.min);
    }

    /// Draws the next integer sample as `i64`.
    pub fn next(*_): i64 {
        return @intFromFloat(@floor(_.src.next() * _.span + _.min));
    }
}

/// Convenience constructor matching `d3.randomInt.source(src)(min, max)`.
pub fn randomInt(src: *RandomSource, min: f64, max: f64): RandomInt {
    return RandomInt.init(src, min, max);
}

/// Normal (Gaussian) distribution with mean `mu` and standard deviation `sigma`,
/// using the Marsaglia polar method.
///
/// Mirrors `d3.randomNormal(mu, sigma)`.
pub struct RandomNormal {
    src: *RandomSource,
    mu: f64,
    sigma: f64,
    spare: f64?,
    r: f64,

    /// Creates a normal distribution with mean `mu` and standard deviation `sigma`.
    pub static fn init(src: *RandomSource, mu: f64, sigma: f64): RandomNormal {
        return RandomNormal{
            src: src,
            mu: mu,
            sigma: sigma,
            spare: null,
            r: 0.0,
        };
    }

    /// Creates a standard normal distribution (`mu = 0`, `sigma = 1`).
    pub static fn initDefault(src: *RandomSource): RandomNormal {
        return RandomNormal.init(src, 0.0, 1.0);
    }

    /// Returns a new `RandomNormal` bound to a different `RandomSource`.
    pub fn withSource(src: *RandomSource): RandomNormal {
        return RandomNormal.init(src, _.mu, _.sigma);
    }

    /// Draws the next normally distributed sample.
    pub fn next(*_): f64 {
        let y: f64 = 0.0;

        // If available, use the second previously-generated uniform random.
        if (prev := _.spare) {
            y = prev;
            _.spare = null;
        } else {
            while (true) {
                const x = _.src.next() * 2.0 - 1.0;
                y = _.src.next() * 2.0 - 1.0;
                const rr = x * x + y * y;
                if (rr != 0.0 && rr <= 1.0) {
                    _.spare = x;
                    _.r = rr;
                    break;
                }
            }
        }

        return _.mu + _.sigma * y * @sqrt(-2.0 * @log(_.r) / _.r);
    }
}

/// Convenience constructor matching `d3.randomNormal.source(src)(mu, sigma)`.
pub fn randomNormal(src: *RandomSource, mu: f64, sigma: f64): RandomNormal {
    return RandomNormal.init(src, mu, sigma);
}

/// Log-normal distribution whose natural logarithm is normally distributed
/// with mean `mu` and standard deviation `sigma`.
///
/// Mirrors `d3.randomLogNormal(mu, sigma)`.
pub struct RandomLogNormal {
    normalGen: RandomNormal,

    /// Creates a log-normal distribution with underlying normal parameters `(mu, sigma)`.
    pub static fn init(src: *RandomSource, mu: f64, sigma: f64): RandomLogNormal {
        return RandomLogNormal{
            normalGen: RandomNormal.init(src, mu, sigma),
        };
    }

    /// Creates a standard log-normal distribution (`mu = 0`, `sigma = 1`).
    pub static fn initDefault(src: *RandomSource): RandomLogNormal {
        return RandomLogNormal.init(src, 0.0, 1.0);
    }

    /// Draws the next log-normally distributed sample.
    pub fn next(*_): f64 {
        return @exp(_.normalGen.next());
    }
}

/// Convenience constructor matching `d3.randomLogNormal.source(src)(mu, sigma)`.
pub fn randomLogNormal(src: *RandomSource, mu: f64, sigma: f64): RandomLogNormal {
    return RandomLogNormal.init(src, mu, sigma);
}

/// Irwin-Hall distribution with `n` independent uniform `[0, 1)` random variables.
/// Supports fractional `n` as in upstream `d3-random`.
///
/// Mirrors `d3.randomIrwinHall(n)`.
pub struct RandomIrwinHall {
    src: *RandomSource,
    n: f64,

    /// Creates an Irwin-Hall distribution with parameter `n`.
    pub static fn init(src: *RandomSource, n: f64): RandomIrwinHall {
        return RandomIrwinHall{
            src: src,
            n: n,
        };
    }

    /// Draws the next Irwin-Hall sample (returns `0` when `n <= 0`).
    pub fn next(*_): f64 {
        if (_.n <= 0.0) {
            return 0.0;
        }
        let sum: f64 = 0.0;
        let i: f64 = _.n;
        while (i > 1.0) {
            sum += _.src.next();
            i -= 1.0;
        }
        return sum + i * _.src.next();
    }
}

/// Convenience constructor matching `d3.randomIrwinHall.source(src)(n)`.
pub fn randomIrwinHall(src: *RandomSource, n: f64): RandomIrwinHall {
    return RandomIrwinHall.init(src, n);
}

/// Bates distribution with `n` independent uniform `[0, 1)` random variables
/// (the mean of an Irwin-Hall distribution).
///
/// Mirrors `d3.randomBates(n)`.
pub struct RandomBates {
    src: *RandomSource,
    irwin: RandomIrwinHall,
    n: f64,

    /// Creates a Bates distribution with parameter `n`.
    pub static fn init(src: *RandomSource, n: f64): RandomBates {
        return RandomBates{
            src: src,
            irwin: RandomIrwinHall.init(src, n),
            n: n,
        };
    }

    /// Draws the next Bates sample. Uses the limiting distribution (`source()`) at `n == 0`.
    pub fn next(*_): f64 {
        if (_.n == 0.0) {
            return _.src.next();
        }
        return _.irwin.next() / _.n;
    }
}

/// Convenience constructor matching `d3.randomBates.source(src)(n)`.
pub fn randomBates(src: *RandomSource, n: f64): RandomBates {
    return RandomBates.init(src, n);
}

/// Exponential distribution with rate parameter `lambda`.
///
/// Mirrors `d3.randomExponential(lambda)`.
pub struct RandomExponential {
    src: *RandomSource,
    lambda: f64,

    /// Creates an exponential distribution with rate `lambda`.
    pub static fn init(src: *RandomSource, lambda: f64): RandomExponential {
        return RandomExponential{
            src: src,
            lambda: lambda,
        };
    }

    /// Draws the next exponentially distributed sample.
    pub fn next(*_): f64 {
        return -std.math.log1p(-_.src.next()) / _.lambda;
    }
}

/// Convenience constructor matching `d3.randomExponential.source(src)(lambda)`.
pub fn randomExponential(src: *RandomSource, lambda: f64): RandomExponential {
    return RandomExponential.init(src, lambda);
}

/// Pareto distribution with shape parameter `alpha >= 0`.
///
/// Mirrors `d3.randomPareto(alpha)`.
pub struct RandomPareto {
    src: *RandomSource,
    invNegAlpha: f64,

    /// Creates a Pareto distribution with shape `alpha`.
    /// Returns `RandomError.InvalidAlpha` if `alpha < 0`.
    pub static fn init(src: *RandomSource, alpha: f64): !RandomPareto {
        if (alpha < 0.0) {
            return RandomError.InvalidAlpha;
        }
        return RandomPareto{
            src: src,
            invNegAlpha: 1.0 / -alpha,
        };
    }

    /// Draws the next Pareto-distributed sample.
    pub fn next(*_): f64 {
        return std.math.pow(f64, 1.0 - _.src.next(), _.invNegAlpha);
    }
}

/// Convenience constructor matching `d3.randomPareto.source(src)(alpha)`.
pub fn randomPareto(src: *RandomSource, alpha: f64): !RandomPareto {
    return RandomPareto.init(src, alpha);
}

/// Bernoulli distribution returning `1` with probability `p` and `0` with probability `1 - p`.
///
/// Mirrors `d3.randomBernoulli(p)`.
pub struct RandomBernoulli {
    src: *RandomSource,
    p: f64,

    /// Creates a Bernoulli distribution with probability `p` in `[0, 1]`.
    /// Returns `RandomError.InvalidP` if `p < 0` or `p > 1`.
    pub static fn init(src: *RandomSource, p: f64): !RandomBernoulli {
        if (p < 0.0 || p > 1.0) {
            return RandomError.InvalidP;
        }
        return RandomBernoulli{
            src: src,
            p: p,
        };
    }

    /// Draws the next Bernoulli sample (`0.0` or `1.0`).
    pub fn next(*_): f64 {
        return @floor(_.src.next() + _.p);
    }
}

/// Convenience constructor matching `d3.randomBernoulli.source(src)(p)`.
pub fn randomBernoulli(src: *RandomSource, p: f64): !RandomBernoulli {
    return RandomBernoulli.init(src, p);
}

/// Geometric distribution counting failures plus the first success with
/// probability `p` in `[0, 1]`.
///
/// Mirrors `d3.randomGeometric(p)`.
pub struct RandomGeometric {
    src: *RandomSource,
    p: f64,
    logOneMinusP: f64,

    /// Creates a geometric distribution with probability `p` in `[0, 1]`.
    /// Returns `RandomError.InvalidP` if `p < 0` or `p > 1`.
    pub static fn init(src: *RandomSource, p: f64): !RandomGeometric {
        if (p < 0.0 || p > 1.0) {
            return RandomError.InvalidP;
        }
        const lp: f64 = if (p == 0.0 || p == 1.0) 0.0 else std.math.log1p(-p);
        return RandomGeometric{
            src: src,
            p: p,
            logOneMinusP: lp,
        };
    }

    /// Draws the next geometric sample (`+inf` when `p == 0`, `1.0` when `p == 1`).
    pub fn next(*_): f64 {
        if (_.p == 0.0) {
            return std.math.inf(f64);
        }
        if (_.p == 1.0) {
            return 1.0;
        }
        return 1.0 + @floor(std.math.log1p(-_.src.next()) / _.logOneMinusP);
    }
}

/// Convenience constructor matching `d3.randomGeometric.source(src)(p)`.
pub fn randomGeometric(src: *RandomSource, p: f64): !RandomGeometric {
    return RandomGeometric.init(src, p);
}

/// Gamma distribution with shape `k >= 0` and scale `theta`, using
/// Marsaglia and Tsang's method.
///
/// Mirrors `d3.randomGamma(k, theta)`.
pub struct RandomGamma {
    src: *RandomSource,
    normalGen: RandomNormal,
    k: f64,
    theta: f64,
    d: f64,
    c: f64,

    /// Creates a gamma distribution with shape `k` and scale `theta`.
    /// Returns `RandomError.InvalidK` if `k < 0`.
    pub static fn init(src: *RandomSource, k: f64, theta: f64): !RandomGamma {
        if (k < 0.0) {
            return RandomError.InvalidK;
        }
        const dVal: f64 = if (k == 0.0 || k == 1.0) 0.0 else (if (k < 1.0) k + 1.0 else k) - 1.0 / 3.0;
        const cVal: f64 = if (dVal > 0.0) 1.0 / (3.0 * @sqrt(dVal)) else 0.0;
        return RandomGamma{
            src: src,
            normalGen: RandomNormal.initDefault(src),
            k: k,
            theta: theta,
            d: dVal,
            c: cVal,
        };
    }

    /// Creates a gamma distribution with shape `k` and default scale `theta = 1`.
    pub static fn initDefaultTheta(src: *RandomSource, k: f64): !RandomGamma {
        return RandomGamma.init(src, k, 1.0);
    }

    /// Draws the next gamma-distributed sample.
    pub fn next(*_): f64 {
        // Degenerate distribution if k == 0
        if (_.k == 0.0) {
            return 0.0;
        }
        // Exponential distribution if k == 1
        if (_.k == 1.0) {
            return -std.math.log1p(-_.src.next()) * _.theta;
        }

        while (true) {
            let x: f64 = 0.0;
            let v: f64 = 0.0;
            while (true) {
                x = _.normalGen.next();
                v = 1.0 + _.c * x;
                if (v > 0.0) {
                    break;
                }
            }
            v = v * v * v;
            const u = 1.0 - _.src.next();
            const x2 = x * x;
            if (u < 1.0 - 0.0331 * x2 * x2 || @log(u) < 0.5 * x2 + _.d * (1.0 - v + @log(v))) {
                const mult: f64 = if (_.k < 1.0) std.math.pow(f64, _.src.next(), 1.0 / _.k) else 1.0;
                return _.d * v * mult * _.theta;
            }
        }
    }
}

/// Convenience constructor matching `d3.randomGamma.source(src)(k, theta)`.
pub fn randomGamma(src: *RandomSource, k: f64, theta: f64): !RandomGamma {
    return RandomGamma.init(src, k, theta);
}

/// Beta distribution with shape parameters `alpha >= 0` and `beta >= 0`.
///
/// Mirrors `d3.randomBeta(alpha, beta)`.
pub struct RandomBeta {
    genX: RandomGamma,
    genY: RandomGamma,

    /// Creates a beta distribution with shape parameters `alpha` and `beta`.
    /// Returns `RandomError.InvalidK` if either parameter is negative.
    pub static fn init(src: *RandomSource, alpha: f64, betaParam: f64): !RandomBeta {
        const gx = try RandomGamma.initDefaultTheta(src, alpha);
        const gy = try RandomGamma.initDefaultTheta(src, betaParam);
        return RandomBeta{
            genX: gx,
            genY: gy,
        };
    }

    /// Draws the next beta-distributed sample in `[0, 1]`.
    pub fn next(*_): f64 {
        const x = _.genX.next();
        if (x == 0.0) {
            return 0.0;
        }
        return x / (x + _.genY.next());
    }
}

/// Convenience constructor matching `d3.randomBeta.source(src)(alpha, beta)`.
pub fn randomBeta(src: *RandomSource, alpha: f64, betaParam: f64): !RandomBeta {
    return RandomBeta.init(src, alpha, betaParam);
}

/// Binomial distribution with `n` trials and success probability `p`.
///
/// Mirrors `d3.randomBinomial(n, p)`.
pub struct RandomBinomial {
    src: *RandomSource,
    n: f64,
    p: f64,

    /// Creates a binomial distribution with `n` trials and success probability `p`.
    pub static fn init(src: *RandomSource, n: f64, p: f64): RandomBinomial {
        return RandomBinomial{
            src: src,
            n: n,
            p: p,
        };
    }

    /// Draws the next binomially distributed sample.
    pub fn next(*_): f64 {
        if (_.p >= 1.0) {
            return _.n;
        }
        if (_.p <= 0.0) {
            return 0.0;
        }

        let acc: f64 = 0.0;
        let nn: f64 = _.n;
        let pp: f64 = _.p;

        while (nn * pp > 16.0 && nn * (1.0 - pp) > 16.0) {
            const i = @floor((nn + 1.0) * pp);
            let betaGen = RandomBeta.init(_.src, i, nn - i + 1.0) catch return acc;
            const y = betaGen.next();
            if (y <= pp) {
                acc += i;
                nn -= i;
                pp = (pp - y) / (1.0 - y);
            } else {
                nn = i - 1.0;
                pp /= y;
            }
        }

        const isLower = pp < 0.5;
        const pFinal = if (isLower) pp else 1.0 - pp;
        let geoGen = RandomGeometric.init(_.src, pFinal) catch return acc;
        let s = geoGen.next();
        let k: f64 = 0.0;
        while (s <= nn) {
            k += 1.0;
            s += geoGen.next();
        }
        return acc + (if (isLower) k else nn - k);
    }
}

/// Convenience constructor matching `d3.randomBinomial.source(src)(n, p)`.
pub fn randomBinomial(src: *RandomSource, n: f64, p: f64): RandomBinomial {
    return RandomBinomial.init(src, n, p);
}

/// Generalized extreme value (Weibull / Gumbel / Fréchet) distribution with
/// shape `k`, location `a`, and scale `b`.
///
/// Mirrors `d3.randomWeibull(k, a, b)`.
pub struct RandomWeibull {
    src: *RandomSource,
    k: f64,
    invK: f64,
    a: f64,
    b: f64,

    /// Creates a Weibull/GEV distribution with shape `k`, location `a`, and scale `b`.
    pub static fn init(src: *RandomSource, k: f64, a: f64, b: f64): RandomWeibull {
        const inv = if (k == 0.0) 0.0 else 1.0 / k;
        return RandomWeibull{
            src: src,
            k: k,
            invK: inv,
            a: a,
            b: b,
        };
    }

    /// Creates a Weibull distribution with shape `k`, default `a = 0`, `b = 1`.
    pub static fn initDefault(src: *RandomSource, k: f64): RandomWeibull {
        return RandomWeibull.init(src, k, 0.0, 1.0);
    }

    /// Draws the next Weibull/GEV sample.
    pub fn next(*_): f64 {
        const e = -std.math.log1p(-_.src.next());
        const transformed = if (_.k == 0.0) -@log(e) else std.math.pow(f64, e, _.invK);
        return _.a + _.b * transformed;
    }
}

/// Convenience constructor matching `d3.randomWeibull.source(src)(k, a, b)`.
pub fn randomWeibull(src: *RandomSource, k: f64, a: f64, b: f64): RandomWeibull {
    return RandomWeibull.init(src, k, a, b);
}

/// Cauchy distribution with location `a` and scale `b`.
///
/// Mirrors `d3.randomCauchy(a, b)`.
pub struct RandomCauchy {
    src: *RandomSource,
    a: f64,
    b: f64,

    /// Creates a Cauchy distribution with location `a` and scale `b`.
    pub static fn init(src: *RandomSource, a: f64, b: f64): RandomCauchy {
        return RandomCauchy{
            src: src,
            a: a,
            b: b,
        };
    }

    /// Creates a standard Cauchy distribution (`a = 0`, `b = 1`).
    pub static fn initDefault(src: *RandomSource): RandomCauchy {
        return RandomCauchy.init(src, 0.0, 1.0);
    }

    /// Draws the next Cauchy-distributed sample.
    pub fn next(*_): f64 {
        return _.a + _.b * @tan(std.math.pi * _.src.next());
    }
}

/// Convenience constructor matching `d3.randomCauchy.source(src)(a, b)`.
pub fn randomCauchy(src: *RandomSource, a: f64, b: f64): RandomCauchy {
    return RandomCauchy.init(src, a, b);
}

/// Logistic distribution with location `a` and scale `b`.
///
/// Mirrors `d3.randomLogistic(a, b)`.
pub struct RandomLogistic {
    src: *RandomSource,
    a: f64,
    b: f64,

    /// Creates a logistic distribution with location `a` and scale `b`.
    pub static fn init(src: *RandomSource, a: f64, b: f64): RandomLogistic {
        return RandomLogistic{
            src: src,
            a: a,
            b: b,
        };
    }

    /// Creates a standard logistic distribution (`a = 0`, `b = 1`).
    pub static fn initDefault(src: *RandomSource): RandomLogistic {
        return RandomLogistic.init(src, 0.0, 1.0);
    }

    /// Draws the next logistically distributed sample.
    pub fn next(*_): f64 {
        const u = _.src.next();
        return _.a + _.b * @log(u / (1.0 - u));
    }
}

/// Convenience constructor matching `d3.randomLogistic.source(src)(a, b)`.
pub fn randomLogistic(src: *RandomSource, a: f64, b: f64): RandomLogistic {
    return RandomLogistic.init(src, a, b);
}

/// Poisson distribution with mean `lambda`.
///
/// Mirrors `d3.randomPoisson(lambda)`.
pub struct RandomPoisson {
    src: *RandomSource,
    lambda: f64,

    /// Creates a Poisson distribution with mean `lambda`.
    pub static fn init(src: *RandomSource, lambda: f64): RandomPoisson {
        return RandomPoisson{
            src: src,
            lambda: lambda,
        };
    }

    /// Draws the next Poisson-distributed sample.
    pub fn next(*_): f64 {
        let acc: f64 = 0.0;
        let l: f64 = _.lambda;

        while (l > 16.0) {
            const n = @floor(0.875 * l);
            let gammaGen = RandomGamma.initDefaultTheta(_.src, n) catch return acc;
            const t = gammaGen.next();
            if (t > l) {
                let binomGen = RandomBinomial.init(_.src, n - 1.0, l / t);
                return acc + binomGen.next();
            }
            acc += n;
            l -= t;
        }

        let s = -std.math.log1p(-_.src.next());
        let k: f64 = 0.0;
        while (s <= l) {
            k += 1.0;
            s -= std.math.log1p(-_.src.next());
        }
        return acc + k;
    }
}

/// Convenience constructor matching `d3.randomPoisson.source(src)(lambda)`.
pub fn randomPoisson(src: *RandomSource, lambda: f64): RandomPoisson {
    return RandomPoisson.init(src, lambda);
}
