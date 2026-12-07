// Source: npm/d3-random@3.0.2 (https://github.com/d3/d3-random, ISC) | Upstream LOC: 331 -> CP LOC: 273 (82.5%)
const std = @import("std");

pub const RandomError = error{ InvalidAlpha, InvalidP, InvalidK };

pub const LCG_MUL: u32 = 0x19660D;
pub const LCG_INC: u32 = 0x3C6EF35F;
pub const LCG_EPS: f64 = 1.0 / 4294967296.0;

pub struct RandomLcg {
    state: u32,
    pub static fn init(seed: f64): RandomLcg {
        const raw: f64 = if (seed >= 0.0 && seed < 1.0) seed / LCG_EPS else @abs(seed);
        const truncVal: i64 = @intFromFloat(@trunc(raw));
        return RandomLcg{ state: @truncate(@as(u64, @bitCast(truncVal))) };
    }
    pub fn next(*_): f64 {
        _.state = _.state *% LCG_MUL +% LCG_INC;
        return LCG_EPS * @as(f64, @floatFromInt(_.state));
    }
}
pub fn randomLcg(seed: f64): RandomLcg { return RandomLcg.init(seed); }

pub type CustomSourceFn = *const fn (*anyopaque): f64;

pub struct RandomSource {
    lcg: RandomLcg,
    customFn: CustomSourceFn?,
    customCtx: (*anyopaque)?,
    pub static fn fromLcg(seed: f64): RandomSource { return RandomSource{ lcg: RandomLcg.init(seed), customFn: null, customCtx: null }; }
    pub static fn fromLcgInstance(gen: RandomLcg): RandomSource { return RandomSource{ lcg: gen, customFn: null, customCtx: null }; }
    pub static fn fromCustom(callback: CustomSourceFn, ctx: *anyopaque): RandomSource { return RandomSource{ lcg: RandomLcg.init(0.0), customFn: callback, customCtx: ctx }; }
    pub fn next(*_): f64 {
        if (func := _.customFn) { if (ctx := _.customCtx) { return func(ctx); } }
        return _.lcg.next();
    }
}

pub struct RandomUniform {
    src: *RandomSource, min: f64, span: f64,
    pub static fn init(src: *RandomSource, min: f64, max: f64): RandomUniform { return RandomUniform{ src: src, min: min, span: max - min }; }
    pub static fn initMax(src: *RandomSource, max: f64): RandomUniform { return RandomUniform{ src: src, min: 0.0, span: max }; }
    pub static fn initDefault(src: *RandomSource): RandomUniform { return RandomUniform{ src: src, min: 0.0, span: 1.0 }; }
    pub fn withSource(src: *RandomSource): RandomUniform { return RandomUniform{ src: src, min: _.min, span: _.span }; }
    pub fn next(*_): f64 { return _.src.next() * _.span + _.min; }
}
pub fn randomUniform(src: *RandomSource, min: f64, max: f64): RandomUniform { return RandomUniform.init(src, min, max); }

pub struct RandomInt {
    src: *RandomSource, min: f64, span: f64,
    pub static fn init(src: *RandomSource, min: f64, max: f64): RandomInt {
        const minF = @floor(min);
        return RandomInt{ src: src, min: minF, span: @floor(max) - minF };
    }
    pub static fn initMax(src: *RandomSource, max: f64): RandomInt { return RandomInt.init(src, 0.0, max); }
    pub fn withSource(src: *RandomSource): RandomInt { return RandomInt{ src: src, min: _.min, span: _.span }; }
    pub fn nextFloat(*_): f64 { return @floor(_.src.next() * _.span + _.min); }
    pub fn next(*_): i64 { return @intFromFloat(@floor(_.src.next() * _.span + _.min)); }
}
pub fn randomInt(src: *RandomSource, min: f64, max: f64): RandomInt { return RandomInt.init(src, min, max); }

pub struct RandomNormal {
    src: *RandomSource, mu: f64, sigma: f64, spare: f64?, r: f64,
    pub static fn init(src: *RandomSource, mu: f64, sigma: f64): RandomNormal { return RandomNormal{ src: src, mu: mu, sigma: sigma, spare: null, r: 0.0 }; }
    pub static fn initDefault(src: *RandomSource): RandomNormal { return RandomNormal.init(src, 0.0, 1.0); }
    pub fn withSource(src: *RandomSource): RandomNormal { return RandomNormal.init(src, _.mu, _.sigma); }
    pub fn next(*_): f64 {
        let y: f64 = 0.0;
        if (prev := _.spare) {
            y = prev;
            _.spare = null;
        } else {
            while (true) {
                const x = _.src.next() * 2.0 - 1.0;
                y = _.src.next() * 2.0 - 1.0;
                const rr = x * x + y * y;
                if (rr != 0.0 && rr <= 1.0) { _.spare = x; _.r = rr; break; }
            }
        }
        return _.mu + _.sigma * y * @sqrt(-2.0 * @log(_.r) / _.r);
    }
}
pub fn randomNormal(src: *RandomSource, mu: f64, sigma: f64): RandomNormal { return RandomNormal.init(src, mu, sigma); }

pub struct RandomLogNormal {
    normalGen: RandomNormal,
    pub static fn init(src: *RandomSource, mu: f64, sigma: f64): RandomLogNormal { return RandomLogNormal{ normalGen: RandomNormal.init(src, mu, sigma) }; }
    pub static fn initDefault(src: *RandomSource): RandomLogNormal { return RandomLogNormal.init(src, 0.0, 1.0); }
    pub fn next(*_): f64 { return @exp(_.normalGen.next()); }
}
pub fn randomLogNormal(src: *RandomSource, mu: f64, sigma: f64): RandomLogNormal { return RandomLogNormal.init(src, mu, sigma); }

pub struct RandomIrwinHall {
    src: *RandomSource, n: f64,
    pub static fn init(src: *RandomSource, n: f64): RandomIrwinHall { return RandomIrwinHall{ src: src, n: n }; }
    pub fn next(*_): f64 {
        if (_.n <= 0.0) { return 0.0; }
        let sum: f64 = 0.0;
        let i: f64 = _.n;
        while (i > 1.0) { sum += _.src.next(); i -= 1.0; }
        return sum + i * _.src.next();
    }
}
pub fn randomIrwinHall(src: *RandomSource, n: f64): RandomIrwinHall { return RandomIrwinHall.init(src, n); }

pub struct RandomBates {
    src: *RandomSource, irwin: RandomIrwinHall, n: f64,
    pub static fn init(src: *RandomSource, n: f64): RandomBates { return RandomBates{ src: src, irwin: RandomIrwinHall.init(src, n), n: n }; }
    pub fn next(*_): f64 { return if (_.n == 0.0) _.src.next() else _.irwin.next() / _.n; }
}
pub fn randomBates(src: *RandomSource, n: f64): RandomBates { return RandomBates.init(src, n); }

pub struct RandomExponential {
    src: *RandomSource, lambda: f64,
    pub static fn init(src: *RandomSource, lambda: f64): RandomExponential { return RandomExponential{ src: src, lambda: lambda }; }
    pub fn next(*_): f64 { return -std.math.log1p(-_.src.next()) / _.lambda; }
}
pub fn randomExponential(src: *RandomSource, lambda: f64): RandomExponential { return RandomExponential.init(src, lambda); }

pub struct RandomPareto {
    src: *RandomSource, invNegAlpha: f64,
    pub static fn init(src: *RandomSource, alpha: f64): !RandomPareto {
        if (alpha < 0.0) { return RandomError.InvalidAlpha; }
        return RandomPareto{ src: src, invNegAlpha: 1.0 / -alpha };
    }
    pub fn next(*_): f64 { return std.math.pow(f64, 1.0 - _.src.next(), _.invNegAlpha); }
}
pub fn randomPareto(src: *RandomSource, alpha: f64): !RandomPareto { return RandomPareto.init(src, alpha); }

pub struct RandomBernoulli {
    src: *RandomSource, p: f64,
    pub static fn init(src: *RandomSource, p: f64): !RandomBernoulli {
        if (p < 0.0 || p > 1.0) { return RandomError.InvalidP; }
        return RandomBernoulli{ src: src, p: p };
    }
    pub fn next(*_): f64 { return @floor(_.src.next() + _.p); }
}
pub fn randomBernoulli(src: *RandomSource, p: f64): !RandomBernoulli { return RandomBernoulli.init(src, p); }

pub struct RandomGeometric {
    src: *RandomSource, p: f64, logOneMinusP: f64,
    pub static fn init(src: *RandomSource, p: f64): !RandomGeometric {
        if (p < 0.0 || p > 1.0) { return RandomError.InvalidP; }
        const lp: f64 = if (p == 0.0 || p == 1.0) 0.0 else std.math.log1p(-p);
        return RandomGeometric{ src: src, p: p, logOneMinusP: lp };
    }
    pub fn next(*_): f64 {
        if (_.p == 0.0) { return std.math.inf(f64); }
        if (_.p == 1.0) { return 1.0; }
        return 1.0 + @floor(std.math.log1p(-_.src.next()) / _.logOneMinusP);
    }
}
pub fn randomGeometric(src: *RandomSource, p: f64): !RandomGeometric { return RandomGeometric.init(src, p); }

pub struct RandomGamma {
    src: *RandomSource, normalGen: RandomNormal, k: f64, theta: f64, d: f64, c: f64,
    pub static fn init(src: *RandomSource, k: f64, theta: f64): !RandomGamma {
        if (k < 0.0) { return RandomError.InvalidK; }
        const dVal: f64 = if (k == 0.0 || k == 1.0) 0.0 else (if (k < 1.0) k + 1.0 else k) - 1.0 / 3.0;
        const cVal: f64 = if (dVal > 0.0) 1.0 / (3.0 * @sqrt(dVal)) else 0.0;
        return RandomGamma{ src: src, normalGen: RandomNormal.initDefault(src), k: k, theta: theta, d: dVal, c: cVal };
    }
    pub static fn initDefaultTheta(src: *RandomSource, k: f64): !RandomGamma { return RandomGamma.init(src, k, 1.0); }
    pub fn next(*_): f64 {
        if (_.k == 0.0) { return 0.0; }
        if (_.k == 1.0) { return -std.math.log1p(-_.src.next()) * _.theta; }
        while (true) {
            let x: f64 = 0.0;
            let v: f64 = 0.0;
            while (true) { x = _.normalGen.next(); v = 1.0 + _.c * x; if (v > 0.0) { break; } }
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
pub fn randomGamma(src: *RandomSource, k: f64, theta: f64): !RandomGamma { return RandomGamma.init(src, k, theta); }

pub struct RandomBeta {
    genX: RandomGamma, genY: RandomGamma,
    pub static fn init(src: *RandomSource, alpha: f64, betaParam: f64): !RandomBeta {
        return RandomBeta{ genX: try RandomGamma.initDefaultTheta(src, alpha), genY: try RandomGamma.initDefaultTheta(src, betaParam) };
    }
    pub fn next(*_): f64 {
        const x = _.genX.next();
        return if (x == 0.0) 0.0 else x / (x + _.genY.next());
    }
}
pub fn randomBeta(src: *RandomSource, alpha: f64, betaParam: f64): !RandomBeta { return RandomBeta.init(src, alpha, betaParam); }

pub struct RandomBinomial {
    src: *RandomSource, n: f64, p: f64,
    pub static fn init(src: *RandomSource, n: f64, p: f64): RandomBinomial { return RandomBinomial{ src: src, n: n, p: p }; }
    pub fn next(*_): f64 {
        if (_.p >= 1.0) { return _.n; }
        if (_.p <= 0.0) { return 0.0; }
        let acc: f64 = 0.0;
        let nn: f64 = _.n;
        let pp: f64 = _.p;
        while (nn * pp > 16.0 && nn * (1.0 - pp) > 16.0) {
            const i = @floor((nn + 1.0) * pp);
            let betaGen = RandomBeta.init(_.src, i, nn - i + 1.0) catch return acc;
            const y = betaGen.next();
            if (y <= pp) { acc += i; nn -= i; pp = (pp - y) / (1.0 - y); }
            else { nn = i - 1.0; pp /= y; }
        }
        const isLower = pp < 0.5;
        let geoGen = RandomGeometric.init(_.src, if (isLower) pp else 1.0 - pp) catch return acc;
        let s = geoGen.next();
        let k: f64 = 0.0;
        while (s <= nn) { k += 1.0; s += geoGen.next(); }
        return acc + (if (isLower) k else nn - k);
    }
}
pub fn randomBinomial(src: *RandomSource, n: f64, p: f64): RandomBinomial { return RandomBinomial.init(src, n, p); }

pub struct RandomWeibull {
    src: *RandomSource, k: f64, invK: f64, a: f64, b: f64,
    pub static fn init(src: *RandomSource, k: f64, a: f64, b: f64): RandomWeibull {
        return RandomWeibull{ src: src, k: k, invK: if (k == 0.0) 0.0 else 1.0 / k, a: a, b: b };
    }
    pub static fn initDefault(src: *RandomSource, k: f64): RandomWeibull { return RandomWeibull.init(src, k, 0.0, 1.0); }
    pub fn next(*_): f64 {
        const e = -std.math.log1p(-_.src.next());
        return _.a + _.b * (if (_.k == 0.0) -@log(e) else std.math.pow(f64, e, _.invK));
    }
}
pub fn randomWeibull(src: *RandomSource, k: f64, a: f64, b: f64): RandomWeibull { return RandomWeibull.init(src, k, a, b); }

pub struct RandomCauchy {
    src: *RandomSource, a: f64, b: f64,
    pub static fn init(src: *RandomSource, a: f64, b: f64): RandomCauchy { return RandomCauchy{ src: src, a: a, b: b }; }
    pub static fn initDefault(src: *RandomSource): RandomCauchy { return RandomCauchy.init(src, 0.0, 1.0); }
    pub fn next(*_): f64 { return _.a + _.b * @tan(std.math.pi * _.src.next()); }
}
pub fn randomCauchy(src: *RandomSource, a: f64, b: f64): RandomCauchy { return RandomCauchy.init(src, a, b); }

pub struct RandomLogistic {
    src: *RandomSource, a: f64, b: f64,
    pub static fn init(src: *RandomSource, a: f64, b: f64): RandomLogistic { return RandomLogistic{ src: src, a: a, b: b }; }
    pub static fn initDefault(src: *RandomSource): RandomLogistic { return RandomLogistic.init(src, 0.0, 1.0); }
    pub fn next(*_): f64 { const u = _.src.next(); return _.a + _.b * @log(u / (1.0 - u)); }
}
pub fn randomLogistic(src: *RandomSource, a: f64, b: f64): RandomLogistic { return RandomLogistic.init(src, a, b); }

pub struct RandomPoisson {
    src: *RandomSource, lambda: f64,
    pub static fn init(src: *RandomSource, lambda: f64): RandomPoisson { return RandomPoisson{ src: src, lambda: lambda }; }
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
        while (s <= l) { k += 1.0; s -= std.math.log1p(-_.src.next()); }
        return acc + k;
    }
}
pub fn randomPoisson(src: *RandomSource, lambda: f64): RandomPoisson { return RandomPoisson.init(src, lambda); }
