// Type definitions for CP

export class RandomLcg {
    state: u32,
    fn init(seed: f64): RandomLcg;
    fn next(_: auto): f64;
}

export fn randomLcg(seed: f64): RandomLcg;
export class RandomSource {
    lcg: RandomLcg,
    customFn: CustomSourceFn?,
    customCtx: (&mut anyopaque)?,
    fn fromLcg(seed: f64): RandomSource;
    fn fromLcgInstance(gen: RandomLcg): RandomSource;
    fn fromCustom(callback: CustomSourceFn, ctx: &mut anyopaque): RandomSource;
    fn next(_: auto): f64;
}

export class RandomUniform {
    src: &mut RandomSource,
    min: f64,
    span: f64,
    fn init(src: &mut RandomSource, min: f64, max: f64): RandomUniform;
    fn initMax(src: &mut RandomSource, max: f64): RandomUniform;
    fn initDefault(src: &mut RandomSource): RandomUniform;
    fn withSource(src: &mut RandomSource): RandomUniform;
    fn next(_: auto): f64;
}

export fn randomUniform(src: &mut RandomSource, min: f64, max: f64): RandomUniform;
export class RandomInt {
    src: &mut RandomSource,
    min: f64,
    span: f64,
    fn init(src: &mut RandomSource, min: f64, max: f64): RandomInt;
    fn initMax(src: &mut RandomSource, max: f64): RandomInt;
    fn withSource(src: &mut RandomSource): RandomInt;
    fn nextFloat(_: auto): f64;
    fn next(_: auto): i64;
}

export fn randomInt(src: &mut RandomSource, min: f64, max: f64): RandomInt;
export class RandomNormal {
    src: &mut RandomSource,
    mu: f64,
    sigma: f64,
    spare: f64?,
    r: f64,
    fn init(src: &mut RandomSource, mu: f64, sigma: f64): RandomNormal;
    fn initDefault(src: &mut RandomSource): RandomNormal;
    fn withSource(src: &mut RandomSource): RandomNormal;
    fn next(_: auto): f64;
}

export fn randomNormal(src: &mut RandomSource, mu: f64, sigma: f64): RandomNormal;
export class RandomLogNormal {
    normalGen: RandomNormal,
    fn init(src: &mut RandomSource, mu: f64, sigma: f64): RandomLogNormal;
    fn initDefault(src: &mut RandomSource): RandomLogNormal;
    fn next(_: auto): f64;
}

export fn randomLogNormal(src: &mut RandomSource, mu: f64, sigma: f64): RandomLogNormal;
export class RandomIrwinHall {
    src: &mut RandomSource,
    n: f64,
    fn init(src: &mut RandomSource, n: f64): RandomIrwinHall;
    fn next(_: auto): f64;
}

export fn randomIrwinHall(src: &mut RandomSource, n: f64): RandomIrwinHall;
export class RandomBates {
    src: &mut RandomSource,
    irwin: RandomIrwinHall,
    n: f64,
    fn init(src: &mut RandomSource, n: f64): RandomBates;
    fn next(_: auto): f64;
}

export fn randomBates(src: &mut RandomSource, n: f64): RandomBates;
export class RandomExponential {
    src: &mut RandomSource,
    lambda: f64,
    fn init(src: &mut RandomSource, lambda: f64): RandomExponential;
    fn next(_: auto): f64;
}

export fn randomExponential(src: &mut RandomSource, lambda: f64): RandomExponential;
export class RandomPareto {
    src: &mut RandomSource,
    invNegAlpha: f64,
    fn init(src: &mut RandomSource, alpha: f64): !RandomPareto;
    fn next(_: auto): f64;
}

export fn randomPareto(src: &mut RandomSource, alpha: f64): !RandomPareto;
export class RandomBernoulli {
    src: &mut RandomSource,
    p: f64,
    fn init(src: &mut RandomSource, p: f64): !RandomBernoulli;
    fn next(_: auto): f64;
}

export fn randomBernoulli(src: &mut RandomSource, p: f64): !RandomBernoulli;
export class RandomGeometric {
    src: &mut RandomSource,
    p: f64,
    logOneMinusP: f64,
    fn init(src: &mut RandomSource, p: f64): !RandomGeometric;
    fn next(_: auto): f64;
}

export fn randomGeometric(src: &mut RandomSource, p: f64): !RandomGeometric;
export class RandomGamma {
    src: &mut RandomSource,
    normalGen: RandomNormal,
    k: f64,
    theta: f64,
    d: f64,
    c: f64,
    fn init(src: &mut RandomSource, k: f64, theta: f64): !RandomGamma;
    fn initDefaultTheta(src: &mut RandomSource, k: f64): !RandomGamma;
    fn next(_: auto): f64;
}

export fn randomGamma(src: &mut RandomSource, k: f64, theta: f64): !RandomGamma;
export class RandomBeta {
    genX: RandomGamma,
    genY: RandomGamma,
    fn init(src: &mut RandomSource, alpha: f64, betaParam: f64): !RandomBeta;
    fn next(_: auto): f64;
}

export fn randomBeta(src: &mut RandomSource, alpha: f64, betaParam: f64): !RandomBeta;
export class RandomBinomial {
    src: &mut RandomSource,
    n: f64,
    p: f64,
    fn init(src: &mut RandomSource, n: f64, p: f64): RandomBinomial;
    fn next(_: auto): f64;
}

export fn randomBinomial(src: &mut RandomSource, n: f64, p: f64): RandomBinomial;
export class RandomWeibull {
    src: &mut RandomSource,
    k: f64,
    invK: f64,
    a: f64,
    b: f64,
    fn init(src: &mut RandomSource, k: f64, a: f64, b: f64): RandomWeibull;
    fn initDefault(src: &mut RandomSource, k: f64): RandomWeibull;
    fn next(_: auto): f64;
}

export fn randomWeibull(src: &mut RandomSource, k: f64, a: f64, b: f64): RandomWeibull;
export class RandomCauchy {
    src: &mut RandomSource,
    a: f64,
    b: f64,
    fn init(src: &mut RandomSource, a: f64, b: f64): RandomCauchy;
    fn initDefault(src: &mut RandomSource): RandomCauchy;
    fn next(_: auto): f64;
}

export fn randomCauchy(src: &mut RandomSource, a: f64, b: f64): RandomCauchy;
export class RandomLogistic {
    src: &mut RandomSource,
    a: f64,
    b: f64,
    fn init(src: &mut RandomSource, a: f64, b: f64): RandomLogistic;
    fn initDefault(src: &mut RandomSource): RandomLogistic;
    fn next(_: auto): f64;
}

export fn randomLogistic(src: &mut RandomSource, a: f64, b: f64): RandomLogistic;
export class RandomPoisson {
    src: &mut RandomSource,
    lambda: f64,
    fn init(src: &mut RandomSource, lambda: f64): RandomPoisson;
    fn next(_: auto): f64;
}

export fn randomPoisson(src: &mut RandomSource, lambda: f64): RandomPoisson;
