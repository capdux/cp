// Tests for d3-random (npm d3-random@3.0.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    RandomError,
    RandomLcg,
    RandomSource,
    RandomUniform,
    RandomInt,
    RandomNormal,
    RandomLogNormal,
    RandomIrwinHall,
    RandomBates,
    RandomExponential,
    RandomPareto,
    RandomBernoulli,
    RandomGeometric,
    RandomGamma,
    RandomBeta,
    RandomBinomial,
    RandomWeibull,
    RandomCauchy,
    RandomLogistic,
    RandomPoisson,
    randomLcg,
    randomUniform,
    randomInt,
    randomNormal,
    randomLogNormal,
    randomIrwinHall,
    randomBates,
    randomExponential,
    randomPareto,
    randomBernoulli,
    randomGeometric,
    randomGamma,
    randomBeta,
    randomBinomial,
    randomWeibull,
    randomCauchy,
    randomLogistic,
    randomPoisson,
} from "../../packages/d3-random/src/index.cp";

test("1. d3-random — randomLcg deterministic sequence", () => {
    let g1 = randomLcg(0.5);
    let g2 = randomLcg(0.5);
    let i: usize = 0;
    while (i < 10) {
        const v1 = g1.next();
        const v2 = g2.next();
        expect(v1 == v2).toBe(true);
        expect(v1 >= 0.0 && v1 < 1.0).toBe(true);
        i += 1;
    }
});

test("2. d3-random — randomUniform and randomInt bounds", () => {
    let src = RandomSource.fromLcg(0.42);
    let u = randomUniform(&src, 10.0, 20.0);
    let i: usize = 0;
    while (i < 50) {
        const v = u.next();
        expect(v >= 10.0 && v < 20.0).toBe(true);
        i += 1;
    }

    let ri = randomInt(&src, 1.0, 7.0);
    i = 0;
    while (i < 50) {
        const d = ri.next();
        expect(d >= 1 && d < 7).toBe(true);
        i += 1;
    }
});

test("3. d3-random — randomNormal and randomLogNormal", () => {
    let src = RandomSource.fromLcg(0.12345);
    let norm = randomNormal(&src, 5.0, 2.0);
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < 200) {
        sum += norm.next();
        i += 1;
    }
    const mean = sum / 200.0;
    expect(mean > 4.0 && mean < 6.0).toBe(true);

    let lnorm = randomLogNormal(&src, 0.0, 0.5);
    i = 0;
    while (i < 20) {
        expect(lnorm.next() > 0.0).toBe(true);
        i += 1;
    }
});

test("4. d3-random — randomIrwinHall, randomBates, randomExponential", () => {
    let src = RandomSource.fromLcg(0.25);
    let ihZero = randomIrwinHall(&src, 0.0);
    expect(ihZero.next()).toBe(0.0);

    let ih = randomIrwinHall(&src, 4.0);
    let i: usize = 0;
    while (i < 20) {
        const v = ih.next();
        expect(v >= 0.0 && v <= 4.0).toBe(true);
        i += 1;
    }

    let bates = randomBates(&src, 4.0);
    i = 0;
    while (i < 20) {
        const v = bates.next();
        expect(v >= 0.0 && v <= 1.0).toBe(true);
        i += 1;
    }

    let expGen = randomExponential(&src, 2.0);
    i = 0;
    while (i < 20) {
        expect(expGen.next() >= 0.0).toBe(true);
        i += 1;
    }
});

test("5. d3-random — randomPareto, randomBernoulli, randomGeometric & error checks", () => {
    let src = RandomSource.fromLcg(0.75);

    const badPareto = randomPareto(&src, -1.0);
    expect(badPareto == RandomError.InvalidAlpha).toBe(true);

    let pareto = try randomPareto(&src, 3.0);
    expect(pareto.next() >= 1.0).toBe(true);

    const badBern = randomBernoulli(&src, 1.5);
    expect(badBern == RandomError.InvalidP).toBe(true);

    let bern = try randomBernoulli(&src, 0.5);
    const bv = bern.next();
    expect(bv == 0.0 || bv == 1.0).toBe(true);

    const badGeo = randomGeometric(&src, -0.1);
    expect(badGeo == RandomError.InvalidP).toBe(true);

    let geoOne = try randomGeometric(&src, 1.0);
    expect(geoOne.next()).toBe(1.0);

    let geo = try randomGeometric(&src, 0.5);
    expect(geo.next() >= 1.0).toBe(true);
});

test("6. d3-random — randomGamma, randomBeta, randomBinomial, randomWeibull, randomCauchy, randomLogistic, randomPoisson", () => {
    let src = RandomSource.fromLcg(0.314159);

    const badGamma = randomGamma(&src, -2.0, 1.0);
    expect(badGamma == RandomError.InvalidK).toBe(true);

    let gZero = try randomGamma(&src, 0.0, 1.0);
    expect(gZero.next()).toBe(0.0);

    let gSmall = try randomGamma(&src, 0.5, 2.0);
    expect(gSmall.next() >= 0.0).toBe(true);

    let gLarge = try randomGamma(&src, 5.0, 1.0);
    expect(gLarge.next() > 0.0).toBe(true);

    let betaGen = try randomBeta(&src, 2.0, 5.0);
    const bVal = betaGen.next();
    expect(bVal >= 0.0 && bVal <= 1.0).toBe(true);

    let binom = randomBinomial(&src, 50.0, 0.5);
    const bn = binom.next();
    expect(bn >= 0.0 && bn <= 50.0).toBe(true);

    let weib = randomWeibull(&src, 2.0, 0.0, 1.0);
    expect(weib.next() >= 0.0).toBe(true);

    let gumbel = randomWeibull(&src, 0.0, 0.0, 1.0);
    expect(!std.math.isNan(gumbel.next())).toBe(true);

    let cauchy = randomCauchy(&src, 0.0, 1.0);
    expect(!std.math.isNan(cauchy.next())).toBe(true);

    let logistic = randomLogistic(&src, 0.0, 1.0);
    expect(!std.math.isNan(logistic.next())).toBe(true);

    let poisSmall = randomPoisson(&src, 4.0);
    expect(poisSmall.next() >= 0.0).toBe(true);

    let poisLarge = randomPoisson(&src, 30.0);
    expect(poisLarge.next() >= 0.0).toBe(true);
});
