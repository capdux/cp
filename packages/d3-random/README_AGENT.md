# d3-random@3.0.2 (Agent Quickref)

> Generate random numbers from various distributions. (npm d3-random 1:1 port in pure CP) | License: ISC
> Import: `import { ... } from "d3-random";` | Full types: `src/index.d.cp`

## Functions
- `export fn randomLcg(seed: f64): RandomLcg;`
- `export fn randomUniform(src: &mut RandomSource, min: f64, max: f64): RandomUniform;`
- `export fn randomInt(src: &mut RandomSource, min: f64, max: f64): RandomInt;`
- `export fn randomNormal(src: &mut RandomSource, mu: f64, sigma: f64): RandomNormal;`
- `export fn randomLogNormal(src: &mut RandomSource, mu: f64, sigma: f64): RandomLogNormal;`
- `export fn randomIrwinHall(src: &mut RandomSource, n: f64): RandomIrwinHall;`
- `export fn randomBates(src: &mut RandomSource, n: f64): RandomBates;`
- `export fn randomExponential(src: &mut RandomSource, lambda: f64): RandomExponential;`
- `export fn randomPareto(src: &mut RandomSource, alpha: f64): !RandomPareto;`
- `export fn randomBernoulli(src: &mut RandomSource, p: f64): !RandomBernoulli;`
- `export fn randomGeometric(src: &mut RandomSource, p: f64): !RandomGeometric;`
- `export fn randomGamma(src: &mut RandomSource, k: f64, theta: f64): !RandomGamma;`
- `export fn randomBeta(src: &mut RandomSource, alpha: f64, betaParam: f64): !RandomBeta;`
- `export fn randomBinomial(src: &mut RandomSource, n: f64, p: f64): RandomBinomial;`
- `export fn randomWeibull(src: &mut RandomSource, k: f64, a: f64, b: f64): RandomWeibull;`
- `export fn randomCauchy(src: &mut RandomSource, a: f64, b: f64): RandomCauchy;`
- `export fn randomLogistic(src: &mut RandomSource, a: f64, b: f64): RandomLogistic;`
- `export fn randomPoisson(src: &mut RandomSource, lambda: f64): RandomPoisson;`
